#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <allocator.h>
#include <test.h>
#include "../include/csv.h"
#include "parse_record_unit_tests.h"
#include "text_cases.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "csv_parse_record()"

/**
 * Parse a text, and compare its record with the one expected.
 *
 * @param const struct text_case *text_case
 *   The text, and what a reader finds in it.
 *
 * @return int
 *   1 when the text gives its one record, or is refused because it is wrong or
 *   holds more than one; otherwise 0.
 */
static int parses_as_expected(const struct text_case *text_case) {
  // The text ends where its block ends, so Valgrind reports a byte read after
  // it. One byte before it gives an empty text an address too.
  size_t block_size = strlen(text_case->text) + 1;
  char *block = allocator_allocate(block_size, sizeof(char));
  if (block == NULL) {
    return 0;
  }
  size_t length = copy_case_text(text_case->text, block + 1);
  struct csv_record *record = csv_parse_record(block + 1, length, text_case->format);
  // The record doesn't need the text any more.
  allocator_free(block);
  if ((text_case->error[0] != '\0') || (text_case->record_count > 1)) {
    int is_refused = (record == NULL);
    csv_record_destroy(record);
    return is_refused;
  }
  if (record == NULL) {
    return 0;
  }
  // A text without a record is an empty line: a record with no cells.
  const char *expected = (text_case->record_count == 0) ? "1" : text_case->expected;
  struct description description;
  start_description(&description);
  describe_record(&description, record);
  csv_record_destroy(record);
  return (strcmp(description.text, expected) == 0);
}

/**
 * Parse each text of the shared table.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_texts(void) {
  int failures = 0;
  for (size_t i = 0; i < text_case_count; i++) {
    int is_as_expected = parses_as_expected(&text_cases[i]);
    failures += unit_test_report(SUBJECT, is_as_expected, text_cases[i].name);
  }
  return failures;
}

/**
 * Check the arguments: the ones that are refused, and the length.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_arguments(void) {
  const struct csv_format format = {.delimiter = '\n', .quote = '"'};
  struct csv_record *record = csv_parse_record(NULL, 0, NULL);
  int failures = unit_test_report(SUBJECT, (record == NULL), "the text is NULL");
  csv_record_destroy(record);
  record = csv_parse_record("a", 1, &format);
  failures += unit_test_report(SUBJECT, (record == NULL), "the format is refused");
  csv_record_destroy(record);
  record = csv_parse_record("a,b\nc", 3, NULL);
  int is_as_expected = (record != NULL) && (record->field_count == 2) && (record->lengths[1] == 1);
  failures += unit_test_report(SUBJECT, is_as_expected, "nothing after the length is read");
  csv_record_destroy(record);
  return failures;
}

/** {@inheritdoc} */
int run_parse_record_unit_tests(void) {
  int failures = check_texts();
  failures += check_arguments();
  if (failures > 0) {
    printf("%d checks of csv_parse_record() failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
