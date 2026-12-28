/**
 * @file parser_unit_tests.c
 * @brief The tests of the parser: its table, its kinds of bytes and its reasons.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../src/parser.h"
#include "../src/refusal.h"
#include "../src/rules.h"
#include "parser_unit_tests.h"

/**
 * A refusal and its reason.
 */
struct reason_case {

  /**
   * The kind of the refusal.
   *
   * @var enum csv_refusal_kind kind.
   */
  enum csv_refusal_kind kind;

  /**
   * The reason.
   *
   * @var const char *reason.
   */
  const char *reason;
};

/**
 * Every refusal, and a number that is none.
 */
static const struct reason_case reason_cases[] = {
  {CSV_REFUSAL_NONE, "it isn't refused"},
  {CSV_REFUSAL_ZERO_BYTE, "it holds a zero byte"},
  {CSV_REFUSAL_OPEN_QUOTE, "the quote that opens here never closes"},
  {CSV_REFUSAL_TEXT_AFTER_QUOTE, "there is text after a closing quote"},
  {CSV_REFUSAL_LONE_CR, "a CR has no LF after it"},
  {CSV_REFUSAL_TOO_LARGE, "the record is too large"},
  {CSV_REFUSAL_NO_MEMORY, "there is no memory left for the record"},
  {CSV_REFUSAL_SECOND_RECORD, "there is text after the record"},
  {CSV_REFUSAL_READ_ERROR, "the file can't be read"},
  {(enum csv_refusal_kind)(CSV_REFUSAL_READ_ERROR + 1), "it is refused"},
};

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
    csv_internal_parser_init(&parser, &format, SIZE_MAX);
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
  size_t case_count = sizeof(reason_cases) / sizeof(reason_cases[0]);
  int failures = check_machine();
  failures += check_end_states();
  for (size_t i = 0; i < case_count; i++) {
    const char *reason = csv_internal_refusal_describe(reason_cases[i].kind);
    int is_same = (strcmp(reason, reason_cases[i].reason) == 0);
    failures += unit_test_report("csv_internal_refusal_describe()", is_same, reason_cases[i].reason);
  }
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
