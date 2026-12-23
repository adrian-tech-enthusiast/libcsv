#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../src/parser.h"
#include "parser_unit_tests.h"

/**
 * A refusal and its reason.
 */
struct reason_case {

  /**
   * The refusal.
   *
   * @var enum csv_refusal refusal.
   */
  enum csv_refusal refusal;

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
  {CSV_REFUSAL_READ_ERROR, "the file can't be read"},
  {(enum csv_refusal)(CSV_REFUSAL_READ_ERROR + 1), "it is refused"},
};

/** {@inheritdoc} */
int run_parser_unit_tests(void) {
  size_t case_count = sizeof(reason_cases) / sizeof(reason_cases[0]);
  int failures = 0;
  for (size_t i = 0; i < case_count; i++) {
    const char *reason = csv_refusal_describe(reason_cases[i].refusal);
    int is_same = (strcmp(reason, reason_cases[i].reason) == 0);
    failures += unit_test_report("csv_refusal_describe()", is_same, reason_cases[i].reason);
  }
  if (failures > 0) {
    printf("%d checks of the reasons for a refusal failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
