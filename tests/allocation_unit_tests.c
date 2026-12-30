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
 * @file allocation_unit_tests.c
 * @brief The tests of missing memory: each allocation of each job fails once.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <allocator_counter.h>
#include <test.h>
#include "../include/csv.h"
#include "allocation_unit_tests.h"
#include "files.h"

/**
 * The fields of the large record: more than twice the room for the first ones, so that
 * the fields and the text both grow while it is read.
 */
#define LARGE_FIELD_COUNT 40

/**
 * The text of each field of the large record.
 */
#define LARGE_FIELD_TEXT "0123456789"

/**
 * The length of the large record: each field with the comma or the LF after it, which has
 * the place of its zero byte.
 */
#define LARGE_TEXT_LENGTH (LARGE_FIELD_COUNT * sizeof(LARGE_FIELD_TEXT))

/**
 * The length of the long field: longer than the room that a text gets before it is read.
 */
#define LONG_FIELD_LENGTH 5000

/**
 * The room for what is said about one job.
 */
#define MAX_NAME_LENGTH (ALLOCATOR_COUNTER_TEXT_SIZE + 80)

/**
 * A text of one record, whose fields all hold the same.
 */
struct fields {

  /**
   * The text. It may have no zero byte at its end.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * Its length.
   *
   * @var size_t length.
   */
  size_t length;

  /**
   * The text of each field.
   *
   * @var const char *field_text.
   */
  const char *field_text;

  /**
   * The number of fields.
   *
   * @var size_t field_count.
   */
  size_t field_count;
};

/**
 * One job that allocates.
 */
struct allocating_job {

  /**
   * The function that allocates.
   *
   * @var const char *subject.
   */
  const char *subject;

  /**
   * What the job is.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * Does the job, and frees everything. ALLOCATOR_JOB_FAILED says that memory was missing
   * and that the library reported it as its header says.
   *
   * @var allocator_job_function run.
   */
  allocator_job_function run;

  /**
   * Handed to it: its struct fields, or NULL.
   *
   * @var void *context.
   */
  void *context;

  /**
   * How often the job asks for memory.
   *
   * @var size_t call_count.
   */
  size_t call_count;
};

/**
 * Tell how a job ended whose work is done.
 *
 * @param int is_right
 *   1 when what the library gave is right; otherwise 0.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_DONE or ALLOCATOR_JOB_WRONG.
 */
static enum allocator_job_result find_result(int is_right) {
  return (is_right != 0) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_WRONG;
}

/**
 * Tell how a job ended that was refused.
 *
 * @param const char *reason
 *   The reason of the library.
 * @param size_t line_count
 *   The number of lines of the text. The memory can be missing on each of them.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_FAILED when the reason is that memory is missing, before the first line
 *   or on one of them; otherwise ALLOCATOR_JOB_WRONG.
 */
static enum allocator_job_result find_refusal(const char *reason, size_t line_count) {
  if (strcmp(reason, "there is no memory left") == 0) {
    return ALLOCATOR_JOB_FAILED;
  }
  for (size_t line_number = 1; line_number <= line_count; line_number++) {
    char expected_reason[CSV_REASON_SIZE];
    (void)snprintf(expected_reason, sizeof(expected_reason), "line %zu: there is no memory left for the record", line_number);
    if (strcmp(reason, expected_reason) == 0) {
      return ALLOCATOR_JOB_FAILED;
    }
  }
  return ALLOCATOR_JOB_WRONG;
}

/**
 * Tell whether a record has the fields that it should have.
 *
 * @param const struct csv_record *record
 *   The record.
 * @param const struct fields *fields
 *   Its text, and its fields.
 *
 * @return int
 *   1 when it has; otherwise 0.
 */
static int has_fields(const struct csv_record *record, const struct fields *fields) {
  if (record->field_count != fields->field_count) {
    return 0;
  }
  for (size_t i = 0; i < fields->field_count; i++) {
    if (strcmp(record->fields[i], fields->field_text) != 0) {
      return 0;
    }
  }
  return 1;
}

/**
 * Parse a text.
 *
 * @param void *context
 *   The text, a struct fields.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result parse_fields(void *context) {
  const struct fields *fields = context;
  char reason[CSV_REASON_SIZE];
  struct csv_record *record = csv_parse_record(fields->text, fields->length, NULL, reason);
  if (record == NULL) {
    return find_refusal(reason, 1);
  }
  int is_right = has_fields(record, fields);
  csv_record_destroy(record);
  return find_result(is_right);
}

/**
 * Write the text of the large record.
 *
 * @param char *text
 *   Receives the text, LARGE_TEXT_LENGTH bytes without a zero byte.
 */
static void write_large_text(char *text) {
  for (size_t i = 0; i < LARGE_FIELD_COUNT; i++) {
    memcpy(text + (i * sizeof(LARGE_FIELD_TEXT)), LARGE_FIELD_TEXT ",", sizeof(LARGE_FIELD_TEXT));
  }

  // The last field has the LF in place of a comma.
  text[LARGE_TEXT_LENGTH - 1] = '\n';
}

/**
 * Read the one record of a file.
 *
 * @param struct csv_reader *reader
 *   The reader, at the start of the file.
 * @param const struct fields *fields
 *   The text of the file, and its fields.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result read_record(struct csv_reader *reader, const struct fields *fields) {
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  if (status == CSV_RECORD) {
    int is_right = has_fields(record, fields);
    return find_result(is_right);
  }

  // The reader says why, and a later call gives the same answer.
  enum csv_status later_status = csv_read_record(reader, &record);
  if (status != CSV_FAILURE || later_status != CSV_FAILURE) {
    return ALLOCATOR_JOB_WRONG;
  }
  const char *error = csv_reader_error(reader);
  return find_refusal(error, 1);
}

/**
 * Write a text to a file, and read it.
 *
 * @param void *context
 *   The text, a struct fields.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result read_file(void *context) {
  const struct fields *fields = context;
  FILE *stream = unit_test_open_text(fields->text, fields->length);
  if (stream == NULL) {
    return ALLOCATOR_JOB_WRONG;
  }
  enum allocator_job_result result = ALLOCATOR_JOB_FAILED;
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  if (reader != NULL) {
    result = read_record(reader, fields);
  }
  csv_reader_destroy(reader);
  fclose(stream);
  return result;
}

/**
 * Count a row of a table.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The number of rows, a size_t.
 * @param char reason[CSV_REASON_SIZE]
 *   The reason, unused.
 *
 * @return int
 *   0 always.
 */
static int count_row(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)row;
  (void)reason;
  size_t *row_count = context;
  (*row_count)++;
  return 0;
}

/**
 * Read a table of one row, and count its rows.
 *
 * @param void *context
 *   Unused.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result read_small_table(void *context) {
  (void)context;
  FILE *stream = open_text("city,country\nQuito,Ecuador\n");
  if (stream == NULL) {
    return ALLOCATOR_JOB_WRONG;
  }
  const char *columns[] = {"city", "country"};
  size_t row_count = 0;
  const struct csv_table table = {.columns = columns, .column_count = 2, .visit_row = count_row, .context = &row_count};
  char reason[CSV_REASON_SIZE] = "nothing was written";
  int status = csv_read_table(stream, &table, reason);
  fclose(stream);
  if (status != 0) {
    return find_refusal(reason, 2);
  }
  return find_result(row_count == 1);
}

/**
 * Do a job with too little memory in every way.
 *
 * @param const struct allocating_job *job
 *   The job.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_job(const struct allocating_job *job) {
  struct allocator_counter *counter = allocator_counter_of_program();
  const struct allocator_counter_job counted_job = {.run = job->run, .context = job->context, .request_count = job->call_count};
  char text[ALLOCATOR_COUNTER_TEXT_SIZE];
  int is_right = allocator_counter_fail_both_ways(counter, &counted_job, text, sizeof(text));
  char name[MAX_NAME_LENGTH];
  (void)snprintf(name, sizeof(name), "%s: %s", job->name, text); // The room is enough for both.
  return unit_test_report(job->subject, is_right, name);
}

/**
 * Let the memory be missing on the second line of a record. The reason names this line, and not
 * the one where the record starts.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_line_of_missing_memory(void) {
  FILE *stream = open_text("\"\nb\"\n");
  if (stream == NULL) {
    return unit_test_report("csv_read_record()", 0, "a temporary file can't be made");
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, 0);

  // The first request is for the text, on line 1. The second one is for the fields, behind the
  // closing quote.
  struct allocator_counter *counter = allocator_counter_of_program();
  allocator_counter_fail_once(counter, 2);
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  allocator_counter_fail_once(counter, 0);
  int failures = unit_test_report("csv_read_record()", status == CSV_FAILURE, "memory is missing on the second line of a record");
  const char *error = csv_reader_error(reader);
  failures += unit_test_text("the reason when memory is missing on the second line of a record", error, "line 2: there is no memory left for the record");
  csv_reader_destroy(reader);
  fclose(stream);
  return failures;
}

/** {@inheritdoc} */
int run_allocation_unit_tests(void) {
  char large_text[LARGE_TEXT_LENGTH];
  write_large_text(large_text);
  char long_field[LONG_FIELD_LENGTH + 1];
  memset(long_field, 'x', LONG_FIELD_LENGTH);
  long_field[LONG_FIELD_LENGTH] = '\0';
  struct fields no_fields = {"", 0, "", 0};
  struct fields two_fields = {"a,a\n", 4, "a", 2};

  // A reader takes the room for these fields before the one for their text.
  struct fields empty_fields = {",\n", 2, "", 2};

  // This field ends with the text, and not with a line break.
  struct fields last_field = {"\"\"", 2, "", 1};

  // This record needs all the room that is taken: one byte more than its text.
  struct fields full_fields = {",", 1, "", 2};
  struct fields long_fields = {long_field, LONG_FIELD_LENGTH, long_field, 1};
  struct fields large_fields = {large_text, sizeof(large_text), LARGE_FIELD_TEXT, LARGE_FIELD_COUNT};

  // A record takes three blocks: its text, its fields and their lengths. Each begins with
  // room for 16. The large one lets the fields and their lengths grow twice.
  // A reader lets the text grow five times too. csv_parse_record() knows its length, so
  // only the long field grows there, and once.
  const struct allocating_job jobs[] = {
    {"csv_parse_record()", "an empty text", parse_fields, &no_fields, 2},
    {"csv_parse_record()", "two fields", parse_fields, &two_fields, 4},
    {"csv_parse_record()", "an empty field first", parse_fields, &empty_fields, 4},
    {"csv_parse_record()", "an empty field without a line break", parse_fields, &last_field, 4},
    {"csv_parse_record()", "two empty fields without a line break", parse_fields, &full_fields, 4},
    {"csv_parse_record()", "a large record", parse_fields, &large_fields, 8},
    {"csv_parse_record()", "a field of 5000 bytes", parse_fields, &long_fields, 5},
    {"csv_read_record()", "an empty field first", read_file, &empty_fields, 5},
    {"csv_read_record()", "a large record", read_file, &large_fields, 14},
    {"csv_read_table()", "one row", read_small_table, NULL, 5},
  };
  int failures = check_line_of_missing_memory();
  for (size_t i = 0; i < sizeof(jobs) / sizeof(jobs[0]); i++) {
    failures += check_job(&jobs[i]);
  }
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
