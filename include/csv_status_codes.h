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
 * @file csv_status_codes.h
 * @brief All answers of libcsv: how a call ended, the error with its line and its reason, and a
 *   sentence for each status.
 */

#ifndef CSV_STATUS_CODES_H
#define CSV_STATUS_CODES_H

#include <stddef.h>

/**
 * The room for a reason, with its closing zero byte.
 *
 * A refusal is the answer that something can't be taken: an argument, a text, a file or a row. Its
 * reason is the sentence that says why, without the line. The longest reason of the library, about
 * a name in a header, takes 222 bytes. One of a program's own csv_visit_row_function can be
 * longer, and is cut.
 */
#define CSV_REASON_SIZE 256

/**
 * The room for the sentence of an error, with its line: what csv_error_text() writes.
 */
#define CSV_ERROR_TEXT_SIZE (CSV_REASON_SIZE + 32)

/**
 * How a call ended.
 */
enum csv_status {

  /**
   * It worked.
   */
  CSV_OK = 0,

  /**
   * The call is wrong: a pointer that it needs is NULL, a format is refused, a table has no
   * columns, a record has more fields than an array can have, a reader has a limit of 0, a stream
   * was set to wide characters, or a row of a csv_writer has a cell too few or too many.
   */
  CSV_BAD_ARGUMENT = 1,

  /**
   * There is not enough memory.
   */
  CSV_NO_MEMORY = 2,

  /**
   * A record has more bytes than the limit of the call.
   */
  CSV_TOO_LARGE = 3,

  /**
   * The text breaks a rule of the format, a row doesn't have as many fields as the header of its
   * table, or a table has no header at all. The error has the line and the reason.
   */
  CSV_WRONG_FORM = 4,

  /**
   * The system couldn't read the file. The error has the system's number.
   */
  CSV_READ_FAILED = 5,

  /**
   * The system couldn't write, or the stream had an error from before.
   */
  CSV_WRITE_FAILED = 6,

  /**
   * The function of the caller refused a row. The error has its reason.
   */
  CSV_CALLBACK_FAILED = 7,

  /**
   * The last line of the file has no line break, and the table needs one: the line may have been
   * cut off. The error has the line.
   */
  CSV_OPEN_LINE = 8,

  /**
   * The first record isn't the header of the table: it has another number of names, or another
   * name. So the file is a table of another kind, or of another version.
   */
  CSV_WRONG_HEADER = 9,
};

/**
 * What csv_read_record() found. A reader has two good answers, so this enum has no value for
 * "it worked".
 */
enum csv_record_status {

  /**
   * A record.
   */
  CSV_RECORD = 0,

  /**
   * The end of the file: every record was read.
   */
  CSV_END = 1,

  /**
   * A refusal. The error has its status, its line and its reason.
   */
  CSV_RECORD_FAILED = 2,
};

/**
 * Why a call was refused, and where. A call that takes one fills it in every case: after a good
 * answer the status is CSV_OK, the numbers are 0 and the reason is the empty text.
 */
struct csv_error {

  /**
   * The kind of the refusal. It is the status that the call gave, but for csv_read_record(), whose
   * CSV_RECORD_FAILED has its kind here.
   *
   * @var enum csv_status status.
   */
  enum csv_status status;

  /**
   * The line of the file or the text, from 1. Lines are counted by their LF, also by one inside a
   * quoted field. 0 when the reason has no line: a call is wrong, or there is not enough memory
   * before a line was read.
   *
   * @var size_t line.
   */
  size_t line;

  /**
   * The number that the system gave for a read that failed, as errno has it. 0 when the system
   * refused nothing.
   *
   * @var int system_error.
   */
  int system_error;

  /**
   * The reason without its line, such as "it holds a zero byte". It ends with a zero byte, and
   * one that is too long for the room is cut behind a whole character of UTF-8.
   *
   * @var char reason[CSV_REASON_SIZE].
   */
  char reason[CSV_REASON_SIZE];
};

/**
 * Give the sentence for a status, for a message.
 *
 * It says the kind of a refusal. The reason of an error says more: which rule, which field.
 *
 * @param enum csv_status status
 *   The status.
 *
 * @return const char*
 *   The sentence, in English, with a point at its end. It is a constant, so nobody frees it. A
 *   number that is no status gives a sentence that says so.
 */
const char* csv_status_text(enum csv_status status);

/**
 * Write the sentence of an error, with its line in front: "line 3: it holds a zero byte".
 *
 * An error without a line gives its reason alone, and one without a refusal the empty text. A
 * program puts the sentence into a message of its own.
 *
 * @param const struct csv_error *error
 *   The error. NULL gives the empty text.
 * @param char text_out[static CSV_ERROR_TEXT_SIZE]
 *   Receives the sentence, which always fits and ends with a zero byte.
 */
void csv_error_text(const struct csv_error *error, char text_out[static CSV_ERROR_TEXT_SIZE]);

#endif // CSV_STATUS_CODES_H
