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

#include "../include/csv_format.h"

/**
 * Why a format is refused.
 */
#define CSV_FORMAT_REASON "the format needs a delimiter and a quote: two different ASCII characters, and no line break"

/**
 * Give the format that a call uses: the one of its caller, or a comma and a double quote.
 *
 * @param const struct csv_format *format
 *   The format of the caller, which csv_check_format() accepts, or NULL.
 *
 * @return struct csv_format
 *   The format to use.
 */
struct csv_format csv_internal_choose_format(const struct csv_format *format);

#endif // FORMAT_H
