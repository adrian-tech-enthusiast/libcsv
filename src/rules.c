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
 * @file rules.c
 * @brief The rules of CSV as one table: what each kind of byte does in each state. parser.c
 *   looks up here what to do with a byte.
 */

#include <stddef.h>
#include "rules.h"

/**
 * The quoting rules of CSV: what each kind of byte does in each state. The next
 * state CSV_STATE_RECORD_START means that the record is complete.
 *
 * The numbers are the rules of RFC 4180, section 2. A record ends at a CRLF (1), or
 * at an LF alone, which the RFC doesn't have. Delimiters stand between the fields (4).
 * A quote opens a field only at its start (5). A quote later in a field without quotes is
 * text, where rule 5 allows none. Rules 6 and 7 stand beside their rows.
 */
static const struct state_machine_transition transitions[CSV_STATE_COUNT][CSV_KIND_COUNT] = {
  [CSV_STATE_RECORD_START] = {
    [CSV_KIND_DELIMITER] = {CSV_ACTION_END_FIELD, CSV_STATE_FIELD_START},
    [CSV_KIND_QUOTE] = {CSV_ACTION_OPEN_QUOTE, CSV_STATE_QUOTED},
    [CSV_KIND_CARRIAGE_RETURN] = {CSV_ACTION_SKIP, CSV_STATE_LINE_END},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_SKIP, CSV_STATE_RECORD_START},
    [CSV_KIND_TEXT] = {CSV_ACTION_ADD, CSV_STATE_PLAIN},
  },
  [CSV_STATE_FIELD_START] = {
    [CSV_KIND_DELIMITER] = {CSV_ACTION_END_FIELD, CSV_STATE_FIELD_START},
    [CSV_KIND_QUOTE] = {CSV_ACTION_OPEN_QUOTE, CSV_STATE_QUOTED},
    [CSV_KIND_CARRIAGE_RETURN] = {CSV_ACTION_END_FIELD, CSV_STATE_LINE_END},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_END_FIELD, CSV_STATE_RECORD_START},
    [CSV_KIND_TEXT] = {CSV_ACTION_ADD, CSV_STATE_PLAIN},
  },
  [CSV_STATE_PLAIN] = {
    [CSV_KIND_DELIMITER] = {CSV_ACTION_END_FIELD, CSV_STATE_FIELD_START},
    [CSV_KIND_QUOTE] = {CSV_ACTION_ADD, CSV_STATE_PLAIN},
    [CSV_KIND_CARRIAGE_RETURN] = {CSV_ACTION_END_FIELD, CSV_STATE_LINE_END},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_END_FIELD, CSV_STATE_RECORD_START},
    [CSV_KIND_TEXT] = {CSV_ACTION_ADD, CSV_STATE_PLAIN},
  },
  [CSV_STATE_QUOTED] = {
    [CSV_KIND_DELIMITER] = {CSV_ACTION_ADD, CSV_STATE_QUOTED}, // Rule 6: text, as the two line breaks.
    [CSV_KIND_QUOTE] = {CSV_ACTION_SKIP, CSV_STATE_QUOTE_SEEN},
    [CSV_KIND_CARRIAGE_RETURN] = {CSV_ACTION_ADD, CSV_STATE_QUOTED},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_ADD, CSV_STATE_QUOTED},
    [CSV_KIND_TEXT] = {CSV_ACTION_ADD, CSV_STATE_QUOTED},
  },
  [CSV_STATE_QUOTE_SEEN] = {
    [CSV_KIND_DELIMITER] = {CSV_ACTION_END_FIELD, CSV_STATE_FIELD_START},
    [CSV_KIND_QUOTE] = {CSV_ACTION_ADD, CSV_STATE_QUOTED}, // Rule 7: two quotes are one.
    [CSV_KIND_CARRIAGE_RETURN] = {CSV_ACTION_END_FIELD, CSV_STATE_LINE_END},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_END_FIELD, CSV_STATE_RECORD_START},
    [CSV_KIND_TEXT] = {STATE_MACHINE_REFUSED, 0},
  },
  [CSV_STATE_LINE_END] = {
    [CSV_KIND_DELIMITER] = {STATE_MACHINE_REFUSED, 0},
    [CSV_KIND_QUOTE] = {STATE_MACHINE_REFUSED, 0},
    [CSV_KIND_CARRIAGE_RETURN] = {STATE_MACHINE_REFUSED, 0},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_SKIP, CSV_STATE_RECORD_START},
    [CSV_KIND_TEXT] = {STATE_MACHINE_REFUSED, 0},
  },
};

/**
 * The states in which a text may end: all of them but one. A quoted field needs its
 * closing quote.
 *
 * This list is for state_machine_check(). csv_internal_parser_finish() has the same rule as one
 * comparison, because it also names the line of the quote. A test keeps both together.
 */
static const size_t end_states[] = {CSV_STATE_RECORD_START, CSV_STATE_FIELD_START, CSV_STATE_PLAIN, CSV_STATE_QUOTE_SEEN, CSV_STATE_LINE_END};

/** {@inheritdoc} */
const struct state_machine csv_internal_machine = {
  .first = &transitions[0][0],
  .table_size = sizeof(transitions),
  .state_count = CSV_STATE_COUNT,
  .event_count = CSV_KIND_COUNT,
  .last_action = CSV_ACTION_SKIP,
  .end_states = end_states,
  .end_count = sizeof(end_states) / sizeof(end_states[0]),
};
