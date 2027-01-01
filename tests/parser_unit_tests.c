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
 * @file parser_unit_tests.c
 * @brief The tests of the parser's table: whether it is complete, and where a text may end.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <state_machine_check.h>
#include <test.h>
#include "../src/parser.h"
#include "../src/rules.h"
#include "parser_unit_tests.h"

/**
 * Check the table of the parser: no entry is missing or wrong, and from each state a
 * record can still end.
 *
 * @return size_t
 *   0 when it has no problem; otherwise 1.
 */
static size_t check_machine(void) {
  struct state_machine_transition room[CSV_STATE_COUNT][CSV_KIND_COUNT];
  struct state_machine_finding finding = state_machine_check(&csv_internal_machine, &room[0][0], sizeof(room));
  if (finding.status != STATE_MACHINE_OK) {
    const char *text = state_machine_status_text(finding.status);
    printf("State %zu, with the kind %zu: %s\n", finding.state, finding.event, text);
  }
  return unit_test_report("csv_internal_machine", "the table has no problem", finding.status == STATE_MACHINE_OK);
}

/**
 * Tell whether the table of the parser names a state as one where a text may end.
 *
 * @param size_t state
 *   The state.
 *
 * @return bool
 *   True when it does.
 */
static bool is_end_state(size_t state) {
  for (size_t i = 0; i < csv_internal_machine.end_count; i++) {
    if (csv_internal_machine.end_states[i] == state) {
      return true;
    }
  }
  return false;
}

/**
 * Check that a text may end in the states that the table names, and in no other one.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_end_states(void) {
  const struct csv_format format = {.delimiter = ',', .quote = '"'};
  size_t wrong_count = 0;
  for (size_t state = 0; state < CSV_STATE_COUNT; state++) {
    struct csv_parser parser;
    csv_internal_parser_init(&parser, &format, 0);
    parser.state = (enum csv_parser_state)state;
    enum csv_parser_result result = csv_internal_parser_finish(&parser);
    csv_internal_parser_clear(&parser);
    bool may_end = (result != CSV_PARSER_REFUSED);
    if (may_end != is_end_state(state)) {
      printf("A text that ends in state %zu is answered with %d.\n", state, (int)result);
      wrong_count++;
    }
  }
  return unit_test_report("csv_internal_parser_finish()", "a text may end where the table says, and nowhere else", wrong_count == 0);
}

/** {@inheritdoc} */
size_t run_parser_unit_tests(void) {
  size_t failures = check_machine();
  failures += check_end_states();
  return failures;
}
