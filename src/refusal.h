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
 * @file refusal.h
 * @brief Why a text is refused, and how a caller is told.
 */

#ifndef REFUSAL_H
#define REFUSAL_H

#include <stddef.h>
#include "../include/csv.h"

/**
 * Why a text is refused.
 */
enum csv_refusal_kind {

  /**
   * It isn't.
   */
  CSV_REFUSAL_NONE,

  /**
   * It holds a zero byte.
   */
  CSV_REFUSAL_ZERO_BYTE,

  /**
   * It ends inside a quoted field.
   */
  CSV_REFUSAL_OPEN_QUOTE,

  /**
   * After a closing quote comes neither a delimiter nor the end of the line.
   */
  CSV_REFUSAL_TEXT_AFTER_QUOTE,

  /**
   * A CR outside quotes has no LF after it.
   */
  CSV_REFUSAL_LONE_CR,

  /**
   * A record is larger than the limit.
   */
  CSV_REFUSAL_TOO_LARGE,

  /**
   * There is no memory left for a record.
   */
  CSV_REFUSAL_NO_MEMORY,

  /**
   * It goes on after its one record.
   */
  CSV_REFUSAL_SECOND_RECORD,

  /**
   * The file that the text comes from can't be read.
   */
  CSV_REFUSAL_READ_ERROR,
};

/**
 * A refusal: why, and where.
 */
struct csv_refusal {

  /**
   * Why the text is refused.
   *
   * @var enum csv_refusal_kind kind.
   */
  enum csv_refusal_kind kind;

  /**
   * The line that it is about.
   *
   * @var size_t line_number.
   */
  size_t line_number;

  /**
   * The most bytes that a record may take, which the reason of CSV_REFUSAL_TOO_LARGE names.
   *
   * @var size_t max_record_size.
   */
  size_t max_record_size;
};

/**
 * Write the reason of a refusal with its line, such as "line 3: it holds a zero byte".
 *
 * @param const struct csv_refusal *refusal
 *   The refusal, of any kind but CSV_REFUSAL_NONE.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives the reason.
 */
void csv_internal_refusal_write(const struct csv_refusal *refusal, char reason[CSV_REASON_SIZE]);

/**
 * Write a reason that is about one line.
 *
 * @param size_t line_number
 *   The line.
 * @param const char *text
 *   What is wrong there: a short text of the library, or what a program wrote.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives both. What has no room is left out, and the end is a whole character of UTF-8.
 */
void csv_internal_refusal_write_line(size_t line_number, const char *text, char reason[CSV_REASON_SIZE]);

/**
 * Write a reason that is about no line, or names it already.
 *
 * @param const char *text
 *   The reason, which has room there.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives a copy.
 */
void csv_internal_refusal_copy(const char *text, char reason[CSV_REASON_SIZE]);

#endif // REFUSAL_H
