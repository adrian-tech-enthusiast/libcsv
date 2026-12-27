/**
 * @file format.h
 * @brief What a CSV text looks like: its two characters, and the mark that it
 *   may start with.
 */
#ifndef FORMAT_H
#define FORMAT_H

#include "../include/csv.h"

/**
 * The UTF-8 byte-order mark: the character U+FEFF, which some programs write at
 * the start of a file.
 */
#define CSV_BYTE_ORDER_MARK "\xEF\xBB\xBF"

/**
 * The number of bytes in the mark.
 */
#define CSV_BYTE_ORDER_MARK_LENGTH 3

/**
 * Why a format is refused.
 */
#define CSV_FORMAT_REASON "the format needs a delimiter and a quote: two different ASCII characters, and no line break"

/**
 * Check a format, or take the default one.
 *
 * @param const struct csv_format *format
 *   The format to check, or NULL for a comma and a double quote.
 * @param struct csv_format *checked_format
 *   Receives the format to use. It stays as it is when the format is refused.
 *
 * @return int
 *   0 on success; 1 when the format is refused.
 */
int csv_internal_format_check(const struct csv_format *format, struct csv_format *checked_format);

/**
 * Give the length of the byte-order mark that a text starts with.
 *
 * @param const char *text
 *   The text. It needs no zero byte at its end.
 * @param size_t length
 *   The length of the text.
 *
 * @return size_t
 *   CSV_BYTE_ORDER_MARK_LENGTH, or 0 when the text doesn't start with the mark.
 */
size_t csv_internal_format_mark_length(const char *text, size_t length);

#endif // FORMAT_H
