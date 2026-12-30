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
 * @file parse_record_unit_tests.c
 * @brief The tests of csv_parse_record(): its texts, its reasons and its length.
 */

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
 * What is said about a text with more than one record, behind its line.
 */
#define SECOND_RECORD ": there is text after the record"

/**
 * Parse a text that lies in a block of its own size.
 *
 * @param const struct text_case *text_case
 *   The text.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives the reason of a refusal.
 *
 * @return struct csv_record*
 *   The record; NULL when the text is refused.
 */
static struct csv_record* parse_case(const struct text_case *text_case, char reason[CSV_REASON_SIZE]) {
  // The text ends where its block ends, so Valgrind reports a byte read after
  // it. One byte before it gives an empty text an address too.
  size_t block_size = strlen(text_case->text) + 1;
  char *block = allocator_allocate(block_size, sizeof(char));
  if (block == NULL) {
    return NULL;
  }
  size_t length = copy_case_text(text_case->text, block + 1, block_size - 1);
  struct csv_record *record = csv_parse_record(block + 1, length, text_case->format, reason);

  // The record doesn't need the text any more.
  allocator_free(block);
  return record;
}

/**
 * Tell whether a refusal has the right reason.
 *
 * @param const struct text_case *text_case
 *   The text, and what a reader finds in it.
 * @param const char *reason
 *   The reason that csv_parse_record() gave.
 *
 * @return int
 *   1 when it is the reader's own, or names the text after the first record;
 *   otherwise 0.
 */
static int is_reason_right(const struct text_case *text_case, const char *reason) {
  if (text_case->record_count == 0) {
    return strcmp(reason, text_case->error) == 0;
  }
  return strstr(reason, SECOND_RECORD) != NULL;
}

/**
 * Parse a text, and compare its record with the one expected.
 *
 * @param const struct text_case *text_case
 *   The text, and what a reader finds in it.
 *
 * @return int
 *   1 when the text gives its one record, or is refused with the right reason because it
 *   is wrong or holds more than one; otherwise 0.
 */
static int parses_as_expected(const struct text_case *text_case) {
  char reason[CSV_REASON_SIZE] = "nothing was written";
  struct csv_record *record = parse_case(text_case, reason);
  if (text_case->error[0] != '\0' || text_case->record_count > 1) {
    int is_refused = record == NULL && is_reason_right(text_case, reason);
    csv_record_destroy(record);
    return is_refused;
  }
  if (record == NULL) {
    return 0;
  }

  // A text without a record is an empty line: a record with no fields.
  const char *expected = (text_case->record_count == 0) ? "1" : text_case->expected;
  struct description description;
  start_description(&description);
  describe_record(&description, record);
  csv_record_destroy(record);
  return strcmp(description.text, expected) == 0 && reason[0] == '\0';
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
 * Check a text that is refused.
 *
 * @param const char *text
 *   The text, or NULL.
 * @param const struct csv_format *format
 *   The format, or NULL.
 * @param const char *expected_reason
 *   The reason expected.
 * @param const char *name
 *   What is checked.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_refusal(const char *text, const struct csv_format *format, const char *expected_reason, const char *name) {
  size_t length = (text == NULL) ? 0 : strlen(text);
  char reason[CSV_REASON_SIZE] = "nothing was written";
  struct csv_record *record = csv_parse_record(text, length, format, reason);
  int is_as_expected = record == NULL && strcmp(reason, expected_reason) == 0;
  if (is_as_expected == 0) {
    printf("The reason is \"%s\".\n", reason);
  }
  csv_record_destroy(record);
  return unit_test_report(SUBJECT, is_as_expected, name);
}

/**
 * Check the arguments that are refused, and the line that a reason names.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refusals(void) {
  const struct csv_format format = {.delimiter = '\n', .quote = '"'};
  int failures = check_refusal(NULL, NULL, "the text is NULL", "the text is NULL");
  failures += check_refusal("a", &format, "the format needs a delimiter and a quote: two different ASCII characters, and no line break", "the format is refused");
  failures += check_refusal("\"a\nb\"\nc", NULL, "line 3" SECOND_RECORD, "the reason has the line where the text goes on");
  struct csv_record *record = csv_parse_record("a", 1, NULL, NULL);
  failures += unit_test_report(SUBJECT, (record == NULL), "the reason is NULL");
  csv_record_destroy(record);
  return failures;
}

/**
 * Check that a text ends at its length.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_length(void) {
  char reason[CSV_REASON_SIZE];
  struct csv_record *record = csv_parse_record("a,b\nc", 3, NULL, reason);
  int is_as_expected = record != NULL && record->field_count == 2 && record->lengths[1] == 1;
  csv_record_destroy(record);
  int failures = unit_test_report(SUBJECT, is_as_expected, "nothing after the length is read");

  record = csv_parse_record("\xEF\xBB\xBF", 2, NULL, reason);
  int is_field = record != NULL && record->field_count == 1 && record->lengths[0] == 2;
  csv_record_destroy(record);
  return failures + unit_test_report(SUBJECT, is_field, "a byte-order mark that goes on after the length is a field");
}

/** {@inheritdoc} */
int run_parse_record_unit_tests(void) {
  int failures = check_texts();
  failures += check_refusals();
  failures += check_length();
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
