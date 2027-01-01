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
 * @file write_field.h
 * @brief Write one field of a record, and end its line: for csv_write_record() and for the writer
 *   of a table.
 */

#ifndef WRITE_FIELD_H
#define WRITE_FIELD_H

#include <stddef.h>
#include <stdio.h>
#include "../include/csv_format.h"
#include "../include/csv_status_codes.h"

/**
 * Write one field of a record, with the delimiter in front of it and with quotes where it needs
 * them.
 *
 * @param FILE *stream
 *   Where the field goes.
 * @param const struct csv_format *format
 *   The delimiter and the quote, already checked.
 * @param const char *field
 *   The field, not NULL.
 * @param size_t index
 *   Its place in the record, from 0. The first field has no delimiter in front of it.
 * @param size_t field_count
 *   The number of fields that the record has in the end. An empty field that is the only one is
 *   written as two quotes: without them, the line would be empty, and read back as no fields.
 *
 * @return enum csv_status
 *   CSV_OK or CSV_WRITE_FAILED.
 */
enum csv_status csv_internal_write_field(FILE *stream, const struct csv_format *format, const char *field, size_t index, size_t field_count);

/**
 * End the line of a record with an LF.
 *
 * @param FILE *stream
 *   Where the record went.
 *
 * @return enum csv_status
 *   CSV_OK or CSV_WRITE_FAILED.
 */
enum csv_status csv_internal_end_line(FILE *stream);

#endif // WRITE_FIELD_H
