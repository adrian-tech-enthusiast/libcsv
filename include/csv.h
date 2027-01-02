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
 * @file csv.h
 * @brief Read and write the records of CSV files.
 *
 * This header includes one for each subject. A program that needs one subject can include that
 * header alone:
 *
 * 1. csv_status_codes.h has all answers, and the error with its line and its reason.
 * 2. csv_format.h has the delimiter and the quote.
 * 3. csv_record.h has one record, and reads one from a text.
 * 4. csv_reader.h reads the records of a file, one after another.
 * 5. csv_table.h reads a table whose header is known.
 * 6. csv_writer.h writes a table, or one record alone.
 *
 * The library keeps nothing between two calls, so several threads can use it at the same time, each
 * with a reader, a record and a stream of its own.
 *
 * @see https://www.rfc-editor.org/rfc/rfc4180
 *   RFC 4180, Common Format and MIME Type for Comma-Separated Values (CSV) Files (2005),
 *   section 2. README.md lists where the library differs from its seven rules.
 */

#ifndef CSV_H
#define CSV_H

#include "csv_format.h"
#include "csv_reader.h"
#include "csv_record.h"
#include "csv_status_codes.h"
#include "csv_table.h"
#include "csv_writer.h"

#endif // CSV_H
