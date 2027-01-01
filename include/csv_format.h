/*
  +----------------------------------------------------------------------+
  | Copyright 2026 Adrián Morelos                                        |
  +----------------------------------------------------------------------+
  | This source file is subject to the Apache License 2.0 that is        |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at                                        |
  | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
  |                                                                      |
  | SPDX-License-Identifier: Apache-2.0                                  |
  +----------------------------------------------------------------------+
  | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
  +----------------------------------------------------------------------+
*/

/**
 * @file csv_format.h
 * @brief The two characters that give a CSV text its shape.
 */

#ifndef CSV_FORMAT_H
#define CSV_FORMAT_H

#include "csv_status_codes.h"

/**
 * The two characters that give a CSV text its shape. RFC 4180, section 2, has the comma (rule 4)
 * and the double quote (rule 5) only.
 *
 * They must differ, and neither may be a CR, an LF, a zero byte or a byte above 127. So a format
 * of zeros is refused. Every function that takes a format takes NULL too: a comma and a double
 * quote.
 */
struct csv_format {

  /**
   * What stands between two fields, such as ',', ';' or '\t'.
   *
   * @var char delimiter.
   */
  char delimiter;

  /**
   * What stands around a field that holds a delimiter, a quote or a line break.
   *
   * @var char quote.
   */
  char quote;
};

/**
 * Check a format, as each function does that takes one.
 *
 * csv_reader_create() gives NULL for a format that is refused and for missing memory. A program
 * that takes its format from a user asks here first, and can say which of the two it is.
 *
 * @param const struct csv_format *format
 *   The format, or NULL for a comma and a double quote.
 *
 * @return enum csv_status
 *   CSV_OK when the format can be used, also for NULL. CSV_BAD_ARGUMENT when its two characters
 *   are the same, or one of them is a CR, an LF, a zero byte or a byte above 127.
 */
enum csv_status csv_check_format(const struct csv_format *format);

#endif // CSV_FORMAT_H
