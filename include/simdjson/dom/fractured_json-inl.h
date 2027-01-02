#ifndef SIMDJSON_DOM_FRACTURED_JSON_INL_H
#define SIMDJSON_DOM_FRACTURED_JSON_INL_H

#include "simdjson/dom/fractured_json.h"
#include "simdjson/dom/serialization.h"
#include "simdjson/dom/element-inl.h"
#include "simdjson/dom/array-inl.h"
#include "simdjson/dom/object-inl.h"
#include "simdjson/dom/parser-inl.h"
#include "simdjson/padded_string.h"
#include "simdjson/internal/json_escape.h"
#include "simdjson/internal/json_structure_analyzer.h"
#include "simdjson/internal/fractured_formatter.h"

#include <cmath>
#include <algorithm>
#include <cstring>
#include <iterator>
#include <limits>
#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace simdjson {
namespace internal {

//
// Table Column Hash Map Implementation
//

inline void table_column_map::grow() {
  const size_t new_cap = slots.empty() ? 16 : slots.size() * 2;
  std::vector<slot> new_slots(new_cap);
  const size_t mask = new_cap - 1;
  for (const slot& s : slots) {
    if (s.index == empty_slot) {
      continue;
    }
    size_t pos = static_cast<size_t>(s.hash) & mask;
    while (new_slots[pos].index != empty_slot) {
      pos = (pos + 1) & mask;
    }
    new_slots[pos] = s;
  }
  slots.swap(new_slots);
}

inline size_t table_column_map::find_with_hash(std::string_view key,
                                               uint64_t h,
                                               const std::vector<table_column>& columns) const noexcept {
  if (slots.empty()) {
    return columns.size();
  }
  const size_t mask = slots.size() - 1;
  size_t pos = static_cast<size_t>(h) & mask;
  while (true) {
    const slot& s = slots[pos];
    if (s.index == empty_slot) {
      return columns.size();
    }
    if (s.hash == h && columns[s.index].key == key) {
      return static_cast<size_t>(s.index);
    }
    pos = (pos + 1) & mask;
  }
}

inline size_t table_column_map::find(std::string_view key,
                                     const std::vector<table_column>& columns) const noexcept {
  if (slots.empty()) {
    return columns.size();
  }
  return find_with_hash(key, hash_key(key), columns);
}

inline void table_column_map::insert_with_hash(uint64_t h, size_t col_idx) {
  if ((count + 1) * 2 >= slots.size()) {
    grow();
  }
  const size_t mask = slots.size() - 1;
  size_t pos = static_cast<size_t>(h) & mask;
  while (slots[pos].index != empty_slot) {
    pos = (pos + 1) & mask;
  }
  slots[pos] = slot(h, static_cast<uint32_t>(col_idx));
  count++;
}

inline void table_column_map::insert(std::string_view key, size_t col_idx) {
  insert_with_hash(hash_key(key), col_idx);
}

//
// Portable Leading-Zeroes Helper (non-zero 64-bit input)
//

simdjson_inline int fractured_leading_zeroes_u64(uint64_t x) noexcept {
#ifdef _MSC_VER
  unsigned long idx;
#if defined(_M_X64) || defined(_M_ARM64)
  _BitScanReverse64(&idx, x);
  return 63 - static_cast<int>(idx);
#else
  if (_BitScanReverse(&idx, static_cast<unsigned long>(x >> 32))) {
    return 31 - static_cast<int>(idx);
  }
  _BitScanReverse(&idx, static_cast<unsigned long>(x));
  return 63 - static_cast<int>(idx);
#endif
#else
  return __builtin_clzll(x);
#endif
}

template <typename T = void> struct decimal_pow10_table {
  static constexpr uint64_t values[20] = {
      1ULL,
      10ULL,
      100ULL,
      1000ULL,
      10000ULL,
      100000ULL,
      1000000ULL,
      10000000ULL,
      100000000ULL,
      1000000000ULL,
      10000000000ULL,
      100000000000ULL,
      1000000000000ULL,
      10000000000000ULL,
      100000000000000ULL,
      1000000000000000ULL,
      10000000000000000ULL,
      100000000000000000ULL,
      1000000000000000000ULL,
      10000000000000000000ULL
  };
};

#if !SIMDJSON_CPLUSPLUS17
template <typename T> constexpr uint64_t decimal_pow10_table<T>::values[20];
#endif

//
// Structure Analyzer Implementation
//

inline size_t structure_analyzer::analyze(const dom::element& elem,
                                           const fractured_json_options& opts) {
  clear();
  current_opts_ = &opts;
  nodes_.emplace_back();
  analyze_element(elem, 0, 0);
  return 0;
}

inline void structure_analyzer::clear() {
  current_opts_ = nullptr;
  nodes_.clear();
  tables_.clear();
  double_cache_.clear();
  double_cache_size_ = 0;
}

inline size_t structure_analyzer::analyze_array(const dom::array& arr,
                                                 const fractured_json_options& opts) {
  clear();
  current_opts_ = &opts;
  const size_t count = arr.size();
  if (count < internal::JSON_COUNT_MASK) {
    nodes_.reserve(1 + count);
  }
  nodes_.emplace_back();
  analyze_array(arr, 0, 0);
  return 0;
}

inline size_t structure_analyzer::analyze_object(const dom::object& obj,
                                                  const fractured_json_options& opts) {
  clear();
  current_opts_ = &opts;
  const size_t count = obj.size();
  if (count < internal::JSON_COUNT_MASK) {
    nodes_.reserve(1 + count);
  }
  nodes_.emplace_back();
  analyze_object(obj, 0, 0);
  return 0;
}

inline void structure_analyzer::analyze_element(const dom::element& elem, size_t depth, size_t node_idx) {
  switch (elem.type()) {
    case dom::element_type::ARRAY: {
      dom::array arr;
      if (elem.get_array().get(arr) == SUCCESS) {
        analyze_array(arr, depth, node_idx);
        return;
      }
      nodes_[node_idx] = element_metrics{};
      return;
    }
    case dom::element_type::OBJECT: {
      dom::object obj;
      if (elem.get_object().get(obj) == SUCCESS) {
        analyze_object(obj, depth, node_idx);
        return;
      }
      nodes_[node_idx] = element_metrics{};
      return;
    }
    case dom::element_type::STRING: {
      element_metrics& metrics = nodes_[node_idx];
      metrics.flags = element_metrics::flag_can_inline;
      std::string_view str;
      if (elem.get_string().get(str) == SUCCESS) {
        metrics.estimated_inline_len = estimate_string_length(str);
      }
      return;
    }
    case dom::element_type::INT64: {
      element_metrics& metrics = nodes_[node_idx];
      metrics.flags = element_metrics::flag_can_inline;
      int64_t val;
      if (elem.get_int64().get(val) == SUCCESS) {
        metrics.estimated_inline_len = estimate_number_length(val);
      }
      return;
    }
    case dom::element_type::UINT64: {
      element_metrics& metrics = nodes_[node_idx];
      metrics.flags = element_metrics::flag_can_inline;
      uint64_t val;
      if (elem.get_uint64().get(val) == SUCCESS) {
        metrics.estimated_inline_len = estimate_number_length(val);
      }
      return;
    }
    case dom::element_type::DOUBLE: {
      element_metrics& metrics = nodes_[node_idx];
      metrics.flags = element_metrics::flag_can_inline;
      double val;
      if (elem.get_double().get(val) == SUCCESS) {
        uint32_t cache_offset = 0;
        bool cached = false;
        metrics.estimated_inline_len = estimate_number_length(val, cache_offset, cached);
        if (cached) {
          metrics.first_child = cache_offset;
          metrics.flags |= element_metrics::flag_has_double_cache;
        }
      }
      return;
    }
    case dom::element_type::BIGINT: {
      element_metrics& metrics = nodes_[node_idx];
      metrics.flags = element_metrics::flag_can_inline;
      std::string_view digits;
      if (elem.get_bigint().get(digits) == SUCCESS) {
        metrics.estimated_inline_len = digits.size();
      }
      return;
    }
    case dom::element_type::BOOL: {
      element_metrics& metrics = nodes_[node_idx];
      metrics.flags = element_metrics::flag_can_inline;
      bool val;
      if (elem.get_bool().get(val) == SUCCESS) {
        metrics.estimated_inline_len = val ? 4 : 5; // "true" or "false"
      }
      return;
    }
    case dom::element_type::NULL_VALUE: {
      element_metrics& metrics = nodes_[node_idx];
      metrics.flags = element_metrics::flag_can_inline;
      metrics.estimated_inline_len = 4; // "null"
      return;
    }
    default: {
      element_metrics& metrics = nodes_[node_idx];
      metrics.flags = element_metrics::flag_can_inline;
      return;
    }
  }
}

inline void structure_analyzer::analyze_array(const dom::array& arr,
                                              size_t depth,
                                              size_t node_idx) {
  size_t count = arr.size();
  if (simdjson_unlikely(count == internal::JSON_COUNT_MASK)) {
    count = 0;
    for (dom::element unused : arr) {
      (void)unused;
      count++;
    }
  }

  const size_t first_child = nodes_.size();
  if (count > 0) {
    nodes_.resize(first_child + count);
  }

  size_t estimated_inline_len = 2; // "[]"
  size_t children_inline_sum = 0;
  size_t max_child_complexity = 0;
  size_t max_child_len = 0;
  size_t max_row_child_count = 0;
  table_column_type elem_common = table_column_type::unknown;
  bool saw_null = false;
  const size_t comma_len = current_opts_->comma_padding ? 2 : 1; // ", " or ","

  size_t child_idx = 0;
  for (dom::element child : arr) {
    if (child_idx > 0) {
      estimated_inline_len += comma_len;
    }

    const size_t child_node = first_child + child_idx;
    analyze_element(child, depth + 1, child_node);
    const element_metrics& child_metrics = nodes_[child_node];
    estimated_inline_len += child_metrics.estimated_inline_len;
    children_inline_sum += child_metrics.estimated_inline_len;
    const size_t child_complexity = static_cast<size_t>(child_metrics.complexity);
    if (child_complexity > max_child_complexity) {
      max_child_complexity = child_complexity;
    }
    if (child_metrics.estimated_inline_len > max_child_len) {
      max_child_len = child_metrics.estimated_inline_len;
    }
    const size_t row_children = static_cast<size_t>(child_metrics.child_count);
    if (row_children > max_row_child_count) {
      max_row_child_count = row_children;
    }

    table_column_type t = classify_table_value(child.type());
    if (t == table_column_type::unknown) {
      saw_null = true;
    } else if (elem_common == table_column_type::unknown) {
      elem_common = t;
    } else if (t != elem_common) {
      elem_common = table_column_type::mixed;
    }

    child_idx++;
  }

  const size_t complexity = 1 + max_child_complexity;
  element_metrics metrics;
  metrics.complexity = complexity > (std::numeric_limits<uint16_t>::max)()
      ? (std::numeric_limits<uint16_t>::max)() : static_cast<uint16_t>(complexity);
  metrics.child_count = static_cast<uint32_t>(child_idx);
  metrics.first_child = static_cast<uint32_t>(first_child);
  if (child_idx > 0) {
    const size_t avg_len = children_inline_sum / child_idx;
    metrics.aux = avg_len > (std::numeric_limits<uint32_t>::max)()
        ? (std::numeric_limits<uint32_t>::max)() : static_cast<uint32_t>(avg_len);
  }

  // Bracket padding "[ 1, 2 ]" vs "[1, 2]"
  bool use_bracket_padding = (max_child_complexity >= 1)
      ? current_opts_->nested_bracket_padding : current_opts_->simple_bracket_padding;
  if (use_bracket_padding && child_idx > 0) {
    estimated_inline_len += 2;
  }
  metrics.estimated_inline_len = estimated_inline_len;
  if (complexity <= current_opts_->max_inline_complexity) {
    metrics.flags |= element_metrics::flag_can_inline;
  }

  nodes_[node_idx] = metrics;

  // Check for uniform array (table formatting, or aligned compact multiline).
  bool wants_table_columns =
      (current_opts_->enable_table_format &&
       max_child_complexity <= current_opts_->max_table_row_complexity) ||
      (current_opts_->enable_compact_multiline &&
       max_child_complexity <= current_opts_->max_compact_array_complexity);
  if (wants_table_columns && child_idx > 0) {
    if (max_child_complexity == 0) {
      // Every child is a scalar, so table_columns would be empty and uniformity
      // is already determined by elem_common and max_child_len.
      if (elem_common == table_column_type::number ||
          elem_common == table_column_type::simple) {
        nodes_[node_idx].flags |= element_metrics::flag_is_uniform_array;
        nodes_[node_idx].scalar_column_type = elem_common;
        if (max_child_len < fractured_no_table) {
          nodes_[node_idx].aux = static_cast<uint32_t>(max_child_len);
        } else {
          table_metrics tm;
          tm.table_row_width = max_child_len;
          tm.table_row_width_full = max_child_len;
          nodes_[node_idx].aux = static_cast<uint32_t>(tables_.size());
          nodes_[node_idx].flags |= element_metrics::flag_has_table;
          tables_.push_back(std::move(tm));
        }
      }
    } else if (!saw_null && (elem_common == table_column_type::object ||
                             elem_common == table_column_type::array)) {
      if (check_array_uniformity(arr, node_idx, depth, elem_common, max_child_complexity,
                                 max_child_len, max_row_child_count, children_inline_sum)) {
        nodes_[node_idx].flags |= element_metrics::flag_is_uniform_array;
      }
    }
  }
}

inline void structure_analyzer::analyze_object(const dom::object& obj,
                                               size_t depth,
                                               size_t node_idx) {
  size_t count = obj.size();
  if (simdjson_unlikely(count == internal::JSON_COUNT_MASK)) {
    count = 0;
    for (dom::key_value_pair unused : obj) {
      (void)unused;
      count++;
    }
  }

  const size_t first_child = nodes_.size();
  if (count > 0) {
    nodes_.resize(first_child + count);
  }

  size_t estimated_inline_len = 2; // "{}"
  size_t max_child_complexity = 0;
  const size_t comma_len = current_opts_->comma_padding ? 2 : 1; // ", " or ","
  const size_t colon_len = current_opts_->colon_padding ? 2 : 1; // ": " or ":"

  size_t child_idx = 0;
  for (dom::key_value_pair field : obj) {
    if (child_idx > 0) {
      estimated_inline_len += comma_len;
    }

    // Key length: quotes + key + colon (+ space)
    estimated_inline_len += estimate_string_length(field.key) + colon_len;

    const size_t child_node = first_child + child_idx;
    analyze_element(field.value, depth + 1, child_node);
    const element_metrics& child_metrics = nodes_[child_node];
    estimated_inline_len += child_metrics.estimated_inline_len;
    const size_t child_complexity = static_cast<size_t>(child_metrics.complexity);
    if (child_complexity > max_child_complexity) {
      max_child_complexity = child_complexity;
    }
    child_idx++;
  }

  const size_t complexity = 1 + max_child_complexity;
  element_metrics metrics;
  metrics.complexity = complexity > (std::numeric_limits<uint16_t>::max)()
      ? (std::numeric_limits<uint16_t>::max)() : static_cast<uint16_t>(complexity);
  metrics.child_count = static_cast<uint32_t>(child_idx);
  metrics.first_child = static_cast<uint32_t>(first_child);

  // Bracket padding '{ "a": 1 }' vs '{"a": 1}'
  bool use_bracket_padding = (max_child_complexity >= 1)
      ? current_opts_->nested_bracket_padding : current_opts_->simple_bracket_padding;
  if (use_bracket_padding && child_idx > 0) {
    estimated_inline_len += 2;
  }
  metrics.estimated_inline_len = estimated_inline_len;
  if (complexity <= current_opts_->max_inline_complexity) {
    metrics.flags |= element_metrics::flag_can_inline;
  }

  nodes_[node_idx] = metrics;
}

inline size_t structure_analyzer::estimate_string_length(std::string_view s) const {
  return 2 + escape_best::escaped_string_length(s);
}

inline size_t structure_analyzer::estimate_number_length(double d, uint32_t& out_cache_offset,
                                                         bool& out_cached) {
  out_cache_offset = 0;
  out_cached = false;
  if (!std::isfinite(d)) {
#if SIMDJSON_ENABLE_NAN_INF
    if (std::isnan(d)) {
      return 3; // "NaN"
    } else if (d < 0) {
      return 9; // "-Infinity"
    } else {
      return 8; // "Infinity"
    }
#else
    return 4; // "null" for invalid numbers
#endif
  }
  // Must match base_formatter::number(double), which serializes finite values
  // with internal::to_chars (shortest round-trip). Cache the formatted bytes
  // inline for small documents and spill to double_cache_ for larger ones so
  // format_scalar can copy them without running to_chars twice.
  const size_t offset = double_cache_size_;
  const size_t needed = offset + simdjson::internal::to_chars_buffer_size;
  char *start;
  if (double_cache_.empty() && needed <= inline_double_cache_capacity) {
    start = double_cache_inline_ + offset;
  } else {
    if (double_cache_.empty()) {
      const size_t initial_cap = needed < 512 ? 512 : needed;
      double_cache_.resize(initial_cap);
      if (offset > 0) {
        std::memcpy(double_cache_.data(), double_cache_inline_, offset);
      }
    } else if (simdjson_unlikely(needed > double_cache_.size())) {
      const size_t doubled = double_cache_.size() * 2;
      double_cache_.resize(needed < doubled ? doubled : needed);
    }
    start = double_cache_.data() + offset;
  }
  char *end = simdjson::internal::to_chars(start, start + simdjson::internal::to_chars_buffer_size, d);
  const size_t len = static_cast<size_t>(end - start);
  if (simdjson_likely(offset < fractured_no_node32)) {
    double_cache_size_ = offset + len;
    out_cache_offset = static_cast<uint32_t>(offset);
    out_cached = true;
  }
  return len;
}

inline size_t structure_analyzer::estimate_number_length(int64_t i) const noexcept {
  if (i < 0) {
    // Unsigned negation handles INT64_MIN without signed overflow.
    return 1 + estimate_number_length(uint64_t(0) - static_cast<uint64_t>(i));
  }
  return estimate_number_length(static_cast<uint64_t>(i));
}

inline size_t structure_analyzer::estimate_number_length(uint64_t u) const noexcept {
  // Division-free O(1) decimal digit count for all 64-bit unsigned integers.
  const unsigned bits = static_cast<unsigned>(63 - fractured_leading_zeroes_u64(u | 1ULL));
  const unsigned approx = (bits * 1233u) >> 12;
  return static_cast<size_t>(1u + approx + (u >= decimal_pow10_table<>::values[approx + 1] ? 1u : 0u));
}

inline table_column_type structure_analyzer::classify_table_value(dom::element_type type) noexcept {
  switch (type) {
    case dom::element_type::OBJECT: return table_column_type::object;
    case dom::element_type::ARRAY: return table_column_type::array;
    case dom::element_type::INT64:
    case dom::element_type::UINT64:
    case dom::element_type::DOUBLE:
    case dom::element_type::BIGINT: return table_column_type::number;
    case dom::element_type::NULL_VALUE: return table_column_type::unknown;
    default: return table_column_type::simple; // string, bool
  }
}

inline void structure_analyzer::init_object_column(table_column& col, std::string_view key) const {
  col.key.assign(key.data(), key.size());
  col.has_key = true;
  col.key_width = estimate_string_length(key);
}

inline void structure_analyzer::populate_formatted_keys(std::vector<table_column>& columns) const {
  const bool colon_pad = current_opts_->colon_padding;
  const size_t suffix_len = colon_pad ? 2 : 1; // ": " or ":"
  for (table_column& col : columns) {
    if (col.has_key) {
      // col.key_width is already 2 + escaped_len. Add 4 bytes of write margin
      // beyond the final length because escape_json_char always stores 6 bytes
      // for control characters (even 2-byte escapes such as \n).
      const size_t final_len = col.key_width + suffix_len;
      col.formatted_key.resize(final_len + 4);
      char* dst = &col.formatted_key[0];
      *dst++ = '"';
      dst += escape_best::write_string_escaped(col.key, dst);
      *dst++ = '"';
      *dst++ = ':';
      if (colon_pad) {
        *dst++ = ' ';
      }
      col.formatted_key.resize(final_len);
    }
    if (!col.children.empty()) {
      populate_formatted_keys(col.children);
    }
  }
}

struct vector_row_source {
  const std::vector<std::pair<dom::element, size_t>>& vals;
  template <typename Fn>
  void for_each(Fn&& cb) const {
    for (const auto& v : vals) {
      if (!cb(v.first, v.second)) {
        break;
      }
    }
  }
};

struct array_row_source {
  const dom::array& array_ref;
  size_t first;
  size_t count;
  template <typename Fn>
  void for_each(Fn&& cb) const {
    size_t row_idx = 0;
    for (dom::element elem : array_ref) {
      const size_t row_node = (row_idx < count) ? (first + row_idx) : fractured_no_node;
      if (!cb(elem, row_node)) {
        break;
      }
      row_idx++;
    }
  }
};

template <typename RowSource>
inline void structure_analyzer::build_table_columns_impl(
    const RowSource& rows,
    table_column_type common,
    std::vector<table_column>& out_columns,
    table_column_map& out_key_index,
    bool& out_is_nested,
    size_t width_limit) const {
  out_columns.clear();
  out_key_index.clear();
  out_is_nested = false;

  const size_t comma_len = current_opts_->comma_padding ? 2 : 1;
  const size_t colon_len = current_opts_->colon_padding ? 2 : 1;
  size_t min_row_width = 2; // "{}" or "[]"
  bool aborted = false;
  std::vector<size_t> column_counts;

  // Pass 1: discover columns, detect duplicate keys, and compute column types
  // and plain_widths directly without allocating per-column value vectors for
  // leaf columns.
  if (common == table_column_type::object) {
    // Last row (1-based) that filled each column, to detect duplicate keys.
    std::vector<size_t> column_last_row;
    size_t row = 0;
    rows.for_each([&](const dom::element& elem, size_t row_node) -> bool {
      if (elem.type() != dom::element_type::OBJECT) {
        return true;
      }
      dom::object obj;
      if (elem.get_object().get(obj) != SUCCESS) {
        return true;
      }

      row++;
      const element_metrics* row_m = (row_node != fractured_no_node) ? &nodes_[row_node] : nullptr;
      size_t field_idx = 0;
      for (dom::key_value_pair field : obj) {
        size_t col_idx = out_columns.size();
        uint64_t key_hash = 0;
        bool hashed = false;
        // Fast path: when rows share key order, match directly without hashing.
        if (field_idx < out_columns.size() && out_columns[field_idx].key == field.key) {
          col_idx = field_idx;
        } else if (!out_key_index.empty()) {
          key_hash = table_column_map::hash_key(field.key);
          hashed = true;
          col_idx = out_key_index.find_with_hash(field.key, key_hash, out_columns);
        }

        if (col_idx == out_columns.size()) {
          out_columns.emplace_back();
          table_column& col = out_columns.back();
          init_object_column(col, field.key);
          out_key_index.insert_with_hash(hashed ? key_hash : table_column_map::hash_key(field.key), col_idx);
          column_last_row.push_back(0);
          column_counts.push_back(0);
          min_row_width += col.key_width + colon_len + 1 + (col_idx > 0 ? comma_len : 0);
          if (width_limit != fractured_no_node && min_row_width > width_limit) {
            aborted = true;
            return false;
          }
        }

        // A row with a duplicate key cannot be laid out as a table: each
        // column holds one value per row, so the later duplicates would be
        // lost. Returning no columns also disables the aligned compact
        // multiline layout for this array, which needs the same columns.
        if (column_last_row[col_idx] == row) {
          aborted = true;
          return false;
        }
        column_last_row[col_idx] = row;
        column_counts[col_idx]++;

        table_column& col = out_columns[col_idx];
        table_column_type vt = classify_table_value(field.value.type());
        if (vt != table_column_type::unknown) {
          if (col.type == table_column_type::unknown) {
            col.type = vt;
          } else if (vt != col.type) {
            col.type = table_column_type::mixed;
          }
        }
        if (row_m && field_idx < row_m->child_count) {
          col.plain_width = (std::max)(col.plain_width,
                                       nodes_[static_cast<size_t>(row_m->first_child) + field_idx].estimated_inline_len);
        }
        field_idx++;
      }
      return true;
    });
  } else { // array: columns by position
    rows.for_each([&](const dom::element& elem, size_t row_node) -> bool {
      if (elem.type() != dom::element_type::ARRAY) {
        return true;
      }
      dom::array sub_arr;
      if (elem.get_array().get(sub_arr) != SUCCESS) {
        return true;
      }

      const element_metrics* row_m = (row_node != fractured_no_node) ? &nodes_[row_node] : nullptr;
      size_t idx = 0;
      for (dom::element item : sub_arr) {
        if (out_columns.size() <= idx) {
          out_columns.emplace_back();
          column_counts.push_back(0);
          min_row_width += 1 + (idx > 0 ? comma_len : 0);
          if (width_limit != fractured_no_node && min_row_width > width_limit) {
            aborted = true;
            return false;
          }
        }
        column_counts[idx]++;
        table_column& col = out_columns[idx];
        table_column_type vt = classify_table_value(item.type());
        if (vt != table_column_type::unknown) {
          if (col.type == table_column_type::unknown) {
            col.type = vt;
          } else if (vt != col.type) {
            col.type = table_column_type::mixed;
          }
        }
        if (row_m && idx < row_m->child_count) {
          col.plain_width = (std::max)(col.plain_width,
                                       nodes_[static_cast<size_t>(row_m->first_child) + idx].estimated_inline_len);
        }
        idx++;
      }
      return true;
    });
  }

  if (aborted) {
    out_columns.clear();
    out_key_index.clear();
    return;
  }

  bool has_nested_col = false;
  for (table_column& col : out_columns) {
    col.width = col.plain_width;
    if (col.type == table_column_type::object || col.type == table_column_type::array) {
      has_nested_col = true;
    }
  }
  out_is_nested = has_nested_col;

  if (!has_nested_col) {
    return;
  }

  // Pass 2 (only when nested columns exist): gather values solely for nested
  // columns, reserving only each column's actual occurrence count.
  std::vector<std::vector<std::pair<dom::element, size_t>>> nested_values(out_columns.size());
  for (size_t i = 0; i < out_columns.size(); i++) {
    if (out_columns[i].type == table_column_type::object ||
        out_columns[i].type == table_column_type::array) {
      nested_values[i].reserve(column_counts[i]);
    }
  }

  if (common == table_column_type::object) {
    rows.for_each([&](const dom::element& elem, size_t row_node) -> bool {
      if (elem.type() != dom::element_type::OBJECT) {
        return true;
      }
      dom::object obj;
      if (elem.get_object().get(obj) != SUCCESS) {
        return true;
      }
      const element_metrics* row_m = (row_node != fractured_no_node) ? &nodes_[row_node] : nullptr;
      size_t field_idx = 0;
      for (dom::key_value_pair field : obj) {
        size_t col_idx = (field_idx < out_columns.size() && out_columns[field_idx].key == field.key)
            ? field_idx : out_key_index.find(field.key, out_columns);
        if (col_idx < out_columns.size() &&
            (out_columns[col_idx].type == table_column_type::object ||
             out_columns[col_idx].type == table_column_type::array)) {
          const size_t field_node = (row_m && field_idx < row_m->child_count)
              ? (static_cast<size_t>(row_m->first_child) + field_idx) : fractured_no_node;
          nested_values[col_idx].emplace_back(field.value, field_node);
        }
        field_idx++;
      }
      return true;
    });
  } else {
    rows.for_each([&](const dom::element& elem, size_t row_node) -> bool {
      if (elem.type() != dom::element_type::ARRAY) {
        return true;
      }
      dom::array sub_arr;
      if (elem.get_array().get(sub_arr) != SUCCESS) {
        return true;
      }
      const element_metrics* row_m = (row_node != fractured_no_node) ? &nodes_[row_node] : nullptr;
      size_t idx = 0;
      for (dom::element item : sub_arr) {
        if (idx < out_columns.size() &&
            (out_columns[idx].type == table_column_type::object ||
             out_columns[idx].type == table_column_type::array)) {
          const size_t item_node = (row_m && idx < row_m->child_count)
              ? (static_cast<size_t>(row_m->first_child) + idx) : fractured_no_node;
          nested_values[idx].emplace_back(item, item_node);
        }
        idx++;
      }
      return true;
    });
  }

  for (size_t i = 0; i < out_columns.size(); i++) {
    if (out_columns[i].type == table_column_type::object ||
        out_columns[i].type == table_column_type::array) {
      build_table_columns(nested_values[i], out_columns[i].children,
                          out_columns[i].child_key_index, out_columns[i].children_nested,
                          fractured_no_node);
      if (!out_columns[i].children.empty()) {
        out_columns[i].width = compute_columns_width(out_columns[i].children,
                                                     out_columns[i].children_nested);
      }
    }
  }
}

inline void structure_analyzer::build_table_columns(
    const std::vector<std::pair<dom::element, size_t>>& values,
    std::vector<table_column>& out_columns,
    table_column_map& out_key_index,
    bool& out_is_nested,
    size_t width_limit) const {
  out_columns.clear();
  out_key_index.clear();
  out_is_nested = false;
  if (values.empty()) {
    return;
  }

  table_column_type common = table_column_type::unknown;
  for (const auto& v : values) {
    table_column_type t = classify_table_value(v.first.type());
    // Null cannot be projected into object or array columns. Keep these
    // values intact by falling back to ordinary value formatting.
    if (t == table_column_type::unknown) {
      return;
    }
    if (common == table_column_type::unknown) {
      common = t;
    } else if (t != common) {
      common = table_column_type::mixed;
      break;
    }
  }
  if (common != table_column_type::object && common != table_column_type::array) {
    return;
  }

  vector_row_source src{values};
  build_table_columns_impl(src, common, out_columns, out_key_index,
                           out_is_nested, width_limit);
}

inline bool structure_analyzer::check_array_uniformity(const dom::array& arr,
                                                        size_t node_idx,
                                                        size_t depth,
                                                        table_column_type common,
                                                        size_t max_child_complexity,
                                                        size_t max_child_len,
                                                        size_t max_row_child_count,
                                                        size_t children_inline_sum) {
  const size_t row_indent_width = (depth + 1) * current_opts_->indent_spaces;
  const size_t budget = (row_indent_width + 1 >= current_opts_->max_total_line_length)
      ? 0 : current_opts_->max_total_line_length - row_indent_width - 1;
  const size_t row_pack_space = (row_indent_width >= current_opts_->max_total_line_length)
      ? 0 : current_opts_->max_total_line_length - row_indent_width;
  const size_t comma_len = current_opts_->comma_padding ? 2 : 1;
  const size_t colon_len = current_opts_->colon_padding ? 2 : 1;

  const element_metrics& m = nodes_[node_idx];
  const size_t first_child = static_cast<size_t>(m.first_child);
  const size_t child_count = static_cast<size_t>(m.child_count);
  const bool non_uniform_compact_possible =
      current_opts_->enable_compact_multiline &&
      static_cast<size_t>(m.complexity) <= current_opts_->max_compact_array_complexity + 1 &&
      child_count >= current_opts_->min_compact_array_row_items &&
      (comma_len + children_inline_sum / child_count) * current_opts_->min_compact_array_row_items <= row_pack_space;

  // Compute a provable lower bound on the final table row width that holds
  // regardless of bracket-padding differences inside nested cells:
  // - For flat rows (max_child_complexity == 1), every cell is a scalar, so
  //   table_row_is_nested is always false and table_row_width >= max_child_len.
  // - For nested rows (max_child_complexity >= 2), each column still takes at
  //   least 1 value char (plus empty key + colon for objects) and a separator.
  size_t min_possible_row_width = 2;
  if (max_child_complexity == 1) {
    min_possible_row_width = max_child_len;
  } else if (max_row_child_count > 0) {
    const size_t min_col_width = (common == table_column_type::object) ? (colon_len + 3) : 1;
    min_possible_row_width = 2 + max_row_child_count * min_col_width +
                             (max_row_child_count - 1) * comma_len;
  }

  if (current_opts_->min_compact_array_row_items >= 1 && min_possible_row_width > budget) {
    if (!non_uniform_compact_possible) {
      return false;
    }
    if (common == table_column_type::array) {
      // Array rows never have duplicate keys, so the table would always be
      // non-empty and over budget.
      table_metrics tm;
      tm.table_row_width = budget + 1;
      tm.table_row_width_full = budget + 1;
      nodes_[node_idx].aux = static_cast<uint32_t>(tables_.size());
      nodes_[node_idx].flags |= element_metrics::flag_has_table;
      tables_.push_back(std::move(tm));
      return true;
    }
  }

  const size_t width_limit =
      (current_opts_->min_compact_array_row_items >= 1 && !non_uniform_compact_possible)
          ? budget : fractured_no_node;

  table_metrics tm;
  array_row_source src{arr, first_child, child_count};
  build_table_columns_impl(src, common, tm.columns, tm.key_index,
                           tm.is_nested, width_limit);
  if (tm.columns.empty()) {
    return false;
  }

  const size_t full_width = compute_columns_width(tm.columns, tm.is_nested);
  tm.table_row_width_full = full_width;

  size_t width = full_width;
  while (width > budget && flatten_deepest_columns(tm.columns)) {
    recompute_column_widths(tm.columns);
    width = compute_columns_width(tm.columns, tm.is_nested);
  }

  tm.table_row_width = width;
  // Only pre-escape formatted keys for surviving columns if this array can
  // actually be laid out as a table or aligned compact multiline.
  const bool can_format_table = (width <= budget) ||
      (current_opts_->enable_compact_multiline &&
       static_cast<size_t>(m.complexity) <= current_opts_->max_compact_array_complexity + 1 &&
       child_count >= current_opts_->min_compact_array_row_items &&
       (full_width + comma_len) * current_opts_->min_compact_array_row_items <= row_pack_space);
  if (can_format_table) {
    populate_formatted_keys(tm.columns);
  } else {
    tm.columns.clear();
    tm.key_index.clear();
  }
  nodes_[node_idx].aux = static_cast<uint32_t>(tables_.size());
  nodes_[node_idx].flags |= element_metrics::flag_has_table;
  tables_.push_back(std::move(tm));
  return true;
}

inline size_t structure_analyzer::compute_columns_width(const std::vector<table_column>& columns,
                                                        bool is_nested) const {
  size_t width = 2; // "{}" or "[]"
  if (is_nested ? current_opts_->nested_bracket_padding : current_opts_->simple_bracket_padding) {
    width += 2;
  }

  const size_t colon_len = current_opts_->colon_padding ? 2 : 1;
  for (const table_column& col : columns) {
    if (col.has_key) {
      width += col.key_width + colon_len;
    }
    width += col.width;
  }
  if (columns.size() > 1) {
    width += (columns.size() - 1) * (current_opts_->comma_padding ? 2 : 1);
  }
  return width;
}

inline size_t structure_analyzer::column_height(const table_column& column) {
  size_t height = 0;
  for (const table_column& child : column.children) {
    height = (std::max)(height, column_height(child));
  }
  return column.children.empty() ? 0 : height + 1;
}

inline bool structure_analyzer::flatten_deepest_columns(std::vector<table_column>& columns) {
  size_t max_height = 0;
  for (const table_column& col : columns) {
    max_height = (std::max)(max_height, column_height(col));
  }

  bool changed = false;
  for (table_column& col : columns) {
    if (column_height(col) != max_height || max_height == 0) {
      continue;
    }
    if (max_height == 1) {
      col.children.clear();
      col.child_key_index.clear();
      col.children_nested = false;
      col.width = col.plain_width;
      changed = true;
    } else {
      changed |= flatten_deepest_columns(col.children);
    }
  }
  return changed;
}

inline void structure_analyzer::recompute_column_widths(std::vector<table_column>& columns) const {
  for (table_column& col : columns) {
    if (!col.children.empty()) {
      recompute_column_widths(col.children);
      col.width = compute_columns_width(col.children, col.children_nested);
    }
  }
}

inline layout_mode structure_analyzer::decide_layout(const element_metrics& metrics,
                                                      size_t depth,
                                                      const fractured_json_options& opts,
                                                      bool has_trailing_comma,
                                                      size_t key_width) const {
  if (metrics.child_count == 0) {
    return layout_mode::single_line;
  }

  long long signed_depth = static_cast<long long>(depth);
  bool depth_allows_inline_or_compact = signed_depth > opts.always_expand_depth;
  bool depth_allows_table = signed_depth >= opts.always_expand_depth;

  // Check inline feasibility
  size_t reserved_width = depth * opts.indent_spaces + key_width +
                          (has_trailing_comma ? 1 : 0);
  if (depth_allows_inline_or_compact && metrics.can_inline() &&
      metrics.estimated_inline_len + reserved_width <= opts.max_total_line_length) {
    return layout_mode::single_line;
  }

  // Rows (table's or compact multiline's) render one level deeper than the
  // array itself.
  size_t row_indent_width = (depth + 1) * opts.indent_spaces;

  // Check compact multiline
  // for uniform arrays fall back to table if we would have to flatten any formatting
  bool compact_multiline_enabled = opts.enable_compact_multiline &&
      static_cast<size_t>(metrics.complexity) <= opts.max_compact_array_complexity + 1 &&
      static_cast<size_t>(metrics.child_count) >= opts.min_compact_array_row_items;
  if (depth_allows_inline_or_compact && compact_multiline_enabled) {
    bool aligned = metrics.is_uniform_array();
    size_t comma_width = opts.comma_padding ? 2 : 1;
    size_t avg_item_width;
    if (aligned) {
      avg_item_width = table_row_width_full_of(metrics) + comma_width;
    } else {
      avg_item_width = comma_width + static_cast<size_t>(metrics.aux);
    }

    size_t row_pack_space = (row_indent_width >= opts.max_total_line_length)
        ? 0 : opts.max_total_line_length - row_indent_width;
    if (avg_item_width * opts.min_compact_array_row_items <= row_pack_space) {
      return layout_mode::compact_multiline;
    }
  }

  // Check Table mode
  if (depth_allows_table && opts.enable_table_format &&
      metrics.is_uniform_array() &&
      table_row_width_of(metrics) + 1 + row_indent_width <= opts.max_total_line_length) {
    return layout_mode::table;
  }

  return layout_mode::expanded;
}

//
// Fractured Formatter Implementation
//

inline fractured_formatter::fractured_formatter(const fractured_json_options& opts)
    : options_(opts) {}

simdjson_inline void fractured_formatter::print_newline() {
  if (current_layout_ == layout_mode::single_line) {
    return; // No newlines in inline mode
  }
  // Like the reference FracturedJson implementation, do not end a line with
  // white space: the padding that aligns a value in a column is only needed
  // when something follows it on the same line.
  buffer.trim_trailing_spaces();
  one_char('\n');
  current_line_length_ = 0;
}

simdjson_inline void fractured_formatter::print_indents(size_t depth) {
  if (current_layout_ == layout_mode::single_line) {
    return; // No indentation in inline mode
  }
  const size_t count = depth * options_.indent_spaces;
  if (count > 0) {
    spaces(count);
    current_line_length_ += count;
  }
}

simdjson_inline void fractured_formatter::print_space() {
  one_char(' ');
  current_line_length_++;
}

simdjson_inline void fractured_formatter::spaces(size_t count) {
  if (count == 0) {
    return;
  }
  if (count <= 16) {
    char *out = buffer.reserve(16);
    std::memcpy(out, "                ", 16);
    buffer.set_end(out + count);
    return;
  }
  buffer.append_n(' ', count);
}

simdjson_inline void fractured_formatter::reserve(size_t n) {
  if (n > 0) {
    (void)buffer.reserve(n);
  }
}

simdjson_inline size_t fractured_formatter::size() const noexcept {
  return buffer.str().size();
}

inline void fractured_formatter::set_layout_mode(layout_mode mode) {
  current_layout_ = mode;
}

inline layout_mode fractured_formatter::get_layout_mode() const {
  return current_layout_;
}

inline void fractured_formatter::track_line_length(size_t chars) {
  current_line_length_ += chars;
}

inline bool fractured_formatter::should_break_line(size_t upcoming_length) const {
  return (current_line_length_ + upcoming_length) > options_.max_total_line_length;
}

inline const fractured_json_options& fractured_formatter::options() const {
  return options_;
}

//
// Fractured String Builder Implementation
//

inline fractured_string_builder::fractured_string_builder(const fractured_json_options& opts)
    : format_(opts), analyzer_{}, options_(opts) {}

inline void fractured_string_builder::reserve_for_metrics(const element_metrics& metrics) {
  const size_t est = metrics.estimated_inline_len;
  // Keep small documents inside base_formatter's 64-byte inline buffer without
  // forcing a heap allocation.
  if (est < 48) {
    return;
  }
  const size_t extra = (est >> 2) + 64;
  if (est <= (~size_t(0)) - extra) {
    format_.reserve(est + extra);
  }
}

inline void fractured_string_builder::append(const dom::element& value) {
  // Fast path for scalar roots and delegation to container overloads (which
  // also fast-path empty containers and pre-reserve root arena slots).
  switch (value.type()) {
    case dom::element_type::ARRAY: {
      dom::array arr;
      if (value.get_array().get(arr) == SUCCESS) {
        append(arr);
      }
      return;
    }
    case dom::element_type::OBJECT: {
      dom::object obj;
      if (value.get_object().get(obj) == SUCCESS) {
        append(obj);
      }
      return;
    }
    default:
      format_scalar(value, element_metrics{});
      return;
  }
}

inline void fractured_string_builder::append(const dom::array& value) {
  if (value.size() == 0) {
    format_.start_array();
    format_.end_array();
    return;
  }
  size_t root_idx = analyzer_.analyze_array(value, options_);
  const element_metrics& metrics = analyzer_.node_at(root_idx);
  reserve_for_metrics(metrics);
  format_array(value, metrics, 0);
}

inline void fractured_string_builder::append(const dom::object& value) {
  if (value.size() == 0) {
    format_.start_object();
    format_.end_object();
    return;
  }
  size_t root_idx = analyzer_.analyze_object(value, options_);
  const element_metrics& metrics = analyzer_.node_at(root_idx);
  reserve_for_metrics(metrics);
  format_object(value, metrics, 0);
}

simdjson_inline void fractured_string_builder::clear() {
  format_.clear();
  analyzer_.clear();
  scratch_found_.clear();
  scratch_values_.clear();
  scratch_metrics_.clear();
}

simdjson_inline std::string_view fractured_string_builder::str() const {
  return format_.str();
}

inline void fractured_string_builder::format_element(const dom::element& elem,
                                                       const element_metrics& metrics,
                                                       size_t depth,
                                                       bool has_trailing_comma,
                                                       size_t key_width) {
  switch (elem.type()) {
    case dom::element_type::ARRAY: {
      dom::array arr;
      if (elem.get_array().get(arr) == SUCCESS) {
        format_array(arr, metrics, depth, has_trailing_comma, key_width);
      }
      break;
    }
    case dom::element_type::OBJECT: {
      dom::object obj;
      if (elem.get_object().get(obj) == SUCCESS) {
        format_object(obj, metrics, depth, has_trailing_comma, key_width);
      }
      break;
    }
    default:
      format_scalar(elem, metrics);
      break;
  }
}

inline void fractured_string_builder::format_array(const dom::array& arr,
                                                    const element_metrics& metrics,
                                                    size_t depth,
                                                    bool has_trailing_comma,
                                                    size_t key_width) {
  layout_mode layout = analyzer_.decide_layout(metrics, depth, options_,
                                               has_trailing_comma, key_width);
  switch (layout) {
    case layout_mode::single_line:
      format_array_inline(arr, metrics);
      break;
    case layout_mode::compact_multiline:
      format_array_compact_multiline(arr, metrics, depth);
      break;
    case layout_mode::table:
      format_array_as_table(arr, metrics, depth);
      break;
    case layout_mode::expanded:
    default:
      format_array_expanded(arr, metrics, depth);
      break;
  }
}

// The children of an inline value are written inline as well. Going through
// format_element() would let decide_layout() pick another layout for them
// (e.g. at a depth not past always_expand_depth), which a single line cannot
// show: it would only add table padding and drop the comma padding.
inline void fractured_string_builder::format_element_inline(const dom::element& elem,
                                                              const element_metrics& metrics) {
  switch (elem.type()) {
    case dom::element_type::ARRAY: {
      dom::array arr;
      if (elem.get_array().get(arr) == SUCCESS) {
        format_array_inline(arr, metrics);
      }
      break;
    }
    case dom::element_type::OBJECT: {
      dom::object obj;
      if (elem.get_object().get(obj) == SUCCESS) {
        format_object_inline(obj, metrics);
      }
      break;
    }
    default:
      format_scalar(elem, metrics);
      break;
  }
}

inline void fractured_string_builder::format_array_inline(const dom::array& arr,
                                                            const element_metrics& metrics) {
  scoped_single_line_mode single_line(format_);

  format_.start_array();

  bool first = true;
  bool empty = true;
  size_t child_idx = 0;
  const bool pad_brackets = bracket_padding_for(metrics);
  const size_t first_child = static_cast<size_t>(metrics.first_child);
  const size_t child_count = static_cast<size_t>(metrics.child_count);
  for (dom::element elem : arr) {
    empty = false;
    if (!first) {
      format_.comma();
      if (options_.comma_padding) {
        format_.print_space();
      }
    } else if (pad_brackets) {
      format_.print_space();
    }
    first = false;
    const size_t child_node = (child_idx < child_count) ? (first_child + child_idx) : fractured_no_node;
    format_element_inline(elem, analyzer_.node_at(child_node));
    child_idx++;
  }

  if (pad_brackets && !empty) {
    format_.print_space();
  }
  format_.end_array();
}

inline void fractured_string_builder::format_array_compact_multiline(const dom::array& arr,
                                                                       const element_metrics& metrics,
                                                                       size_t depth) {
  if (metrics.is_uniform_array()) {
    format_array_compact_multiline_aligned(arr, metrics, depth);
    return;
  }

  format_.start_array();
  format_.print_newline();
  format_.print_indents(depth + 1);

  bool first = true;
  bool prev_item_was_expanded = false;
  size_t child_idx = 0;
  const size_t first_child = static_cast<size_t>(metrics.first_child);
  const size_t child_count = static_cast<size_t>(metrics.child_count);

  for (dom::element elem : arr) {
    const size_t child_node = (child_idx < child_count) ? (first_child + child_idx) : fractured_no_node;
    const element_metrics& child_metrics = analyzer_.node_at(child_node);
    bool is_last = (child_idx + 1 == child_count);

    if (!first) {
      format_.comma();
      format_.track_line_length(1);

      // Check if we should break to new line. Staying on this line also
      // takes the padding space before the item and the comma after it.
      size_t upcoming_length = child_metrics.estimated_inline_len +
                               (options_.comma_padding ? 1 : 0) +
                               (is_last ? 0 : 1);
      if (prev_item_was_expanded ||
          format_.should_break_line(upcoming_length)) {
        format_.print_newline();
        format_.print_indents(depth + 1);
      } else if (options_.comma_padding) {
        format_.print_space();
      }
    }
    first = false;

    layout_mode item_layout = analyzer_.decide_layout(child_metrics, depth + 1, options_, !is_last);
    bool item_fits = item_layout == layout_mode::single_line;
    if (item_fits) {
      {
        scoped_single_line_mode single_line(format_);
        format_element(elem, child_metrics, depth + 1, !is_last);
      }
      format_.track_line_length(child_metrics.estimated_inline_len);
    } else {
      format_element(elem, child_metrics, depth + 1, !is_last);
    }
    prev_item_was_expanded = !item_fits;

    child_idx++;
  }

  format_.print_newline();
  format_.print_indents(depth);
  format_.end_array();
}

inline void fractured_string_builder::format_array_compact_multiline_aligned(
    const dom::array& arr, const element_metrics& metrics, size_t depth) {
  const table_metrics* tm = analyzer_.table_for(metrics);
  const size_t full_row_width = analyzer_.table_row_width_full_of(metrics);

  format_.start_array();
  format_.print_newline();
  format_.print_indents(depth + 1);

  size_t indent_width = (depth + 1) * options_.indent_spaces;
  size_t available_line_space = (indent_width >= options_.max_total_line_length)
      ? 0 : options_.max_total_line_length - indent_width;
  size_t comma_width = options_.comma_padding ? 2 : 1;
  size_t remaining_line_space = available_line_space;

  bool first = true;
  size_t child_idx = 0;
  const size_t first_child = static_cast<size_t>(metrics.first_child);
  const size_t child_count = static_cast<size_t>(metrics.child_count);

  for (dom::element elem : arr) {
    bool needs_comma = (child_idx + 1 < child_count);
    size_t space_needed = full_row_width + (needs_comma ? comma_width : 0);

    if (!first) {
      if (remaining_line_space < space_needed) {
        format_.print_newline();
        format_.print_indents(depth + 1);
        remaining_line_space = available_line_space;
      } else if (options_.comma_padding) {
        format_.print_space();
      }
    }
    first = false;

    const size_t row_node = (child_idx < child_count) ? (first_child + child_idx) : fractured_no_node;
    const element_metrics& row_metrics = analyzer_.node_at(row_node);
    if (!tm || tm->columns.empty()) {
      format_table_scalar_row(elem, row_metrics, full_row_width,
                              metrics.scalar_column_type);
    } else {
      format_table_row(elem, row_metrics, *tm, depth + 1);
    }
    if (needs_comma) {
      format_.comma();
    }
    remaining_line_space -= (std::min)(remaining_line_space, space_needed);
    child_idx++;
  }

  format_.print_newline();
  format_.print_indents(depth);
  format_.end_array();
}

inline void fractured_string_builder::format_table_row_columns(
    const std::vector<table_column>& columns,
    size_t base,
    size_t depth) {
  const size_t num_columns = columns.size();
  size_t last_present_idx = num_columns;
  for (size_t i = num_columns; i > 0; i--) {
    if (scratch_found_[base + i - 1]) {
      last_present_idx = i - 1;
      break;
    }
  }

  const size_t comma_width = options_.comma_padding ? 2 : 1;

  for (size_t col_idx = 0; col_idx < num_columns; col_idx++) {
    const table_column& column = columns[col_idx];
    const bool is_last_col = (col_idx == num_columns - 1);

    if (scratch_found_[base + col_idx]) {
      if (column.has_key) {
        format_.chars(column.formatted_key.data(),
                      column.formatted_key.data() + column.formatted_key.size());
      }

      const bool needs_comma = !is_last_col && (col_idx < last_present_idx);
      const dom::element val = scratch_values_[base + col_idx];
      const size_t val_node = scratch_metrics_[base + col_idx];

      if (!column.children.empty()) {
        // Recurses into this cell's own columns instead of a plain value;
        // every row aligns those the same way (blank-padding missing
        // ones), so the result is always exactly column.width wide
        // no padding needed afterward, unlike the leaf case below.
        if (column.type == table_column_type::object) {
          dom::object sub_obj;
          if (val.get_object().get(sub_obj) == SUCCESS) {
            format_table_object_row(sub_obj, analyzer_.node_at(val_node), column.children,
                                    column.child_key_index, column.children_nested, depth);
          }
        } else {
          dom::array sub_arr;
          if (val.get_array().get(sub_arr) == SUCCESS) {
            format_table_array_row(sub_arr, analyzer_.node_at(val_node), column.children,
                                   column.children_nested, depth);
          }
        }
        // value is already padded
        if (needs_comma) {
          format_.comma();
          if (options_.comma_padding) {
            format_.print_space();
          }
        }
      } else {
        format_table_leaf_value(val, analyzer_.node_at(val_node), column.width, column.type,
                                needs_comma, /*add_comma_space=*/true);
      }

      if (!is_last_col && !needs_comma) {
        // Found, but no more real values follow: blank space where a comma would go.
        format_.spaces(comma_width);
      }
    } else {
      size_t slot_width = column.width;
      if (column.has_key) {
        slot_width += column.formatted_key.size();
      }
      if (!is_last_col) {
        slot_width += comma_width;
      }
      format_.spaces(slot_width);
    }
  }
}

inline void fractured_string_builder::format_table_object_row(
    const dom::object& obj, const element_metrics& row_metrics,
    const std::vector<table_column>& columns,
    const table_column_map& key_index,
    bool nested, size_t depth) {
  const size_t num_columns = columns.size();
  const bool pad = nested ? options_.nested_bracket_padding : options_.simple_bracket_padding;

  format_.start_object();
  if (pad) {
    format_.print_space();
  }

  // Check key order before writing anything so out-of-order rows never format
  // nested cells twice (which would be exponential in nesting depth).
  size_t prefix_match = 0;
  const bool full_row = (row_metrics.child_count == num_columns);
  if (full_row) {
    for (dom::key_value_pair field : obj) {
      if (simdjson_unlikely(prefix_match >= num_columns || field.key != columns[prefix_match].key)) {
        break;
      }
      prefix_match++;
    }
  }

  if (full_row && prefix_match == num_columns) {
    const size_t first_child = static_cast<size_t>(row_metrics.first_child);
    size_t col_idx = 0;
    for (dom::key_value_pair field : obj) {
      const table_column& column = columns[col_idx];
      format_.chars(column.formatted_key.data(),
                    column.formatted_key.data() + column.formatted_key.size());
      const bool needs_comma = (col_idx + 1 < num_columns);
      const element_metrics& vm = analyzer_.node_at(first_child + col_idx);
      if (!column.children.empty()) {
        if (column.type == table_column_type::object) {
          dom::object sub_obj;
          if (field.value.get_object().get(sub_obj) == SUCCESS) {
            format_table_object_row(sub_obj, vm, column.children,
                                    column.child_key_index, column.children_nested, depth);
          }
        } else {
          dom::array sub_arr;
          if (field.value.get_array().get(sub_arr) == SUCCESS) {
            format_table_array_row(sub_arr, vm, column.children,
                                   column.children_nested, depth);
          }
        }
        if (needs_comma) {
          format_.comma();
          if (options_.comma_padding) {
            format_.print_space();
          }
        }
      } else {
        format_table_leaf_value(field.value, vm, column.width, column.type,
                                needs_comma, /*add_comma_space=*/true);
      }
      col_idx++;
    }
    if (pad) {
      format_.print_space();
    }
    format_.end_object();
    return;
  }

  // General path for sparse or out-of-order rows: single O(C) pass reusing the
  // already-verified prefix and flat hash lookup.
  const size_t base = scratch_found_.size();
  scratch_found_.resize(base + num_columns, 0);
  scratch_values_.resize(base + num_columns);
  scratch_metrics_.resize(base + num_columns, fractured_no_node);

  const size_t first_child = static_cast<size_t>(row_metrics.first_child);
  const size_t child_count = static_cast<size_t>(row_metrics.child_count);
  size_t field_idx = 0;
  for (dom::key_value_pair field : obj) {
    size_t col_idx;
    if (field_idx < prefix_match) {
      col_idx = field_idx;
    } else if (full_row && field_idx == prefix_match) {
      col_idx = key_index.find(field.key, columns);
    } else if (field_idx < num_columns && columns[field_idx].key == field.key) {
      col_idx = field_idx;
    } else {
      col_idx = key_index.find(field.key, columns);
    }
    if (col_idx < num_columns && !scratch_found_[base + col_idx]) {
      scratch_found_[base + col_idx] = 1;
      scratch_values_[base + col_idx] = field.value;
      scratch_metrics_[base + col_idx] = (field_idx < child_count)
          ? (first_child + field_idx) : fractured_no_node;
    }
    field_idx++;
  }

  format_table_row_columns(columns, base, depth);
  if (pad) {
    format_.print_space();
  }
  format_.end_object();

  scratch_found_.resize(base);
  scratch_values_.resize(base);
  scratch_metrics_.resize(base);
}

inline void fractured_string_builder::format_table_array_row(
    const dom::array& arr, const element_metrics& row_metrics,
    const std::vector<table_column>& columns,
    bool nested, size_t depth) {
  // Array rows are always positional (column i corresponds to element i), so
  // stream them directly without scratch buffers.
  const size_t num_columns = columns.size();
  const size_t first_child = static_cast<size_t>(row_metrics.first_child);
  const size_t child_count = static_cast<size_t>(row_metrics.child_count);
  const size_t present_count = (std::min)(child_count, num_columns);
  const size_t comma_width = options_.comma_padding ? 2 : 1;
  const bool pad = nested ? options_.nested_bracket_padding : options_.simple_bracket_padding;

  format_.start_array();
  if (pad) {
    format_.print_space();
  }

  size_t col_idx = 0;
  for (dom::element item : arr) {
    if (col_idx >= num_columns) {
      break;
    }
    const table_column& column = columns[col_idx];
    const bool is_last_col = (col_idx == num_columns - 1);
    const bool needs_comma = !is_last_col && (col_idx + 1 < present_count);
    const size_t item_node = (col_idx < child_count) ? (first_child + col_idx) : fractured_no_node;
    const element_metrics& vm = analyzer_.node_at(item_node);

    if (!column.children.empty()) {
      if (column.type == table_column_type::object) {
        dom::object sub_obj;
        if (item.get_object().get(sub_obj) == SUCCESS) {
          format_table_object_row(sub_obj, vm, column.children,
                                  column.child_key_index, column.children_nested, depth);
        }
      } else {
        dom::array sub_arr;
        if (item.get_array().get(sub_arr) == SUCCESS) {
          format_table_array_row(sub_arr, vm, column.children,
                                 column.children_nested, depth);
        }
      }
      if (needs_comma) {
        format_.comma();
        if (options_.comma_padding) {
          format_.print_space();
        }
      }
    } else {
      format_table_leaf_value(item, vm, column.width, column.type,
                              needs_comma, /*add_comma_space=*/true);
    }

    if (!is_last_col && !needs_comma) {
      format_.spaces(comma_width);
    }
    col_idx++;
  }

  // Blank-pad any trailing missing columns in shorter array rows.
  for (; col_idx < num_columns; col_idx++) {
    const bool is_last_col = (col_idx == num_columns - 1);
    size_t slot_width = columns[col_idx].width;
    if (!is_last_col) {
      slot_width += comma_width;
    }
    format_.spaces(slot_width);
  }

  if (pad) {
    format_.print_space();
  }
  format_.end_array();
}

inline void fractured_string_builder::format_table_row(
    const dom::element& elem, const element_metrics& row_metrics,
    const table_metrics& tm, size_t depth) {
  if (elem.type() == dom::element_type::ARRAY) {
    dom::array arr;
    if (elem.get_array().get(arr) == SUCCESS) {
      format_table_array_row(arr, row_metrics, tm.columns, tm.is_nested, depth);
    }
  } else {
    dom::object obj;
    if (elem.get_object().get(obj) == SUCCESS) {
      format_table_object_row(obj, row_metrics, tm.columns, tm.key_index, tm.is_nested, depth);
    }
  }
}

inline bool fractured_string_builder::comma_goes_before_padding(table_column_type column_type) const {
  switch (options_.comma_placement) {
    case table_comma_placement::before_padding: return true;
    case table_comma_placement::after_padding: return false;
    case table_comma_placement::before_padding_except_numbers:
    default:
      return column_type != table_column_type::number;
  }
}

inline void fractured_string_builder::format_table_leaf_value(
    const dom::element& elem, const element_metrics& vm, size_t width,
    table_column_type column_type, bool needs_comma, bool add_comma_space) {
  bool comma_before_pad = needs_comma && comma_goes_before_padding(column_type);
  bool comma_after_pad = needs_comma && !comma_before_pad;

  bool right_align = column_type == table_column_type::number &&
      options_.number_alignment == number_list_alignment::right;

  size_t value_len = vm.estimated_inline_len;
  size_t left_pad = 0;
  size_t right_pad = 0;
  if (right_align) {
    left_pad = (width > value_len) ? width - value_len : 0;
    comma_before_pad = needs_comma;
    comma_after_pad = false;
  } else {
    right_pad = (width > value_len) ? width - value_len : 0;
  }

  format_.spaces(left_pad);

  // The cell shares its line with the rest of the row.
  if (column_type == table_column_type::number || column_type == table_column_type::simple) {
    format_scalar(elem, vm);
  } else {
    format_element_inline(elem, vm);
  }

  if (comma_before_pad) {
    format_.comma();
  }
  format_.spaces(right_pad);
  if (comma_after_pad) {
    format_.comma();
  }
  if (needs_comma && add_comma_space && options_.comma_padding) {
    format_.print_space();
  }
}

inline void fractured_string_builder::format_table_scalar_row(
    const dom::element& elem, const element_metrics& row_metrics, size_t width,
    table_column_type column_type) {
  format_table_leaf_value(elem, row_metrics, width, column_type,
                          /*needs_comma=*/false, /*add_comma_space=*/false);
}

inline void fractured_string_builder::format_array_as_table(const dom::array& arr,
                                                             const element_metrics& metrics,
                                                             size_t depth) {
  if (!metrics.is_uniform_array()) {
    format_array_expanded(arr, metrics, depth);
    return;
  }
  const table_metrics* tm = analyzer_.table_for(metrics);
  const size_t row_width = analyzer_.table_row_width_of(metrics);

  format_.start_array();
  format_.print_newline();

  bool first_row = true;
  size_t child_idx = 0;
  const size_t first_child = static_cast<size_t>(metrics.first_child);
  const size_t child_count = static_cast<size_t>(metrics.child_count);
  for (dom::element elem : arr) {
    if (!first_row) {
      format_.comma();
      format_.print_newline();
    }
    first_row = false;

    format_.print_indents(depth + 1);

    const size_t row_node = (child_idx < child_count) ? (first_child + child_idx) : fractured_no_node;
    const element_metrics& row_metrics = analyzer_.node_at(row_node);
    if (!tm || tm->columns.empty()) {
      format_table_scalar_row(elem, row_metrics, row_width,
                              metrics.scalar_column_type);
    } else {
      format_table_row(elem, row_metrics, *tm, depth + 1);
    }
    child_idx++;
  }

  format_.print_newline();
  format_.print_indents(depth);
  format_.end_array();
}

inline void fractured_string_builder::format_array_expanded(const dom::array& arr,
                                                              const element_metrics& metrics,
                                                              size_t depth) {
  format_.start_array();

  bool empty = true;
  bool first = true;
  size_t child_idx = 0;
  const size_t first_child = static_cast<size_t>(metrics.first_child);
  const size_t child_count = static_cast<size_t>(metrics.child_count);

  for (dom::element elem : arr) {
    empty = false;
    if (!first) {
      format_.comma();
    }
    first = false;

    format_.print_newline();
    format_.print_indents(depth + 1);
    const size_t child_node = (child_idx < child_count) ? (first_child + child_idx) : fractured_no_node;
    const element_metrics& child_metrics = analyzer_.node_at(child_node);
    bool is_last = (child_idx + 1 == child_count);
    format_element(elem, child_metrics, depth + 1, !is_last);
    child_idx++;
  }

  if (!empty) {
    format_.print_newline();
    format_.print_indents(depth);
  }
  format_.end_array();
}

inline void fractured_string_builder::format_object(const dom::object& obj,
                                                     const element_metrics& metrics,
                                                     size_t depth,
                                                     bool has_trailing_comma,
                                                     size_t key_width) {
  layout_mode layout = analyzer_.decide_layout(metrics, depth, options_,
                                               has_trailing_comma, key_width);
  if (layout == layout_mode::single_line) {
    format_object_inline(obj, metrics);
  } else {
    format_object_expanded(obj, metrics, depth);
  }
}

inline void fractured_string_builder::format_object_inline(const dom::object& obj,
                                                             const element_metrics& metrics) {
  scoped_single_line_mode single_line(format_);

  format_.start_object();

  bool empty = true;
  bool first = true;
  size_t child_idx = 0;
  const bool pad_brackets = bracket_padding_for(metrics);
  const size_t first_child = static_cast<size_t>(metrics.first_child);
  const size_t child_count = static_cast<size_t>(metrics.child_count);

  for (dom::key_value_pair field : obj) {
    empty = false;
    if (!first) {
      format_.comma();
      if (options_.comma_padding) {
        format_.print_space();
      }
    } else if (pad_brackets) {
      format_.print_space();
    }
    first = false;

    format_.key(field.key);
    if (options_.colon_padding) {
      format_.print_space();
    }
    const size_t child_node = (child_idx < child_count) ? (first_child + child_idx) : fractured_no_node;
    format_element_inline(field.value, analyzer_.node_at(child_node));
    child_idx++;
  }

  if (pad_brackets && !empty) {
    format_.print_space();
  }
  format_.end_object();
}

inline void fractured_string_builder::format_object_expanded(const dom::object& obj,
                                                               const element_metrics& metrics,
                                                               size_t depth) {
  format_.start_object();

  bool empty = true;
  bool first = true;
  size_t child_idx = 0;
  const size_t first_child = static_cast<size_t>(metrics.first_child);
  const size_t child_count = static_cast<size_t>(metrics.child_count);

  for (dom::key_value_pair field : obj) {
    empty = false;
    if (!first) {
      format_.comma();
    }
    first = false;

    format_.print_newline();
    format_.print_indents(depth + 1);
    const size_t before_key = format_.size();
    format_.key(field.key);
    if (options_.colon_padding) {
      format_.print_space();
    }
    // An inline value shares its line with the key, the colon and its padding.
    const size_t key_width = format_.size() - before_key;
    const size_t child_node = (child_idx < child_count) ? (first_child + child_idx) : fractured_no_node;
    const element_metrics& child_metrics = analyzer_.node_at(child_node);
    bool is_last = (child_idx + 1 == child_count);
    format_element(field.value, child_metrics, depth + 1, !is_last, key_width);
    child_idx++;
  }

  if (!empty) {
    format_.print_newline();
    format_.print_indents(depth);
  }
  format_.end_object();
}

inline void fractured_string_builder::format_scalar(const dom::element& elem,
                                                     const element_metrics& metrics) {
  switch (elem.type()) {
    case dom::element_type::STRING: {
      std::string_view str;
      if (elem.get_string().get(str) == SUCCESS) {
        format_.string(str);
      }
      break;
    }
    case dom::element_type::INT64: {
      int64_t val;
      if (elem.get_int64().get(val) == SUCCESS) {
        format_.number(val);
      }
      break;
    }
    case dom::element_type::UINT64: {
      uint64_t val;
      if (elem.get_uint64().get(val) == SUCCESS) {
        format_.number(val);
      }
      break;
    }
    case dom::element_type::DOUBLE: {
      std::string_view cached = analyzer_.cached_double(metrics);
      if (!cached.empty()) {
        format_.chars(cached.data(), cached.data() + cached.size());
      } else {
        double val;
        if (elem.get_double().get(val) == SUCCESS) {
          format_.number(val);
        }
      }
      break;
    }
    case dom::element_type::BIGINT: {
      // Big integer stored as string: output the raw digits (no quotes)
      std::string_view digits;
      if (elem.get_bigint().get(digits) == SUCCESS) {
        format_.chars(digits.data(), digits.data() + digits.size());
      }
      break;
    }
    case dom::element_type::BOOL: {
      bool val;
      if (elem.get_bool().get(val) == SUCCESS) {
        val ? format_.true_atom() : format_.false_atom();
      }
      break;
    }
    case dom::element_type::NULL_VALUE:
      format_.null_atom();
      break;
    default:
      break;
  }
}

inline bool fractured_string_builder::bracket_padding_for(const element_metrics& metrics) const {
  return metrics.complexity >= 2 ? options_.nested_bracket_padding : options_.simple_bracket_padding;
}

} // namespace internal

//
// Public API Implementation
//

template <class T>
std::string fractured_json(T x) {
  return fractured_json(x, fractured_json_options{});
}

template <class T>
std::string fractured_json(T x, const fractured_json_options& options) {
  internal::fractured_string_builder sb(options);
  sb.append(x);
  std::string_view result = sb.str();
  return std::string(result.data(), result.size());
}

#if SIMDJSON_EXCEPTIONS
template <class T>
std::string fractured_json(simdjson_result<T> x) {
  if (x.error()) {
    throw simdjson_error(x.error());
  }
  return fractured_json(x.value());
}

template <class T>
std::string fractured_json(simdjson_result<T> x, const fractured_json_options& options) {
  if (x.error()) {
    throw simdjson_error(x.error());
  }
  return fractured_json(x.value(), options);
}
#endif

//
// String-based API for formatting any JSON string
//

inline std::string fractured_json_string(std::string_view json_str) {
  return fractured_json_string(json_str, fractured_json_options{});
}

inline std::string fractured_json_string(std::string_view json_str,
                                          const fractured_json_options& options) {
  // Parse the JSON string
  dom::parser parser;
  dom::element doc;
  // Need to pad the string for simdjson
  auto padded = padded_string(json_str);
  auto error = parser.parse(padded).get(doc);
  if (error) {
    // If parsing fails, return the original string
    return std::string(json_str);
  }
  return fractured_json(doc, options);
}

} // namespace simdjson

#endif // SIMDJSON_DOM_FRACTURED_JSON_INL_H
