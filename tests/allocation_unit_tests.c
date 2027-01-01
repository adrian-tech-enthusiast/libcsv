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

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <allocator_counter.h>
#include <allocator_counter_failures.h>
#include <test.h>
#include <test_files.h>
#include "../include/csv.h"
#include "allocation_unit_tests.h"
#include "files.h"
#include "reading.h"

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
 * More requests than any job here makes.
 */
#define MOST_ROUNDS 100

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
 * @param bool is_right
 *   True when what the library gave is right.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_DONE or ALLOCATOR_JOB_WRONG.
 */
static enum allocator_job_result find_result(bool is_right) {
  return is_right ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_WRONG;
}

/**
 * Tell how a job ended that was refused.
 *
 * @param const struct csv_error *error
 *   The error of the library.
 * @param size_t line_count
 *   The number of lines of the text. The memory can be missing on each of them.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_FAILED when the error says that memory is missing, before the first line
 *   or on one of them; otherwise ALLOCATOR_JOB_WRONG.
 */
static enum allocator_job_result find_refusal(const struct csv_error *error, size_t line_count) {
  const char *expected_reason = (error->line == 0) ? "there is no memory left" : "there is no memory left for the record";
  bool is_right = error->status == CSV_NO_MEMORY && error->line <= line_count && strcmp(error->reason, expected_reason) == 0;
  return is_right ? ALLOCATOR_JOB_FAILED : ALLOCATOR_JOB_WRONG;
}

/**
 * Tell whether a record has the fields that it should have.
 *
 * @param const struct csv_record *record
 *   The record.
 * @param const struct fields *fields
 *   Its text, and its fields.
 *
 * @return bool
 *   True when it has.
 */
static bool has_fields(const struct csv_record *record, const struct fields *fields) {
  if (record->field_count != fields->field_count) {
    return false;
  }
  for (size_t i = 0; i < fields->field_count; i++) {
    if (strcmp(record->fields[i], fields->field_text) != 0) {
      return false;
    }
  }
  return true;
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
  struct csv_record *record = NULL;
  struct csv_error error;
  enum csv_status status = csv_parse_record(fields->text, fields->length, NULL, &record, &error);
  if (status != CSV_OK) {
    return find_refusal(&error, 1);
  }
  bool is_right = has_fields(record, fields);
  csv_record_destroy(&record);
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
  struct csv_error error;
  enum csv_record_status status = csv_read_record(reader, &record, &error);
  if (status == CSV_RECORD) {
    bool is_right = has_fields(record, fields);
    return find_result(is_right);
  }

  // The reader says why, and a later call gives the same answer.
  struct csv_error later_error;
  enum csv_record_status later_status = csv_read_record(reader, &record, &later_error);
  if (status != CSV_RECORD_FAILED || later_status != CSV_RECORD_FAILED || !is_same_error(&error, &later_error)) {
    return ALLOCATOR_JOB_WRONG;
  }
  return find_refusal(&error, 1);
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
  FILE *stream = unit_test_open_bytes(fields->text, fields->length);
  if (stream == NULL) {
    return ALLOCATOR_JOB_WRONG;
  }
  struct csv_error error;
  struct csv_reader *reader = csv_reader_create(stream, NULL, CSV_NO_LIMIT, &error);
  enum allocator_job_result result = (reader == NULL) ? find_refusal(&error, 0) : read_record(reader, fields);
  csv_reader_destroy(&reader);
  fclose(stream);
  return result;
}

/**
 * Count a row of a table.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param struct csv_error *error
 *   The error, unused.
 * @param void *context
 *   The number of rows, a size_t.
 *
 * @return enum csv_status
 *   CSV_OK always.
 */
static enum csv_status count_row(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)row;
  (void)error;
  size_t *row_count = context;
  (*row_count)++;
  return CSV_OK;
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
  struct csv_error error = {.reason = "nothing was written"};
  enum csv_status status = csv_read_table(stream, &table, &error);
  fclose(stream);
  if (status != CSV_OK) {
    return find_refusal(&error, 2);
  }
  return find_result(row_count == 1);
}

/**
 * Do a job with too little memory in every way.
 *
 * @param const struct allocating_job *job
 *   The job.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_job(const struct allocating_job *job) {
  struct allocator_counter *counter = allocator_counter_of_program();
  const struct allocator_counter_job counted_job = {.run = job->run, .context = job->context, .request_count = job->call_count, .most_rounds = MOST_ROUNDS};
  struct allocator_counter_result result = allocator_counter_fail_both_ways(counter, &counted_job);
  char name[MAX_NAME_LENGTH];
  (void)snprintf(name, sizeof(name), "%s: %s", job->name, result.text); // The room is enough for both.
  return unit_test_report(job->subject, name, result.is_right);
}

/**
 * Let the memory be missing on the second line of a record. The reason names this line, and not
 * the one where the record starts.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_line_of_missing_memory(void) {
  FILE *stream = open_text("\"\nb\"\n");
  if (stream == NULL) {
    return unit_test_report("csv_read_record()", "a temporary file can't be made", false);
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, CSV_NO_LIMIT, NULL);

  // The first request is for the text, on line 1. The second one is for the fields, behind the
  // closing quote.
  struct allocator_counter *counter = allocator_counter_of_program();
  allocator_counter_fail_once(counter, 2);
  const struct csv_record *record = NULL;
  struct csv_error error;
  enum csv_record_status status = csv_read_record(reader, &record, &error);
  allocator_counter_fail_none(counter);
  size_t failures = unit_test_report("csv_read_record()", "memory is missing on the second line of a record", status == CSV_RECORD_FAILED);
  char reason[CSV_ERROR_TEXT_SIZE];
  csv_error_text(&error, reason);
  failures += unit_test_text("the reason when memory is missing on the second line of a record", reason, "line 2: there is no memory left for the record");
  csv_reader_destroy(&reader);
  fclose(stream);
  return failures;
}

/** {@inheritdoc} */
size_t run_allocation_unit_tests(void) {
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
  size_t failures = check_line_of_missing_memory();
  for (size_t i = 0; i < sizeof(jobs) / sizeof(jobs[0]); i++) {
    failures += check_job(&jobs[i]);
  }
  return failures;
}
