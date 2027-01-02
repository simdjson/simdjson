#ifndef SIMDJSON_INTERNAL_JSON_STRUCTURE_ANALYZER_H
#define SIMDJSON_INTERNAL_JSON_STRUCTURE_ANALYZER_H

#include "simdjson/dom/base.h"
#include "simdjson/dom/element.h"
#include "simdjson/dom/array.h"
#include "simdjson/dom/object.h"
#include "simdjson/dom/fractured_json.h"
#include "simdjson/internal/tape_type.h"

#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <string_view>
#include <utility>

namespace simdjson {
namespace internal {

/**
 * Layout mode for fractured JSON formatting.
 */
enum class layout_mode : uint8_t {
  single_line,         // Single line: [1, 2, 3] or {"a": 1}
  compact_multiline,   // Multiple items per line with breaks
  table,               // Tabular format for arrays of similar objects
  expanded             // Traditional multi-line with indentation
};

/** Kind of value found in a table column across all rows that have one. */
enum class table_column_type : uint8_t {
  unknown,
  simple,   // string, bool, or null
  number,
  array,
  object,
  mixed     // rows disagree on kind
};

constexpr uint32_t fractured_no_node32 = 0xFFFFFFFFu;
constexpr uint32_t fractured_no_table = 0xFFFFFFFFu;
constexpr size_t fractured_no_node = ~size_t(0);

struct table_column;

/**
 * Compact open-addressed hash table mapping column keys to column indices.
 * Stores only hashes and indices into the owning std::vector<table_column>,
 * so pointers are never invalidated when the column vector grows.
 */
struct table_column_map {
  enum : uint32_t { empty_slot = 0xFFFFFFFFu };

  struct slot {
    uint64_t hash;
    uint32_t index;
    slot() noexcept : hash(0), index(empty_slot) {}
    slot(uint64_t h, uint32_t idx) noexcept : hash(h), index(idx) {}
  };

  std::vector<slot> slots{};
  size_t count = 0;

  static simdjson_inline uint64_t hash_key(std::string_view key) noexcept {
    const char* p = key.data();
    size_t len = key.size();
    const uint64_t mul = 0x9e3779b97f4a7c15ULL;
    uint64_t h1 = mul ^ (static_cast<uint64_t>(len) * 0xbf58476d1ce4e5b9ULL);
    uint64_t h2 = 0x94d049bb133111ebULL;
    while (len >= 16) {
      uint64_t w1;
      uint64_t w2;
      std::memcpy(&w1, p, 8);
      std::memcpy(&w2, p + 8, 8);
      h1 = (h1 ^ w1) * mul;
      h2 = (h2 ^ w2) * mul;
      p += 16;
      len -= 16;
    }
    if (len >= 8) {
      uint64_t w;
      std::memcpy(&w, p, 8);
      h1 = (h1 ^ w) * mul;
      p += 8;
      len -= 8;
    }
    if (len > 0) {
      uint64_t tail = 0;
      std::memcpy(&tail, p, len);
      h2 = (h2 ^ tail) * mul;
    }
    uint64_t h = h1 ^ (h2 >> 17) ^ (h2 << 47);
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdULL;
    h ^= h >> 33;
    return h;
  }

  void clear() {
    slots.clear();
    count = 0;
  }

  bool empty() const noexcept { return count == 0; }

  void grow();
  size_t find_with_hash(std::string_view key, uint64_t h,
                        const std::vector<table_column>& columns) const noexcept;
  size_t find(std::string_view key, const std::vector<table_column>& columns) const noexcept;
  void insert_with_hash(uint64_t h, size_t col_idx);
  void insert(std::string_view key, size_t col_idx);
};

/** Column of a table-formatted array. */
struct table_column {
  /** Column name for object rows (may be the empty string). */
  std::string key{};
  /** Pre-escaped key with quotes, colon, and optional colon space. */
  std::string formatted_key{};
  /** True for object rows (the column has a key), false for array rows. */
  bool has_key = false;
  /** Cached table_row_is_nested(children) for recursive subcolumns. */
  bool children_nested = false;
  /** Rendered length of key (including quotes and escapes). */
  size_t key_width = 0;
  table_column_type type = table_column_type::unknown;
  /** Widest rendered value in this column (when fully expanding all children). */
  size_t width = 0;
  /** Widest plain value in this column. */
  size_t plain_width = 0;
  /** Subcolumns (only populated if every child is an array or every child is an object). */
  std::vector<table_column> children{};
  /** Lookup index for children when children represent object columns. */
  table_column_map child_key_index{};
};

/** Side-table entry for uniform arrays with columns or 64-bit row widths. */
struct table_metrics {
  std::vector<table_column> columns{};
  table_column_map key_index{};
  size_t table_row_width = 0;
  size_t table_row_width_full = 0;
  bool is_nested = false;
};

/** Whether rows from this column list use nested vs. simple bracket padding.
 * One shared decision, since picking it per-row would misalign width-aligned rows. */
inline bool table_row_is_nested(const std::vector<table_column>& columns) {
  for (const table_column& col : columns) {
    if (col.type == table_column_type::object || col.type == table_column_type::array) {
      return true;
    }
  }
  return false;
}

/**
 * Compact (24-byte), trivially copyable metrics computed for a JSON element
 * during structure analysis. Stored in a flat arena owned by structure_analyzer.
 */
struct element_metrics {
  enum : uint8_t {
    flag_can_inline = 1u << 0,
    flag_is_uniform_array = 1u << 1,
    flag_has_table = 1u << 2,
    flag_has_double_cache = 1u << 3
  };

  /** Estimated character length if rendered inline (minified + spaces). */
  size_t estimated_inline_len = 0;

  /**
   * For arrays and objects: start index of contiguous children in arena.
   * For finite doubles (when flag_has_double_cache is set): byte offset in double_cache_.
   */
  uint32_t first_child = 0;

  /** Number of direct children (0 for scalars). */
  uint32_t child_count = 0;

  /**
   * Aux payload depending on flags:
   * - flag_has_table set: index into structure_analyzer::tables_.
   * - flag_is_uniform_array set (scalar uniform array): row width (== full width).
   * - otherwise (non-uniform array): average child inline length (saturated to UINT32_MAX).
   */
  uint32_t aux = 0;

  /** Nesting depth score (0 = scalar, 1 = flat container, etc.; saturated to UINT16_MAX). */
  uint16_t complexity = 0;

  /** For scalar uniform arrays: the rows' common type. */
  table_column_type scalar_column_type = table_column_type::unknown;

  /** Bitmask of flag_* values. */
  uint8_t flags = 0;

  simdjson_inline bool can_inline() const noexcept { return (flags & flag_can_inline) != 0; }
  simdjson_inline bool is_uniform_array() const noexcept { return (flags & flag_is_uniform_array) != 0; }
  simdjson_inline bool has_table() const noexcept { return (flags & flag_has_table) != 0; }
  simdjson_inline bool has_double_cache() const noexcept { return (flags & flag_has_double_cache) != 0; }
};

/**
 * Analyzes JSON structure to compute metrics for formatting decisions.
 *
 * The analyzer performs a single pass over the DOM to compute:
 * - Complexity (nesting depth)
 * - Estimated inline length
 * - Array uniformity for table detection
 *
 * All node metrics are stored in a compact flat arena to avoid per-node
 * heap allocations during analysis and teardown.
 */
class structure_analyzer {
public:
  /** Default constructor */
  structure_analyzer() : current_opts_(nullptr) {}

  /** Copy constructor - deleted since class has pointer member */
  structure_analyzer(const structure_analyzer&) = delete;

  /** Copy assignment - deleted since class has pointer member */
  structure_analyzer& operator=(const structure_analyzer&) = delete;

  /** Move constructor */
  structure_analyzer(structure_analyzer&&) = default;

  /** Move assignment */
  structure_analyzer& operator=(structure_analyzer&&) = default;

  /**
   * Analyze a DOM element and compute metrics in the internal arena.
   * @return Arena index of the root element's metrics
   */
  size_t analyze(const dom::element& elem, const fractured_json_options& opts);

  /**
   * Clear arena and state.
   */
  void clear();

  /**
   * Analyze an array element directly (for standalone array formatting).
   * @return Arena index of the array's metrics
   */
  size_t analyze_array(const dom::array& arr, const fractured_json_options& opts);

  /**
   * Analyze an object element directly (for standalone object formatting).
   * @return Arena index of the object's metrics
   */
  size_t analyze_object(const dom::object& obj, const fractured_json_options& opts);

  /** Access metrics by arena index (returns an empty metrics object if out of range). */
  simdjson_inline const element_metrics& node_at(size_t idx) const noexcept {
    static const element_metrics empty{};
    return idx < nodes_.size() ? nodes_[idx] : empty;
  }

  /** Access side-table metrics for a uniform array (nullptr if none). */
  simdjson_inline const table_metrics* table_for(const element_metrics& metrics) const noexcept {
    return (metrics.has_table() && metrics.aux < tables_.size()) ? &tables_[metrics.aux] : nullptr;
  }

  /** Effective pruned table row width for a uniform array. */
  simdjson_inline size_t table_row_width_of(const element_metrics& metrics) const noexcept {
    const table_metrics* tm = table_for(metrics);
    return tm ? tm->table_row_width : static_cast<size_t>(metrics.aux);
  }

  /** Effective unpruned table row width for a uniform array. */
  simdjson_inline size_t table_row_width_full_of(const element_metrics& metrics) const noexcept {
    const table_metrics* tm = table_for(metrics);
    return tm ? tm->table_row_width_full : static_cast<size_t>(metrics.aux);
  }

  /** Access cached formatted double text produced during analysis, or empty if uncached. */
  simdjson_inline std::string_view cached_double(const element_metrics& metrics) const noexcept {
    if (metrics.has_double_cache()) {
      const size_t offset = static_cast<size_t>(metrics.first_child);
      if (offset + metrics.estimated_inline_len <= double_cache_size_) {
        const char* base = double_cache_.empty() ? double_cache_inline_ : double_cache_.data();
        return std::string_view(base + offset, metrics.estimated_inline_len);
      }
    }
    return std::string_view();
  }

  /** Decide layout at the given render depth. Kept out of analysis since
   * the same metrics can render inline or expanded at different depths.
   * key_width is the width of the key, colon and colon padding written
   * before the value on its first line (0 if the value has no key). */
  layout_mode decide_layout(const element_metrics& metrics,
                            size_t depth,
                            const fractured_json_options& opts,
                            bool has_trailing_comma = false,
                            size_t key_width = 0) const;

  /** Estimate inline length for a string (including quotes and escaping). */
  size_t estimate_string_length(std::string_view s) const;

private:
  enum : size_t { inline_double_cache_capacity = 128 };

  const fractured_json_options* current_opts_ = nullptr;
  std::vector<element_metrics> nodes_{};
  std::vector<table_metrics> tables_{};
  std::vector<char> double_cache_{};
  size_t double_cache_size_ = 0;
  char double_cache_inline_[inline_double_cache_capacity];

  /** Recursive analysis implementation writing into nodes_[node_idx]. */
  void analyze_element(const dom::element& elem, size_t depth, size_t node_idx);

  /** Analyze an array element into nodes_[node_idx]. */
  void analyze_array(const dom::array& arr, size_t depth, size_t node_idx);

  /** Analyze an object element into nodes_[node_idx]. */
  void analyze_object(const dom::object& obj, size_t depth, size_t node_idx);

  /** Estimate inline length for a number. */
  size_t estimate_number_length(double d, uint32_t& out_cache_offset, bool& out_cached);
  size_t estimate_number_length(int64_t i) const noexcept;
  size_t estimate_number_length(uint64_t u) const noexcept;

  /**
   * Check if a non-scalar array contains uniformly-shaped rows suitable for table
   * formatting, filling in corresponding metrics.
   */
  bool check_array_uniformity(const dom::array& arr, size_t node_idx, size_t depth,
                              table_column_type common, size_t max_child_complexity,
                              size_t max_child_len, size_t max_row_child_count,
                              size_t children_inline_sum);

  static table_column_type classify_table_value(dom::element_type type) noexcept;

  /** Shared driver to build table columns from any row sequence (dom::array or vector). */
  template <typename RowSource>
  void build_table_columns_impl(const RowSource& rows,
                                table_column_type common,
                                std::vector<table_column>& out_columns,
                                table_column_map& out_key_index,
                                bool& out_is_nested,
                                size_t width_limit) const;

  /** Recursively build table columns for a collected vector of values. */
  void build_table_columns(const std::vector<std::pair<dom::element, size_t>>& values,
                            std::vector<table_column>& out_columns,
                            table_column_map& out_key_index,
                            bool& out_is_nested,
                            size_t width_limit) const;

  /** Populate a newly discovered object column's key and rendered width. */
  void init_object_column(table_column& col, std::string_view key) const;

  /** Pre-escape formatted_key for surviving columns of a table that will be formatted. */
  void populate_formatted_keys(std::vector<table_column>& columns) const;

  /** Rendered width of a row, assuming each column's current width. */
  size_t compute_columns_width(const std::vector<table_column>& columns, bool is_nested) const;

  /** Height of a column's recursion (0 = leaf). */
  static size_t column_height(const table_column& column);

  /** Flatten deepest columns of the table. */
  static bool flatten_deepest_columns(std::vector<table_column>& columns);

  /** Bottom-up refresh of column widths after flatten_deepest_columns. */
  void recompute_column_widths(std::vector<table_column>& columns) const;
};

} // namespace internal
} // namespace simdjson

#endif // SIMDJSON_INTERNAL_JSON_STRUCTURE_ANALYZER_H
