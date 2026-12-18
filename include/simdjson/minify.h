#ifndef SIMDJSON_MINIFY_H
#define SIMDJSON_MINIFY_H

#include "simdjson/base.h"
#include "simdjson/padded_string.h"
#include <string>
#include <ostream>
#include <sstream>

namespace simdjson {

/**
 *
 * Minify the input string assuming that it represents a JSON string, does not parse or validate.
 * This function is much faster than parsing a JSON string and then writing a minified version of it.
 * However, it does not validate the input. It will merely return an error in simple cases (e.g., if
 * there is a string that was never terminated).
 *
 *
 * @param buf the json document to minify.
 * @param len the length of the json document.
 * @param dst the buffer to write the minified document to. *MUST* be allocated up to len bytes.
 * @param dst_len the number of bytes written. Output only.
 * @return the error code, or SUCCESS if there was no error.
 */
simdjson_warn_unused error_code minify(const char *buf, size_t len, char *dst, size_t &dst_len) noexcept;

/**
 * Overwrite the comments and the trailing commas of a JSON text (JSONC) with
 * spaces, in place, so that the text can be parsed as JSON. It does not parse
 * or validate the text.
 *
 * A line comment runs from // to the end of the line, and a block comment
 * from slash-star to star-slash. Comments are not recognized inside strings.
 * A trailing comma is a comma that follows a value and that is followed by
 * ] or }, with only white space and comments in between: in [1,] or
 * {"a":1,}, but not in [,] or [1,,]. The length of the text does not
 * change, and the line feeds and carriage returns are kept, so that offsets
 * and line numbers stay the same.
 *
 * @param buf the JSON text, modified in place.
 * @param len the length of the JSON text in bytes.
 * @return UNCLOSED_COMMENT if the text ends inside a block comment,
 *         UNCLOSED_STRING if it ends inside a string, SUCCESS otherwise.
 *         On error, the comments and commas before the end of the text are
 *         stripped.
 */
simdjson_warn_unused error_code strip_comments(char *buf, size_t len) noexcept;

/**
 * Copy a JSON text (JSONC) to dst, with its comments and trailing commas
 * overwritten with spaces, as strip_comments(char *, size_t) does in place.
 * This saves copying the text before stripping it.
 *
 * @param src the JSON text.
 * @param dst the output, of len bytes: src itself, or a buffer that does not
 *        overlap src. No padding is needed.
 * @param len the length of the JSON text in bytes.
 * @return as strip_comments(char *, size_t).
 */
simdjson_warn_unused error_code strip_comments(const char *src, char *dst, size_t len) noexcept;

} // namespace simdjson

#endif // SIMDJSON_MINIFY_H