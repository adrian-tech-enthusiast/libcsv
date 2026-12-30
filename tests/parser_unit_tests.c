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

#include <stdio.h>
#include <stdlib.h>
#include <test.h>
#include "../src/parser.h"
#include "../src/rules.h"
#include "parser_unit_tests.h"

/**
 * Check the table of the parser: no entry is missing or wrong, and from each state a
 * record can still end.
 *
 * @return int
 *   0 when it has no problem; otherwise 1.
 */
static int check_machine(void) {
  unsigned char marks[CSV_STATE_COUNT];
  struct state_machine_finding finding = state_machine_check(&csv_internal_machine, marks, sizeof(marks));
  if (finding.problem != STATE_MACHINE_NO_PROBLEM) {
    printf("Problem %d in state %d, with the kind %d.\n", (int)finding.problem, finding.state, finding.event);
  }
  return unit_test_report("csv_internal_machine", (finding.problem == STATE_MACHINE_NO_PROBLEM), "the table has no problem");
}

/**
 * Tell whether the table of the parser names a state as one where a text may end.
 *
 * @param int state
 *   The state.
 *
 * @return int
 *   1 when it does; otherwise 0.
 */
static int is_end_state(int state) {
  for (int i = 0; i < csv_internal_machine.end_count; i++) {
    if (csv_internal_machine.end_states[i] == state) {
      return 1;
    }
  }
  return 0;
}

/**
 * Check that a text may end in the states that the table names, and in no other one.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_end_states(void) {
  const struct csv_format format = {.delimiter = ',', .quote = '"'};
  int wrong_count = 0;
  for (int state = 0; state < CSV_STATE_COUNT; state++) {
    struct csv_parser parser;
    csv_internal_parser_init(&parser, &format, 0);
    parser.state = state;
    enum csv_parser_result result = csv_internal_parser_finish(&parser);
    csv_internal_parser_clear(&parser);
    int may_end = (result != CSV_PARSER_REFUSED);
    if (may_end != is_end_state(state)) {
      printf("A text that ends in state %d is answered with %d.\n", state, (int)result);
      wrong_count++;
    }
  }
  return unit_test_report("csv_internal_parser_finish()", wrong_count == 0, "a text may end where the table says, and nowhere else");
}

/** {@inheritdoc} */
int run_parser_unit_tests(void) {
  int failures = check_machine();
  failures += check_end_states();
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
