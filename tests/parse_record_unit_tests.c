#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/csv.h"
#include "malloc_wrapper.h"
#include "parse_record_unit_tests.h"
#include "report.h"
#include "text_cases.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "csv_parse_record()"

/**
 * The allocations for a short record: the record, its text, its fields and its
 * lengths.
 */
#define SHORT_ALLOCATION_COUNT 4

/**
 * The room for what is said about one check.
 */
#define MAX_NAME_LENGTH 96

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
  char *block = malloc(block_size);
  if (block == NULL) {
    return 0;
  }
  size_t length = copy_case_text(text_case->text, block + 1);
  struct csv_record *record = csv_parse_record(block + 1, length, text_case->format);
  // The record doesn't need the text any more.
  free(block);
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
    failures += report_check(SUBJECT, is_as_expected, text_cases[i].name);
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
  int failures = report_check(SUBJECT, (record == NULL), "the text is NULL");
  csv_record_destroy(record);
  record = csv_parse_record("a", 1, &format);
  failures += report_check(SUBJECT, (record == NULL), "the format is refused");
  csv_record_destroy(record);
  record = csv_parse_record("a,b\nc", 3, NULL);
  int is_as_expected = (record != NULL) && (record->field_count == 2) && (record->lengths[1] == 1);
  failures += report_check(SUBJECT, is_as_expected, "nothing after the length is read");
  csv_record_destroy(record);
  return failures;
}

/**
 * Fail each allocation of a short record in turn.
 *
 * @param const char *text
 *   The text of the record.
 * @param const char *name
 *   What the text shows.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_failed_allocations(const char *text, const char *name) {
  int failures = 0;
  size_t length = strlen(text);
  // The last round has one more than there are, so that nothing fails in it.
  for (int call_number = 1; call_number <= SHORT_ALLOCATION_COUNT + 1; call_number++) {
    malloc_wrapper_fail_call(call_number);
    struct csv_record *record = csv_parse_record(text, length, NULL);
    malloc_wrapper_fail_call(0);
    char description[MAX_NAME_LENGTH];
    snprintf(description, sizeof(description), "%s, and allocation %d of %d fails", name, call_number, SHORT_ALLOCATION_COUNT);
    if (call_number <= SHORT_ALLOCATION_COUNT) {
      failures += report_check(SUBJECT, (record == NULL), description);
    } else {
      failures += report_check(SUBJECT, (record != NULL), "every allocation was failed once");
    }
    csv_record_destroy(record);
  }
  return failures;
}

/** {@inheritdoc} */
int run_parse_record_unit_tests(void) {
  int failures = check_texts();
  failures += check_arguments();
  failures += check_failed_allocations("a,b\n", "two cells");
  failures += check_failed_allocations(",\n", "an empty cell first");
  failures += check_failed_allocations("\"\"", "an empty cell without a line break");
  if (failures > 0) {
    printf("%d checks of csv_parse_record() failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
