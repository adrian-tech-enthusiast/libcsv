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

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <allocator.h>
#include <test.h>
#include "../include/csv.h"
#include "parse_record_unit_tests.h"
#include "reading.h"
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
 * @param struct csv_record **record_out
 *   Receives the record.
 * @param struct csv_error *error
 *   Receives how it went.
 *
 * @return enum csv_status
 *   What csv_parse_record() gave; CSV_NO_MEMORY without a block for the text.
 */
static enum csv_status parse_case(const struct text_case *text_case, struct csv_record **record_out, struct csv_error *error) {
  // The text ends where its block ends, so Valgrind reports a byte read after
  // it. One byte before it gives an empty text an address too.
  size_t block_size = strlen(text_case->text) + 1;
  char *block = allocator_allocate_char(block_size);
  if (block == NULL) {
    return CSV_NO_MEMORY;
  }
  size_t length = copy_case_text(text_case->text, block + 1, block_size - 1);
  enum csv_status status = csv_parse_record(block + 1, length, text_case->format, record_out, error);

  // The record doesn't need the text any more.
  allocator_free(block);
  return status;
}

/**
 * Tell whether a refusal has the right kind, line and reason.
 *
 * @param const struct text_case *text_case
 *   The text, and what a reader finds in it.
 * @param const struct csv_error *error
 *   The error that csv_parse_record() gave.
 *
 * @return bool
 *   True when it is the reader's own, or names the text after the first record.
 */
static bool is_error_right(const struct text_case *text_case, const struct csv_error *error) {
  char text[CSV_ERROR_TEXT_SIZE];
  csv_error_text(error, text);
  if (error->status != CSV_WRONG_FORM || error->system_error != 0) {
    return false;
  }
  if (text_case->record_count == 0) {
    return strcmp(text, text_case->error) == 0;
  }
  return strstr(text, SECOND_RECORD) != NULL;
}

/**
 * Parse a text, and compare its record with the one expected.
 *
 * @param const struct text_case *text_case
 *   The text, and what a reader finds in it.
 *
 * @return bool
 *   True when the text gives its one record, or is refused with the right reason because it
 *   is wrong or holds more than one.
 */
static bool parses_as_expected(const struct text_case *text_case) {
  struct csv_error error = {.status = CSV_READ_FAILED, .line = 7, .system_error = 7, .reason = "nothing was written"};
  struct csv_record *record = NULL;
  enum csv_status status = parse_case(text_case, &record, &error);
  if (text_case->error[0] != '\0' || text_case->record_count > 1) {
    bool is_refused = status == CSV_WRONG_FORM && record == NULL && is_error_right(text_case, &error);
    csv_record_destroy(&record);
    return is_refused;
  }
  if (status != CSV_OK || record == NULL) {
    return false;
  }

  // A text without a record is an empty line: a record with no fields.
  const char *expected = (text_case->record_count == 0) ? "1" : text_case->expected;
  struct description description;
  start_description(&description);
  describe_record(&description, record);
  csv_record_destroy(&record);
  static const struct csv_error no_error = {.status = CSV_OK};
  return strcmp(description.text, expected) == 0 && is_same_error(&error, &no_error);
}

/**
 * Parse each text of the shared table.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_texts(void) {
  size_t failures = 0;
  for (size_t i = 0; i < text_case_count; i++) {
    bool is_as_expected = parses_as_expected(&text_cases[i]);
    failures += unit_test_report(SUBJECT, text_cases[i].name, is_as_expected);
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
 * @param enum csv_status expected_status
 *   The status expected.
 * @param const char *expected_reason
 *   The reason expected, with its line.
 * @param const char *name
 *   What is checked.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_refusal(const char *text, const struct csv_format *format, enum csv_status expected_status, const char *expected_reason, const char *name) {
  size_t length = (text == NULL) ? 0 : strlen(text);
  static struct csv_record earlier_record;
  struct csv_record *record = &earlier_record;
  struct csv_error error = {.system_error = 7, .reason = "nothing was written"};
  enum csv_status status = csv_parse_record(text, length, format, &record, &error);
  char reason[CSV_ERROR_TEXT_SIZE];
  csv_error_text(&error, reason);
  bool is_as_expected = status == expected_status && error.status == expected_status && record == NULL;
  is_as_expected = is_as_expected && error.system_error == 0 && strcmp(reason, expected_reason) == 0;
  if (!is_as_expected) {
    printf("The status is %d, and the reason is \"%s\".\n", (int)status, reason);
  }
  return unit_test_report(SUBJECT, name, is_as_expected);
}

/**
 * Leave out the place for the record, and the one for the error.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_missing_places(void) {
  struct csv_error error = {.reason = "nothing was written"};
  enum csv_status status = csv_parse_record("a", 1, NULL, NULL, &error);
  size_t failures = unit_test_report(SUBJECT, "record_out is NULL", status == CSV_BAD_ARGUMENT && error.status == CSV_BAD_ARGUMENT);
  failures += unit_test_text("the reason when csv_parse_record() has no record_out", error.reason, "there is nowhere to put the record");
  struct csv_record *record = NULL;
  status = csv_parse_record("a", 1, NULL, &record, NULL);
  failures += unit_test_report(SUBJECT, "the error is NULL, and the text is right", status == CSV_OK && record != NULL);
  csv_record_destroy(&record);
  status = csv_parse_record("\"a", 2, NULL, &record, NULL);
  failures += unit_test_report(SUBJECT, "the error is NULL, and the text is refused", status == CSV_WRONG_FORM && record == NULL);
  return failures;
}

/**
 * Parse a text that is larger than the limit of a table. A text in memory has none.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_large_text(void) {
  size_t length = CSV_DEFAULT_RECORD_SIZE + 1;
  char *text = allocator_allocate_char(length);
  if (text == NULL) {
    return unit_test_report(SUBJECT, "there is no memory for a large text", false);
  }
  memset(text, 'x', length);
  struct csv_record *record = NULL;
  enum csv_status status = csv_parse_record(text, length, NULL, &record, NULL);
  allocator_free(text);
  bool is_as_expected = status == CSV_OK && record->field_count == 1 && record->lengths[0] == length;
  csv_record_destroy(&record);
  return unit_test_report(SUBJECT, "a text of more than 1 MiB has no limit", is_as_expected);
}

/**
 * Check what csv_record_destroy() does with the pointer of its caller.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_destroy(void) {
  struct csv_record *record = NULL;
  enum csv_status status = csv_parse_record("a", 1, NULL, &record, NULL);
  csv_record_destroy(&record);
  size_t failures = unit_test_report("csv_record_destroy()", "the pointer of the caller is NULL afterwards", status == CSV_OK && record == NULL);
  csv_record_destroy(&record);
  csv_record_destroy(NULL);
  return failures + unit_test_report("csv_record_destroy()", "without a record, nothing happens", record == NULL);
}

/**
 * Check the arguments that are refused, and the line that a reason names.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_refusals(void) {
  const struct csv_format format = {.delimiter = '\n', .quote = '"'};
  size_t failures = check_refusal(NULL, NULL, CSV_BAD_ARGUMENT, "the text is NULL", "the text is NULL");
  failures += check_refusal("a", &format, CSV_BAD_ARGUMENT, "the format needs a delimiter and a quote: two different ASCII characters, and no line break", "the format is refused");
  failures += check_refusal("\"a\nb\"\nc", NULL, CSV_WRONG_FORM, "line 3" SECOND_RECORD, "the reason has the line where the text goes on");
  return failures + check_missing_places();
}

/**
 * Check that a text ends at its length.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_length(void) {
  struct csv_record *record = NULL;
  enum csv_status status = csv_parse_record("a,b\nc", 3, NULL, &record, NULL);
  bool is_as_expected = status == CSV_OK && record->field_count == 2 && record->lengths[1] == 1;
  csv_record_destroy(&record);
  size_t failures = unit_test_report(SUBJECT, "nothing after the length is read", is_as_expected);

  status = csv_parse_record("\xEF\xBB\xBF", 2, NULL, &record, NULL);
  bool is_field = status == CSV_OK && record->field_count == 1 && record->lengths[0] == 2;
  csv_record_destroy(&record);
  return failures + unit_test_report(SUBJECT, "a byte-order mark that goes on after the length is a field", is_field);
}

/** {@inheritdoc} */
size_t run_parse_record_unit_tests(void) {
  size_t failures = check_texts();
  failures += check_refusals();
  failures += check_length();
  failures += check_large_text();
  failures += check_destroy();
  return failures;
}
