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
 * @file csv_reader.h
 * @brief Read the records of an open file, one after another.
 */

#ifndef CSV_READER_H
#define CSV_READER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include "csv_format.h"
#include "csv_record.h"
#include "csv_status_codes.h"

/**
 * Reads the records of one open file, one after another. Its fields are for the library alone.
 */
struct csv_reader;

/**
 * Create a reader over an open file. It begins where the stream stands at the first
 * csv_read_record(), and drops a UTF-8 byte-order mark there.
 *
 * One reader reads the whole file. It reads in blocks, so the stream is ahead of the records that
 * it gave. A second reader on the same stream begins behind the last block, or finds the end at
 * once: the records between are lost, and nothing says so. From a pipe that stays open, a record
 * comes only when a whole block is there.
 *
 * @param FILE *stream
 *   The file. With an error from before, the reader refuses it, and gives no record: clearerr()
 *   is the program's word that the file can be read. The caller opens and closes it, and doesn't
 *   read from it while the reader is in use. It has to be a stream of bytes, as fopen() gives it.
 *   One that was set to wide characters gives no byte, and the first csv_read_record() refuses it.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 * @param size_t max_record_size
 *   The most bytes a record may take in the file, its quotes and delimiters included and the line
 *   break after it not. CSV_NO_LIMIT takes every record, and 0 is refused. In memory, a record can
 *   take much more: each field has a pointer and a length of its own, so a record of delimiters
 *   alone takes 17 times its size or more where these have 8 bytes.
 * @param struct csv_error *error
 *   Receives why there is no reader: CSV_NO_MEMORY, or CSV_BAD_ARGUMENT for a stream that is NULL,
 *   a limit of 0 and a format that is refused. It may be NULL.
 *
 * @return struct csv_reader*
 *   The reader, which the caller frees with csv_reader_destroy(). NULL when there is none.
 */
struct csv_reader* csv_reader_create(FILE *stream, const struct csv_format *format, size_t max_record_size, struct csv_error *error);

/**
 * Read the next record.
 *
 * It follows rules 1, 2 and 4 to 7 of RFC 4180, section 2, and accepts more: a line that ends
 * with an LF alone, records of different lengths, and a quote inside a field without quotes, which
 * is text.
 *
 * The last record needs no line break (rule 2). csv_reader_has_open_line() tells whether it is
 * missing.
 *
 * After CSV_END, and after a refusal of the file, every later call gives the same answer and the
 * same error. A call that is wrong reads nothing, and the reader can go on after it.
 *
 * @param struct csv_reader *reader
 *   The reader.
 * @param const struct csv_record **record_out
 *   Receives the record, or NULL when there is none. The reader owns it, and it is valid until
 *   the next call.
 * @param struct csv_error *error
 *   Receives the kind, the line and the reason of a refusal. It may be NULL.
 *
 * @return enum csv_record_status
 *   CSV_RECORD or CSV_END. CSV_RECORD_FAILED for a refusal, and the status of the error is then
 *   CSV_WRONG_FORM for a text that breaks a rule, CSV_TOO_LARGE for a record above the limit,
 *   CSV_READ_FAILED when the system refuses, with its number, CSV_NO_MEMORY, or CSV_BAD_ARGUMENT
 *   for a reader or a record_out that is NULL and for a stream that was set to wide characters.
 */
enum csv_record_status csv_read_record(struct csv_reader *reader, const struct csv_record **record_out, struct csv_error *error);

/**
 * Tell whether the line of the last record ends with the file, and not with a line break.
 *
 * Such a file can be complete, or its writer has stopped in the middle: then 12.5 can be the
 * beginning of 12.57. The reader can't know which of the two it is. The writers of this library
 * end each record with an LF, so in a file that they wrote, the last line was cut off. Before
 * more records are added, that line has to end.
 *
 * @param const struct csv_reader *reader
 *   The reader.
 *
 * @return bool
 *   True as soon as the reader has given that record, and also after CSV_END. A CR alone behind it
 *   is no line break. False before that, for any other file, and for NULL.
 */
bool csv_reader_has_open_line(const struct csv_reader *reader);

/**
 * Free a reader and the record it holds, and set the caller's pointer to NULL. The file stays open.
 *
 * @param struct csv_reader **reader
 *   The address of the pointer to the reader. NULL is allowed, and so is a pointer that is NULL:
 *   nothing happens then.
 */
void csv_reader_destroy(struct csv_reader **reader);

#endif // CSV_READER_H
