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
 * @file status_codes.c
 * @brief The sentence of each status.
 */

#include "../include/csv_status_codes.h"

/** {@inheritdoc} */
const char* csv_status_text(enum csv_status status) {
  switch (status) {
    case CSV_OK:
      return "It worked.";
    case CSV_BAD_ARGUMENT:
      return "The call is wrong: something that it needs is missing or makes no sense.";
    case CSV_NO_MEMORY:
      return "There is not enough memory.";
    case CSV_TOO_LARGE:
      return "A record is above the limit.";
    case CSV_WRONG_FORM:
      return "The text breaks a rule of the format, or a row doesn't fit its table.";
    case CSV_READ_FAILED:
      return "The system could not read the file.";
    case CSV_WRITE_FAILED:
      return "The system could not write the file.";
    case CSV_CALLBACK_FAILED:
      return "The function of the caller refused a row.";
    case CSV_OPEN_LINE:
      return "The last line has no line break, so it may have been cut off.";
    case CSV_WRONG_HEADER:
      return "The header isn't the one of this table.";
    default:
      return "This number is no status of libcsv.";
  }
}
