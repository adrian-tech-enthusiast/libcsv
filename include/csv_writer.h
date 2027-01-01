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
 * @file csv_writer.h
 * @brief Write one record.
 */

#ifndef CSV_WRITER_H
#define CSV_WRITER_H

#include <stddef.h>
#include <stdio.h>
#include "csv_format.h"
#include "csv_status_codes.h"

/**
 * Write one record, and end its line with an LF.
 *
 * A field is quoted only when it holds the delimiter, a quote, a CR or an LF, or starts with the
 * UTF-8 byte-order mark. A quote inside it is doubled. One empty field alone is written as two
 * quotes, and no fields as an empty line.
 *
 * It follows rules 4 to 7 of RFC 4180, section 2. Rule 1 would end the line with a CRLF.
 *
 * After a write that failed, the file may end with a part of a record. So the stream takes no
 * other one: every later call is refused, or the next record would stand right behind that part.
 * clearerr() is the program's word that the end is repaired.
 *
 * @param FILE *stream
 *   Where the record goes. The caller opens and closes it. It has to be a stream of bytes, as
 *   fopen() gives it. One that was set to wide characters takes nothing.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 * @param const char *const *fields
 *   The fields, field_count of them. With 0, it may be NULL.
 * @param size_t field_count
 *   The number of fields.
 * @param int *system_error_out
 *   Receives the system's number for a write that failed, and 0 otherwise. It may be NULL.
 *
 * @return enum csv_status
 *   CSV_OK when the stream has taken the record. Whether it is on the disk, only fflush() or
 *   fclose() can tell. CSV_WRITE_FAILED when a write fails, or the stream had an error from
 *   before: then nothing is written. CSV_BAD_ARGUMENT, with nothing written, when the stream, the
 *   list or a field is NULL, the format is refused, or the stream was set to wide characters.
 */
enum csv_status csv_write_record(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count, int *system_error_out);

#endif // CSV_WRITER_H
