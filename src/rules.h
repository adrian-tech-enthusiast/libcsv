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
 * @file rules.h
 * @brief The rules of CSV: where in a record a parser can be, what a byte can mean there, and
 *   what is done with it.
 */

#ifndef RULES_H
#define RULES_H

#include <state_machine.h>

/**
 * Where in a record the parser is.
 */
enum csv_parser_state {

  /**
   * Before the first byte of a record.
   */
  CSV_STATE_RECORD_START,

  /**
   * After a delimiter, before the first byte of the next field.
   */
  CSV_STATE_FIELD_START,

  /**
   * In a field without quotes.
   */
  CSV_STATE_PLAIN,

  /**
   * Between the quotes of a field.
   */
  CSV_STATE_QUOTED,

  /**
   * After a quote in a quoted field: it ends the field, unless another follows.
   */
  CSV_STATE_QUOTE_SEEN,

  /**
   * After a CR that ended the last field: only an LF can follow.
   */
  CSV_STATE_LINE_END,

  /**
   * The number of states.
   */
  CSV_STATE_COUNT,
};

/**
 * What a byte means outside a quoted field.
 */
enum csv_byte_kind {

  /**
   * The delimiter.
   */
  CSV_KIND_DELIMITER,

  /**
   * The quote.
   */
  CSV_KIND_QUOTE,

  /**
   * A CR.
   */
  CSV_KIND_CARRIAGE_RETURN,

  /**
   * An LF.
   */
  CSV_KIND_LINE_FEED,

  /**
   * Any other byte.
   */
  CSV_KIND_TEXT,

  /**
   * The number of kinds.
   */
  CSV_KIND_COUNT,
};

/**
 * What the parser does with a byte that it takes. The first action is 1, because 0 is
 * STATE_MACHINE_MISSING, the action of an entry that nobody wrote.
 */
enum csv_byte_action {

  /**
   * Add it to the field.
   */
  CSV_ACTION_ADD = 1,

  /**
   * End the field. The byte is in none.
   */
  CSV_ACTION_END_FIELD,

  /**
   * Remember the line of an opening quote.
   */
  CSV_ACTION_OPEN_QUOTE,

  /**
   * Nothing but go to the next state.
   */
  CSV_ACTION_SKIP,
};

/**
 * The parser's rules as a state machine: its events are the kinds of a byte, and its
 * actions are what the parser does with one.
 */
extern const struct state_machine csv_internal_machine;

#endif // RULES_H
