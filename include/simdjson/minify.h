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
 * Overwrite the comments of a JSON text with spaces, in place, so that the
 * text can be parsed as JSON. It does not parse or validate the text.
 *
 * A line comment runs from // to the end of the line, and a block comment
 * from slash-star to star-slash. Comments are not recognized inside strings.
 * The length of the text does not change, and the line feeds and carriage
 * returns are kept, so that offsets and line numbers stay the same.
 *
 * @param buf the JSON text, modified in place.
 * @param len the length of the JSON text in bytes.
 * @return UNCLOSED_COMMENT if the text ends inside a block comment,
 *         UNCLOSED_STRING if it ends inside a string, SUCCESS otherwise.
 *         On error, the comments before the end of the text are stripped.
 */
simdjson_warn_unused error_code strip_comments(char *buf, size_t len) noexcept;

} // namespace simdjson

#endif // SIMDJSON_MINIFY_H