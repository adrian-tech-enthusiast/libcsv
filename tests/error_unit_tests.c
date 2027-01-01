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
 * @file error_unit_tests.c
 * @brief The tests of the errors, the statuses and the format.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <test.h>
#include "../include/csv.h"
#include "error_unit_tests.h"

/**
 * A status and its sentence.
 */
struct status_case {

  /**
   * The name of the check.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The status.
   *
   * @var enum csv_status status.
   */
  enum csv_status status;

  /**
   * The sentence that it should have.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * A format, and the answer about it.
 */
struct format_case {

  /**
   * What the format shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The delimiter and the quote.
   *
   * @var struct csv_format format.
   */
  struct csv_format format;

  /**
   * The status expected.
   *
   * @var enum csv_status expected.
   */
  enum csv_status expected;
};

/**
 * Every status, and numbers that are none.
 */
static const struct status_case status_cases[] = {
  {"the sentence of CSV_OK", CSV_OK, "It worked."},
  {"the sentence of CSV_BAD_ARGUMENT", CSV_BAD_ARGUMENT, "The call is wrong: something that it needs is missing or makes no sense."},
  {"the sentence of CSV_NO_MEMORY", CSV_NO_MEMORY, "There is not enough memory."},
  {"the sentence of CSV_TOO_LARGE", CSV_TOO_LARGE, "A record is above the limit."},
  {"the sentence of CSV_WRONG_FORM", CSV_WRONG_FORM, "The text breaks a rule of the format, or a row doesn't fit its table."},
  {"the sentence of CSV_READ_FAILED", CSV_READ_FAILED, "The system could not read the file."},
  {"the sentence of CSV_WRITE_FAILED", CSV_WRITE_FAILED, "The system could not write the file."},
  {"the sentence of CSV_CALLBACK_FAILED", CSV_CALLBACK_FAILED, "The function of the caller refused a row."},
  {"the sentence of CSV_OPEN_LINE", CSV_OPEN_LINE, "The last line has no line break, so it may have been cut off."},
  {"the sentence of CSV_WRONG_HEADER", CSV_WRONG_HEADER, "The header isn't the one of this table."},
  {"the sentence of -1", (enum csv_status)-1, "This number is no status of libcsv."},
  {"the sentence of the number behind the last status", (enum csv_status)(CSV_WRONG_HEADER + 1), "This number is no status of libcsv."},
};

/**
 * Some formats. The tests of csv_write_record() have every character that is refused.
 */
static const struct format_case format_cases[] = {
  {"a semicolon and a double quote", {.delimiter = ';', .quote = '"'}, CSV_OK},
  {"two characters that are the same", {.delimiter = '"', .quote = '"'}, CSV_BAD_ARGUMENT},
  {"a wrong delimiter", {.delimiter = '\n', .quote = '"'}, CSV_BAD_ARGUMENT},
  {"a wrong quote", {.delimiter = ',', .quote = '\r'}, CSV_BAD_ARGUMENT},
  {"a format of zeros", {.delimiter = '\0', .quote = '\0'}, CSV_BAD_ARGUMENT},
};

/**
 * Check the sentence of each status.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_status_texts(void) {
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(status_cases) / sizeof(status_cases[0]); i++) {
    const char *text = csv_status_text(status_cases[i].status);
    failures += unit_test_text(status_cases[i].name, text, status_cases[i].expected);
  }
  return failures;
}

/**
 * Check the sentence of errors with a line and without one.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_error_texts(void) {
  char text[CSV_ERROR_TEXT_SIZE] = "nothing was written";
  csv_error_text(NULL, text);
  size_t failures = unit_test_text("the text without an error", text, "");
  struct csv_error error = {.status = CSV_BAD_ARGUMENT, .reason = "the stream is NULL"};
  csv_error_text(&error, text);
  failures += unit_test_text("the text of an error without a line", text, "the stream is NULL");
  error.line = 3;
  csv_error_text(&error, text);
  failures += unit_test_text("the text of an error with a line", text, "line 3: the stream is NULL");

  // The longest reason, and the largest line.
  error.line = SIZE_MAX;
  memset(error.reason, 'x', sizeof(error.reason) - 1);
  error.reason[sizeof(error.reason) - 1] = '\0';
  char expected[CSV_ERROR_TEXT_SIZE + 1];
  int length = snprintf(expected, sizeof(expected), "line %zu: %s", error.line, error.reason);
  csv_error_text(&error, text);
  bool is_whole = length < CSV_ERROR_TEXT_SIZE && strcmp(text, expected) == 0;
  return failures + unit_test_report("csv_error_text()", "the longest reason fits with the largest line", is_whole);
}

/**
 * Check the helper that refuses a row.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_refuse_row(void) {
  struct csv_error error = {.status = CSV_OK, .line = 4, .system_error = 5, .reason = "the old reason"};
  enum csv_status status = csv_refuse_row(&error, NULL);
  size_t failures = unit_test_report("csv_refuse_row()", "without a reason, it refuses too", status == CSV_CALLBACK_FAILED);
  failures += unit_test_text("the reason after csv_refuse_row() without one", error.reason, "the old reason");
  status = csv_refuse_row(NULL, "the price is no number");
  failures += unit_test_report("csv_refuse_row()", "without an error, it refuses too", status == CSV_CALLBACK_FAILED);
  status = csv_refuse_row(&error, "the price is no number");
  failures += unit_test_report("csv_refuse_row()", "a reason", status == CSV_CALLBACK_FAILED);
  failures += unit_test_text("the reason after csv_refuse_row()", error.reason, "the price is no number");

  // A reason of 254 letters, and a character of two bytes that is one byte too long.
  char reason[CSV_REASON_SIZE + 1];
  memset(reason, 'x', CSV_REASON_SIZE - 2);
  memcpy(reason + CSV_REASON_SIZE - 2, "\xC3\xA9", 3);
  status = csv_refuse_row(&error, reason);
  reason[CSV_REASON_SIZE - 2] = '\0';
  bool is_cut_right = status == CSV_CALLBACK_FAILED && strcmp(error.reason, reason) == 0;
  return failures + unit_test_report("csv_refuse_row()", "a reason that is too long is cut behind a whole character", is_cut_right);
}

/**
 * Check the formats.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_formats(void) {
  enum csv_status status = csv_check_format(NULL);
  size_t failures = unit_test_report("csv_check_format()", "no format, which is a comma and a double quote", status == CSV_OK);
  for (size_t i = 0; i < sizeof(format_cases) / sizeof(format_cases[0]); i++) {
    status = csv_check_format(&format_cases[i].format);
    failures += unit_test_report("csv_check_format()", format_cases[i].name, status == format_cases[i].expected);
  }
  return failures;
}

/** {@inheritdoc} */
size_t run_error_unit_tests(void) {
  size_t failures = check_status_texts();
  failures += check_error_texts();
  failures += check_refuse_row();
  failures += check_formats();
  return failures;
}
