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
 * @see https://www.rfc-editor.org/rfc/rfc4180
 *   RFC 4180, Common Format and MIME Type for Comma-Separated Values (CSV) Files
 *   (2005), section 2. README.md lists where the library differs from its seven rules.
 */

#ifndef CSV_H
#define CSV_H

#include <stddef.h>
#include <stdio.h>

/**
 * The room for a reason, with its closing zero byte.
 *
 * A refusal is the answer that something can't be taken: an argument, a text, a file or a
 * row. Its reason is the sentence that says why. A function writes it into a room of this
 * size, and a reader keeps the one of its own refusal for csv_reader_error().
 *
 * The longest reason of the library, about a name in a header, takes 249 bytes. One of a
 * program's own csv_visit_row_function can be longer, and is cut.
 */
#define CSV_REASON_SIZE 256

/**
 * The two characters that give a CSV text its shape. RFC 4180, section 2, has the
 * comma (rule 4) and the double quote (rule 5) only.
 *
 * They must differ, and neither may be a CR, an LF, a zero byte or a byte
 * above 127. Every function that takes a format takes NULL too: a comma and a double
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
 * One record: the fields of one row.
 *
 * An empty line is a record with no fields; its fields, lengths and text may be NULL. For
 * the grammar in RFC 4180, section 2, it would be one empty field.
 *
 * The three pointers are the library's: a program reads what they point to, and neither
 * moves nor frees them, because csv_record_destroy() frees each block where it begins.
 */
struct csv_record {

  /**
   * The fields, field_count of them. Each one ends in a zero byte, and holds
   * none inside.
   *
   * @var const char **fields.
   */
  const char **fields;

  /**
   * The length of each field, its zero byte not counted.
   *
   * @var size_t *lengths.
   */
  size_t *lengths;

  /**
   * The number of fields.
   *
   * @var size_t field_count.
   */
  size_t field_count;

  /**
   * The line that the record starts on, from 1. Lines are counted by their LF, also by
   * one inside a quoted field. A CR alone in a quoted field is no line.
   *
   * @var size_t line_number.
   */
  size_t line_number;

  /**
   * The block that holds the text of every field; fields points into it.
   *
   * @var char *text.
   */
  char *text;
};

/**
 * What csv_read_record() found.
 */
enum csv_status {

  /**
   * A record.
   */
  CSV_RECORD,

  /**
   * The end of the file: every record was read.
   */
  CSV_END,

  /**
   * A refusal; csv_reader_error() gives its reason.
   */
  CSV_FAILURE,
};

/**
 * Reads the records of one open file, one after another.
 */
struct csv_reader;

/**
 * Write one record, and end its line with an LF.
 *
 * A field is quoted only when it holds the delimiter, a quote, a CR or an LF, or
 * starts with the UTF-8 byte-order mark; a quote inside it is doubled. One
 * empty field alone is written as two quotes, and no fields as an empty line.
 *
 * It follows rules 4 to 7 of RFC 4180, section 2. Rule 1 would end the line with a
 * CRLF.
 *
 * After a write that failed, the file may end with a part of a record. So the stream
 * takes no other one: every later call is refused, or the next record would stand right
 * behind that part. clearerr() is the program's word that the end is repaired.
 *
 * @param FILE *stream
 *   Where the record goes. The caller opens and closes it. It has to be a stream of bytes, as
 *   fopen() gives it. One that was set to wide characters takes nothing: the call returns 1,
 *   and ferror() gives 0, as for a wrong argument.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 * @param const char *const *fields
 *   The fields, field_count of them.
 * @param size_t field_count
 *   The number of fields.
 *
 * @return int
 *   0 when the stream has taken the record. Whether it is on the disk, only fflush()
 *   or fclose() can tell. 1 when a write fails; also 1, with nothing written, when an
 *   argument or a field is NULL, the format is refused, or the stream has an error.
 *   ferror() tells them apart: it gives 0 when an argument, a field or the format is wrong.
 */
int csv_write_record(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count);

/**
 * Create a reader over an open file. It begins where the stream stands at the first
 * csv_read_record(), and drops a UTF-8 byte-order mark there.
 *
 * One reader reads the whole file. It reads in blocks, so the stream is ahead of the
 * records that it gave. A second reader on the same stream begins behind the last
 * block, or finds the end at once: the records between are lost, and nothing says so.
 * From a pipe that stays open, a record comes only when a whole block is there.
 *
 * @param FILE *stream
 *   The file. With an error from before, the reader refuses it, and gives no record;
 *   clearerr() is the program's word that the file can be read. The caller opens and
 *   closes it, and doesn't read from it while the reader is in use. It has to be a stream of
 *   bytes, as fopen() gives it. One that was set to wide characters gives no byte, so it reads
 *   like an empty file, and nothing says so.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 * @param size_t max_record_size
 *   The most bytes a record may take in the file, its quotes and delimiters
 *   included and the line break after it not. In memory, it can take much more: each
 *   field has a pointer and a length of its own, so a record of delimiters alone takes 17
 *   times its size or more where these have 8 bytes. 0 is no limit. Then one quote that
 *   is missing makes the rest of the file one field in memory.
 *
 * @return struct csv_reader*
 *   The reader, which csv_reader_destroy() frees; NULL when an argument is
 *   refused or there is no memory left.
 */
struct csv_reader* csv_reader_create(FILE *stream, const struct csv_format *format, size_t max_record_size);

/**
 * Read the next record.
 *
 * It follows rules 1, 2 and 4 to 7 of RFC 4180, section 2, and accepts more: a line
 * that ends with an LF alone, records of different lengths, and a quote inside a
 * field without quotes, which is text.
 *
 * The last record needs no line break (rule 2). csv_reader_has_open_line() tells whether it
 * is missing.
 *
 * After CSV_END or CSV_FAILURE, every later call gives the same answer. A NULL
 * record_out is a failure like any other.
 *
 * @param struct csv_reader *reader
 *   The reader.
 * @param const struct csv_record **record_out
 *   Receives the record, or NULL when there is none. The reader owns it, and it
 *   is valid until the next call.
 *
 * @return enum csv_status
 *   CSV_RECORD, CSV_END or CSV_FAILURE.
 */
enum csv_status csv_read_record(struct csv_reader *reader, const struct csv_record **record_out);

/**
 * Tell whether the line of the last record ends with the file, and not with a line break.
 *
 * Such a file can be complete, or its writer has stopped in the middle: then 12.5 can be
 * the beginning of 12.57. The reader can't know which of the two it is. csv_write_record()
 * ends each record with an LF, so in a file that it wrote, the last line was cut off. Before
 * more records are added, that line has to end: file_extend() of libfile does it.
 *
 * @param const struct csv_reader *reader
 *   The reader.
 *
 * @return int
 *   1 as soon as the reader has given that record, and also after CSV_END. A CR alone
 *   behind it is no line break. 0 before that, for any other file, and for NULL.
 */
int csv_reader_has_open_line(const struct csv_reader *reader);

/**
 * Give the reason why the reader refused the file.
 *
 * @param const struct csv_reader *reader
 *   The reader.
 *
 * @return const char*
 *   The reason with its line, such as "line 3: it holds a zero byte", for the
 *   caller to put into a message of its own; an empty text when nothing was
 *   refused. Two reasons are about the call, and have no line: that there was no
 *   record_out, and "there is no reader" for NULL. The reader owns the text.
 */
const char* csv_reader_error(const struct csv_reader *reader);

/**
 * Free a reader and the record it holds. The file stays open.
 *
 * @param struct csv_reader *reader
 *   The reader; NULL does nothing.
 */
void csv_reader_destroy(struct csv_reader *reader);

/**
 * Read one record from a text.
 *
 * The rules are those of csv_read_record(), and a byte-order mark at the start is
 * dropped too. The text holds one record: any text after it is refused. An empty text
 * is an empty line.
 *
 * @param const char *text
 *   The text. It needs no zero byte at its end.
 * @param size_t length
 *   The length of the text.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives the reason of a refusal, in the words of csv_reader_error(); the empty
 *   text on success. A wrong argument has no line, and missing memory can come without
 *   one.
 *
 * @return struct csv_record*
 *   The record, which csv_record_destroy() frees; NULL when an argument or the
 *   text is refused, or there is no memory left. A reason of NULL is refused too.
 */
struct csv_record* csv_parse_record(const char *text, size_t length, const struct csv_format *format, char reason[CSV_REASON_SIZE]);

/**
 * Free a record that csv_parse_record() gave.
 *
 * @param struct csv_record *record
 *   The record; NULL does nothing. A record from csv_read_record() is the
 *   reader's, and isn't freed here.
 */
void csv_record_destroy(struct csv_record *record);

/**
 * Handle one row of a table whose header is known.
 *
 * The row has exactly as many fields as the header, so the function can use them without
 * a check. The row is valid only while the function runs: the reader uses its memory
 * again for the next row, so copy what is to be kept.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param void *context
 *   The context of the table, unchanged; it may be NULL.
 * @param char reason[CSV_REASON_SIZE]
 *   Room for the reason, when the row is refused. It is empty before each row.
 *   csv_read_table() writes the line in front of it, such as "line 2: ", so the function
 *   leaves the line out.
 *
 * @return int
 *   0 to accept the row; every other number refuses it. Then csv_read_table() gives what
 *   was written into the reason, or its own when nothing was.
 */
typedef int (*csv_visit_row_function)(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]);

/**
 * A table whose header is known, and what happens with its rows. A member that is left
 * out is NULL or 0.
 */
struct csv_table {

  /**
   * The names of the header in their order, column_count of them. NULL is refused, for
   * the list and for a name.
   *
   * @var const char *const *columns.
   */
  const char *const *columns;

  /**
   * The number of names, and of fields in each row. 0 is refused.
   *
   * @var size_t column_count.
   */
  size_t column_count;

  /**
   * Handles each row after the header. NULL is refused.
   *
   * @var csv_visit_row_function visit_row.
   */
  csv_visit_row_function visit_row;

  /**
   * Handed to visit_row as it is. It may be left out.
   *
   * @var void *context.
   */
  void *context;

  /**
   * The delimiter and the quote. It may be left out: a comma and a double quote.
   *
   * @var const struct csv_format *format.
   */
  const struct csv_format *format;

  /**
   * The most bytes a record may take, as for csv_reader_create(). It may be left out: 0
   * is no limit.
   *
   * @var size_t max_record_size.
   */
  size_t max_record_size;

  /**
   * 1 when the last line needs a line break too: a file without it is refused, and
   * visit_row doesn't get that line. It is for a file whose writer ends each line, as
   * csv_write_record() does: without the last line break, it was cut off. It may be left
   * out: 0 takes such a file, as RFC 4180 does.
   *
   * @var int needs_last_line_break.
   */
  int needs_last_line_break;
};

/**
 * Read a table whose first record is a header with known names, and give each row to
 * the table's visit_row.
 *
 * The header must hold the names of the table in their order, and nothing else. Each
 * row must have exactly column_count fields, so an empty line is refused. Reading stops
 * at the first refusal, and nothing is printed.
 *
 * The last line needs no line break, unless the table asks for it, and visit_row isn't told
 * that it is missing. Its last field can be complete or only a beginning, as
 * csv_reader_has_open_line() says.
 *
 * @param FILE *stream
 *   The file, as for csv_reader_create(). The caller opens and closes it, and doesn't
 *   read from it while the table is being read.
 * @param const struct csv_table *table
 *   The table.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives the reason of a refusal: the reader's own, a header or a row that is wrong,
 *   or what visit_row wrote. Each one about a record begins with its line. One that is too
 *   long for the room is cut, and ends with a whole character of UTF-8. A wrong name in the
 *   header stands there beside the expected one: up to 79 bytes of each, with a space for
 *   each control character. It holds the empty text on success.
 *
 * @return int
 *   0 on success, including a header with no rows. 1 when an argument is refused, the
 *   header or a row is wrong, or the reader or visit_row refuses. A reason of NULL is
 *   refused too.
 */
int csv_read_table(FILE *stream, const struct csv_table *table, char reason[CSV_REASON_SIZE]);

#endif // CSV_H
