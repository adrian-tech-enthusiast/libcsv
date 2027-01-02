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
 * @brief Write a table with a writer that knows its columns, or one record alone.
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
 * It is for a file whose records have different lengths. A table has a writer below, which knows
 * its columns.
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
 *   list or a field is NULL, there are more fields than an array can have, such as a count that
 *   went below 0, the format is refused, or the stream was set to wide characters.
 */
enum csv_status csv_write_record(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count, int *system_error_out);

/**
 * Writes a table: its header, and then row after row, each one cell after cell.
 * csv_writer_start() makes one, and nothing has to be freed.
 *
 * Only the functions below read or change its fields. A writer of zeros was never started, and a
 * finished one is like it: each call leaves it alone, and csv_writer_finish() gives
 * CSV_BAD_ARGUMENT. One writer writes one table: a copy of it doesn't know what the other one
 * wrote.
 */
struct csv_writer {

  /**
   * Where the table goes.
   *
   * @var FILE *stream.
   */
  FILE *stream;

  /**
   * The delimiter and the quote.
   *
   * @var struct csv_format format.
   */
  struct csv_format format;

  /**
   * The number of columns, and so of cells in each row.
   *
   * @var size_t column_count.
   */
  size_t column_count;

  /**
   * How many cells the row has that csv_writer_end_row() hasn't ended yet. 0 between two rows.
   *
   * @var size_t cell_count.
   */
  size_t cell_count;

  /**
   * The system's number of the write that failed, or 0.
   *
   * @var int system_error.
   */
  int system_error;

  /**
   * CSV_OK, or why the writer has stopped.
   *
   * @var enum csv_status status.
   */
  enum csv_status status;
};

/**
 * Start a table: write its header, and give the writer for its rows.
 *
 * The header and each row are written as csv_write_record() writes a record. Nothing is asked after
 * each call: a writer that was refused, or whose write failed, takes no more cells, and
 * csv_writer_finish() says once how it went. The first refusal is the one that it says. A stream
 * whose error comes from the program's own fflush() between two rows stops the writer too.
 *
 * A row is as many calls for a cell as the table has columns, and then csv_writer_end_row(). A row
 * with a cell too few or too many stops the writer at once, so the cells of a later row never
 * stand under the wrong names. A row whose end was forgotten shows as one that is too long.
 *
 * @param FILE *stream
 *   Where the table goes, as for csv_write_record(). The caller opens and closes it, and doesn't
 *   write to it while the writer is in use.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL. The writer keeps a copy.
 * @param const char *const *columns
 *   The names of the header, column_count of them.
 * @param size_t column_count
 *   The number of names, and of cells in each row. 0 is refused, and so are more than an array can
 *   have.
 *
 * @return struct csv_writer
 *   The writer. When an argument is refused or the header can't be written, it has stopped already,
 *   and csv_writer_finish() gives the status.
 */
struct csv_writer csv_writer_start(FILE *stream, const struct csv_format *format, const char *const *columns, size_t column_count);

/**
 * Add a cell with a text to the row.
 *
 * @param struct csv_writer *writer
 *   The writer. With NULL, nothing happens. A cell more than the table has columns stops the
 *   writer with CSV_BAD_ARGUMENT, here and for the two other kinds of cells.
 * @param const char *text
 *   The text, which is quoted where the format needs it. The empty text is an empty cell. NULL
 *   stops the writer with CSV_BAD_ARGUMENT.
 */
void csv_writer_add_text(struct csv_writer *writer, const char *text);

/**
 * Add a cell with a count to the row, in decimal digits.
 *
 * @param struct csv_writer *writer
 *   The writer. With NULL, nothing happens.
 * @param size_t number
 *   The count.
 */
void csv_writer_add_size(struct csv_writer *writer, size_t number);

/**
 * Add a cell with a number to the row, written so that it reads back with the same bits.
 *
 * The text is that of str_write_double() of libstr: up to 17 digits, such as 0.10000000000000001,
 * with a point in every language, and "nan", "inf" or "-inf" for a number that isn't finite. For
 * the shorter 0.1, csv_writer_add_text() takes the text of str_write_short_double().
 *
 * @param struct csv_writer *writer
 *   The writer. With NULL, nothing happens.
 * @param double value
 *   The number.
 */
void csv_writer_add_double(struct csv_writer *writer, double value);

/**
 * End a row, and its line with an LF.
 *
 * @param struct csv_writer *writer
 *   The writer. With NULL, nothing happens. A row with fewer cells than the table has columns,
 *   also one without a cell, stops the writer with CSV_BAD_ARGUMENT, and its line isn't ended.
 */
void csv_writer_end_row(struct csv_writer *writer);

/**
 * Finish a table, and tell how all of its calls went.
 *
 * It writes nothing and doesn't close the stream. After it, the writer is like one that was never
 * started, so a cell that comes too late isn't written, and a second finish is refused.
 *
 * @param struct csv_writer *writer
 *   The writer.
 * @param int *system_error_out
 *   Receives the system's number for a write that failed, and 0 otherwise. It may be NULL.
 *
 * @return enum csv_status
 *   CSV_OK when the stream has taken the header and every row. Whether they are on the disk, only
 *   fflush() or fclose() can tell. CSV_WRITE_FAILED when a write failed, or the stream has an error
 *   from another call. CSV_BAD_ARGUMENT when csv_writer_start() refused an argument, a text was
 *   NULL, a row had a cell too few or too many, the last row wasn't ended, or the writer is NULL,
 *   was never started or is finished already. The file may end with a part of a row after every
 *   answer but CSV_OK.
 */
enum csv_status csv_writer_finish(struct csv_writer *writer, int *system_error_out);

#endif // CSV_WRITER_H
