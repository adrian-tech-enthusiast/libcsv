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
 * @file format.h
 * @brief What a CSV text looks like: its two characters.
 */

#ifndef FORMAT_H
#define FORMAT_H

#include "../include/csv.h"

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

#endif // FORMAT_H
