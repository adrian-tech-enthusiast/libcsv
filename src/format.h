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
int csv_format_check(const struct csv_format *format, struct csv_format *checked_format);

#endif // FORMAT_H
