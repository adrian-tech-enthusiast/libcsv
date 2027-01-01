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
 * @file writer_unit_tests.c
 * @brief The tests of the writer of a table.
 */

#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <test.h>
#include <test_files.h>
#include <test_surroundings.h>
#include "../include/csv.h"
#include "writer_unit_tests.h"

/**
 * What most names of these tests begin with.
 */
#define SUBJECT "csv_writer_finish()"

/**
 * The room that the stream to a small disk has: more than any table of these tests needs.
 */
#define DISK_BUFFER_SIZE 200

/**
 * A table, and what its writer leaves.
 */
struct writer_case {

  /**
   * The name of the check.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * How many of the three names the header has.
   *
   * @var size_t column_count.
   */
  size_t column_count;

  /**
   * The calls after csv_writer_start(), one character each, as run_steps() knows them.
   *
   * @var const char *steps.
   */
  const char *steps;

  /**
   * What csv_writer_finish() gives.
   *
   * @var enum csv_status status.
   */
  enum csv_status status;

  /**
   * What the file holds then.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * A number, and its cell.
 */
struct number_case {

  /**
   * The name of the check.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The number.
   *
   * @var double value.
   */
  double value;

  /**
   * What csv_writer_add_double() writes for it.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * The names of the columns. A table takes the first one, two of them or all.
 */
static const char *const columns[] = {"city", "country", "note"};

/**
 * Columns whose second name is missing.
 */
static const char *const columns_with_null[] = {"city", NULL};

/**
 * Right tables, and tables with one mistake. What comes after the mistake isn't written.
 */
static const struct writer_case writer_cases[] = {
  {"a header without a row", 2, "", CSV_OK, "city,country\n"},
  {"two rows", 2, "ab|ba|", CSV_OK, "city,country\na,b\nb,a\n"},
  {"a cell of each kind", 3, "a1d|", CSV_OK, "city,country,note\na,1,0.5\n"},
  {"cells that need quotes", 2, "q,|", CSV_OK, "city,country\n\"\"\"\",\",\"\n"},
  {"two empty cells", 2, "--|", CSV_OK, "city,country\n,\n"},
  {"an empty cell in a table of one column", 1, "-|a|", CSV_OK, "city\n\"\"\na\n"},
  {"a row with a cell too few", 2, "a|ab|", CSV_BAD_ARGUMENT, "city,country\na"},
  {"a row without a cell", 2, "|ab|", CSV_BAD_ARGUMENT, "city,country\n"},
  {"a row with a cell too many", 2, "aba|", CSV_BAD_ARGUMENT, "city,country\na,b"},
  {"a row whose end was forgotten", 2, "abab|ab|", CSV_BAD_ARGUMENT, "city,country\na,b"},
  {"a count too many", 1, "a1|", CSV_BAD_ARGUMENT, "city\na"},
  {"a number too many", 1, "ad|", CSV_BAD_ARGUMENT, "city\na"},
  {"a last row that isn't ended", 2, "ab|ab", CSV_BAD_ARGUMENT, "city,country\na,b\na,b"},
  {"a last row with a cell too few", 2, "ab|a", CSV_BAD_ARGUMENT, "city,country\na,b\na"},
  {"a text that is NULL", 2, "aNb|ab|", CSV_BAD_ARGUMENT, "city,country\na"},
};

/**
 * Numbers, and their cells.
 */
static const struct number_case number_cases[] = {
  {"a number with 17 digits", 0.1, "city\n0.10000000000000001\n"},
  {"a whole number", 3.0, "city\n3\n"},
  {"a negative zero", -0.0, "city\n-0\n"},
  {"a large number", 1e300, "city\n1.0000000000000001e+300\n"},
  {"a number that isn't finite", -INFINITY, "city\n-inf\n"},
  {"a number that is none", NAN, "city\nnan\n"},
};

/**
 * Make one call for a writer.
 *
 * @param struct csv_writer *writer
 *   The writer, or NULL.
 * @param char step
 *   Which call: 'a' and 'b' add this letter, '-' the empty text, 'q' a quote, ',' a comma, 'N' a
 *   text that is NULL, '1' the count 1, 'd' the number 0.5, and '|' ends the row.
 */
static void run_step(struct csv_writer *writer, char step) {
  const char text[] = {step, '\0'};
  if (step == '|') {
    csv_writer_end_row(writer);
  } else if (step == '1') {
    csv_writer_add_size(writer, 1);
  } else if (step == 'd') {
    csv_writer_add_double(writer, 0.5);
  } else if (step == 'N') {
    csv_writer_add_text(writer, NULL);
  } else if (step == '-') {
    csv_writer_add_text(writer, "");
  } else {
    csv_writer_add_text(writer, (step == 'q') ? "\"" : text);
  }
}

/**
 * Make some calls for a writer.
 *
 * @param struct csv_writer *writer
 *   The writer, or NULL.
 * @param const char *steps
 *   The calls.
 */
static void run_steps(struct csv_writer *writer, const char *steps) {
  for (size_t i = 0; steps[i] != '\0'; i++) {
    run_step(writer, steps[i]);
  }
}

/**
 * Write each table of the list into a file.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_tables(void) {
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(writer_cases) / sizeof(writer_cases[0]); i++) {
    const struct writer_case *table = &writer_cases[i];
    FILE *stream = unit_test_open_text("");
    if (stream == NULL) {
      return unit_test_report(SUBJECT, "a temporary file can't be made", false);
    }
    struct csv_writer writer = csv_writer_start(stream, NULL, columns, table->column_count);
    run_steps(&writer, table->steps);
    int system_error = 7;
    enum csv_status status = csv_writer_finish(&writer, &system_error);
    size_t length = strlen(table->expected);
    bool is_right = unit_test_has_stream_bytes(stream, table->expected, length);
    fclose(stream);
    failures += unit_test_report(SUBJECT, table->name, is_right && status == table->status && system_error == 0);
  }
  return failures;
}

/**
 * Write a table with one number, in a format.
 *
 * @param const struct csv_format *format
 *   The format, or NULL.
 * @param double value
 *   The number.
 * @param const char *expected
 *   What the file holds then.
 *
 * @return bool
 *   True when it does, and the writer says that it went well.
 */
static bool is_number_written(const struct csv_format *format, double value, const char *expected) {
  FILE *stream = unit_test_open_text("");
  if (stream == NULL) {
    printf("A temporary file can't be made.\n");
    return false;
  }
  struct csv_writer writer = csv_writer_start(stream, format, columns, 1);
  csv_writer_add_double(&writer, value);
  csv_writer_end_row(&writer);
  enum csv_status status = csv_writer_finish(&writer, NULL);
  size_t length = strlen(expected);
  bool is_right = unit_test_has_stream_bytes(stream, expected, length);
  fclose(stream);
  return is_right && status == CSV_OK;
}

/**
 * Write 0.5 in a language with a decimal comma.
 *
 * @param void *context
 *   Unused.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_number_in_language(void *context) {
  (void)context;
  bool is_right = is_number_written(NULL, 0.5, "city\n0.5\n");
  return unit_test_report("csv_writer_add_double()", "a point in a language with a decimal comma", is_right);
}

/**
 * Check the cells of numbers.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_numbers(void) {
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(number_cases) / sizeof(number_cases[0]); i++) {
    bool is_right = is_number_written(NULL, number_cases[i].value, number_cases[i].expected);
    failures += unit_test_report("csv_writer_add_double()", number_cases[i].name, is_right);
  }

  // With a point between the fields, the number would be two of them.
  const struct csv_format points = {.delimiter = '.', .quote = '"'};
  bool is_quoted = is_number_written(&points, 0.5, "city\n\"0.5\"\n");
  failures += unit_test_report("csv_writer_add_double()", "a number with the delimiter inside is quoted", is_quoted);
  return failures + unit_test_in_language("es_ES.utf8", "0,5", check_number_in_language, NULL);
}

/**
 * Check the cell of the largest count.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_largest_size(void) {
  char expected[50];
  int length = snprintf(expected, sizeof(expected), "city\n%zu\n", SIZE_MAX);
  FILE *stream = unit_test_open_text("");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  struct csv_writer writer = csv_writer_start(stream, NULL, columns, 1);
  csv_writer_add_size(&writer, SIZE_MAX);
  csv_writer_end_row(&writer);
  enum csv_status status = csv_writer_finish(&writer, NULL);
  bool is_right = unit_test_has_stream_bytes(stream, expected, (size_t)length);
  fclose(stream);
  return unit_test_report("csv_writer_add_size()", "the largest count", is_right && status == CSV_OK);
}

/**
 * Check a table that csv_writer_start() refuses: nothing is written, also by the later calls.
 *
 * @param struct csv_writer writer
 *   What csv_writer_start() gave.
 * @param FILE *stream
 *   Its file, without a byte; or NULL.
 * @param const char *name
 *   Why it is refused.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_refused_start(struct csv_writer writer, FILE *stream, const char *name) {
  run_steps(&writer, "ab|");
  enum csv_status status = csv_writer_finish(&writer, NULL);
  bool is_empty = (stream == NULL || unit_test_has_stream_bytes(stream, "", 0));
  return unit_test_report("csv_writer_start()", name, is_empty && status == CSV_BAD_ARGUMENT);
}

/**
 * Check each argument that csv_writer_start() refuses.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_refused_starts(void) {
  struct csv_writer writer = csv_writer_start(NULL, NULL, columns, 2);
  size_t failures = check_refused_start(writer, NULL, "the stream is NULL");
  FILE *stream = unit_test_open_text("");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  writer = csv_writer_start(stream, NULL, NULL, 2);
  failures += check_refused_start(writer, stream, "the list of columns is NULL");
  writer = csv_writer_start(stream, NULL, columns_with_null, 2);
  failures += check_refused_start(writer, stream, "a column name is NULL");
  writer = csv_writer_start(stream, NULL, columns, 0);
  failures += check_refused_start(writer, stream, "the table has no columns");
  const struct csv_format format = {.delimiter = ',', .quote = ','};
  writer = csv_writer_start(stream, &format, columns, 2);
  failures += check_refused_start(writer, stream, "the format is refused");
  fclose(stream);

  // Nobody has used this stream yet, so it can still be set.
  stream = unit_test_open_text("");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  int orientation = fwide(stream, 1);
  writer = csv_writer_start(stream, NULL, columns, 2);
  enum csv_status status = csv_writer_finish(&writer, NULL);
  fclose(stream);
  return failures + unit_test_report("csv_writer_start()", "a stream that was set to wide characters", orientation > 0 && status == CSV_BAD_ARGUMENT);
}

/**
 * Write a table to a disk with little room.
 *
 * @param size_t room
 *   How many bytes the disk takes.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum csv_status
 *   What csv_writer_finish() gave; CSV_READ_FAILED when the disk can't be opened.
 */
static enum csv_status write_to_small_disk(size_t room, int *system_error_out) {
  char buffer[DISK_BUFFER_SIZE];
  FILE *stream = unit_test_open_nearly_full_disk(buffer, sizeof(buffer), room);
  if (stream == NULL) {
    return CSV_READ_FAILED;
  }
  struct csv_writer writer = csv_writer_start(stream, NULL, columns, 2);

  // After the failure the stream takes bytes again. The writer still says what happened first.
  run_steps(&writer, "a1|qd|-");
  clearerr(stream);
  run_steps(&writer, "a|aba");
  enum csv_status status = csv_writer_finish(&writer, system_error_out);

  // What is in the buffer can't be written either.
  fclose(stream);
  return status;
}

/**
 * Let the disk get full at each byte of a table.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_small_disks(void) {
  size_t length = strlen("city,country\na,1\n\"\"\"\",0.5\n,a\na,b");
  for (size_t room = 0; room < length; room++) {
    int system_error = 7;
    enum csv_status status = write_to_small_disk(room, &system_error);
    if (status != CSV_WRITE_FAILED || system_error != ENOSPC) {
      printf("With room for %zu bytes, the status is %d and the number of the system %d.\n", room, (int)status, system_error);
      return unit_test_report(SUBJECT, "a disk that gets full at any byte", false);
    }
  }
  int system_error = 7;
  enum csv_status status = write_to_small_disk(DISK_BUFFER_SIZE - 1, &system_error);

  // With room enough, only the cell too many at the end is wrong.
  return unit_test_report(SUBJECT, "a disk that gets full at any byte", status == CSV_BAD_ARGUMENT && system_error == 0);
}

/**
 * Check a writer whose stream has an error that the writer didn't see.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_errors_of_the_stream(void) {
  FILE *stream = unit_test_open_full_disk();
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "there is no full disk", false);
  }
  struct csv_writer writer = csv_writer_start(stream, NULL, columns, 2);
  int flush_status = fflush(stream);
  int system_error = 7;
  enum csv_status status = csv_writer_finish(&writer, &system_error);
  bool is_right = flush_status != 0 && status == CSV_WRITE_FAILED && system_error == 0;
  size_t failures = unit_test_report(SUBJECT, "the program's own fflush() has failed", is_right);
  writer = csv_writer_start(stream, NULL, columns, 2);
  status = csv_writer_finish(&writer, NULL);
  failures += unit_test_report("csv_writer_start()", "a stream with an old error", status == CSV_WRITE_FAILED);
  clearerr(stream);
  writer = csv_writer_start(stream, NULL, columns, 2);
  flush_status = fflush(stream);
  run_steps(&writer, "a");
  clearerr(stream);
  run_steps(&writer, "b|");
  status = csv_writer_finish(&writer, NULL);
  fclose(stream);
  return failures + unit_test_report(SUBJECT, "a cell after the failed fflush() stops the writer", flush_status != 0 && status == CSV_WRITE_FAILED);
}

/**
 * Check the calls for a writer that was never started, for one that is finished, and without one.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_missing_writers(void) {
  int system_error = 7;
  run_steps(NULL, "a1d|");
  enum csv_status status = csv_writer_finish(NULL, &system_error);
  size_t failures = unit_test_report(SUBJECT, "the writer is NULL", status == CSV_BAD_ARGUMENT && system_error == 0);
  struct csv_writer writer = {.stream = NULL};
  run_steps(&writer, "a1d|");
  status = csv_writer_finish(&writer, NULL);
  failures += unit_test_report(SUBJECT, "a writer of zeros was never started", status == CSV_BAD_ARGUMENT);
  FILE *stream = unit_test_open_text("");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  writer = csv_writer_start(stream, NULL, columns, 2);
  run_steps(&writer, "ab|");
  enum csv_status first_status = csv_writer_finish(&writer, NULL);
  run_steps(&writer, "ab|");
  status = csv_writer_finish(&writer, NULL);
  bool is_right = unit_test_has_stream_bytes(stream, "city,country\na,b\n", 17);
  fclose(stream);
  failures += unit_test_report(SUBJECT, "a row after the finish isn't written", is_right);
  return failures + unit_test_report(SUBJECT, "a second finish is refused", first_status == CSV_OK && status == CSV_BAD_ARGUMENT);
}

/** {@inheritdoc} */
size_t run_writer_unit_tests(void) {
  size_t failures = check_tables();
  failures += check_numbers();
  failures += check_largest_size();
  failures += check_refused_starts();
  failures += check_small_disks();
  failures += check_errors_of_the_stream();
  failures += check_missing_writers();
  return failures;
}
