/**
 * @file allocation_unit_tests.c
 * @brief The tests of missing memory: each allocation of each job fails once.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/csv.h"
#include "allocation_unit_tests.h"

/**
 * The cells of the large record: more than twice the room for the first ones,
 * so that the cells and the text both grow while it is read.
 */
#define LARGE_FIELD_COUNT 40

/**
 * The text of each cell of the large record.
 */
#define LARGE_FIELD_TEXT "0123456789"

/**
 * The room for the text of the large record: each cell with the comma or the LF
 * after it, and a zero byte.
 */
#define LARGE_TEXT_SIZE ((LARGE_FIELD_COUNT * sizeof(LARGE_FIELD_TEXT)) + 1)

/**
 * The room for what is said about one job.
 */
#define MAX_NAME_LENGTH 128

/**
 * How a job can end.
 */
enum job_result {
  JOB_DONE,
  JOB_REFUSED,
  JOB_WRONG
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
   * Does the job, and frees everything. JOB_REFUSED says that memory was missing
   * and that the library reported it as its header says.
   *
   * @var enum job_result (*run)(void).
   */
  enum job_result (*run)(void);

  /**
   * How often the job asks for memory.
   *
   * @var size_t call_count.
   */
  size_t call_count;
};

/**
 * Tell how a job ended that was refused.
 *
 * @param const char *reason
 *   The reason of the library.
 *
 * @return enum job_result
 *   JOB_REFUSED when the reason names the missing memory; otherwise JOB_WRONG.
 */
static enum job_result find_refusal(const char *reason) {
  const char *missing_memory = strstr(reason, "there is no memory left");
  return (missing_memory != NULL) ? JOB_REFUSED : JOB_WRONG;
}

/**
 * Parse a short text, and compare its cells with the right ones.
 *
 * @param const char *text
 *   The text.
 * @param const char *const *expected_fields
 *   The right cells, field_count of them.
 * @param size_t field_count
 *   The number of cells.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result parse_text(const char *text, const char *const *expected_fields, size_t field_count) {
  size_t length = strlen(text);
  char reason[CSV_REASON_SIZE];
  struct csv_record *record = csv_parse_record(text, length, NULL, reason);
  if (record == NULL) {
    return find_refusal(reason);
  }
  enum job_result result = (record->field_count == field_count) ? JOB_DONE : JOB_WRONG;
  for (size_t i = 0; i < field_count && result == JOB_DONE; i++) {
    if (strcmp(record->fields[i], expected_fields[i]) != 0) {
      result = JOB_WRONG;
    }
  }
  csv_record_destroy(record);
  return result;
}

/**
 * Parse two cells.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result parse_two_cells(void) {
  const char *expected_fields[] = {"a", "b"};
  return parse_text("a,b\n", expected_fields, 2);
}

/**
 * Parse a record whose first cell is empty: there, the room for the cells grows
 * before the one for the text.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result parse_empty_cell(void) {
  const char *expected_fields[] = {"", ""};
  return parse_text(",\n", expected_fields, 2);
}

/**
 * Parse a cell that ends with the text, and not with a line break.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result parse_last_cell(void) {
  const char *expected_fields[] = {""};
  return parse_text("\"\"", expected_fields, 1);
}

/**
 * Write the text of the large record.
 *
 * @param char *text
 *   Receives the text. It has room for LARGE_TEXT_SIZE bytes.
 */
static void write_large_text(char *text) {
  size_t length = 0;
  for (size_t i = 0; i < LARGE_FIELD_COUNT; i++) {
    memcpy(text + length, LARGE_FIELD_TEXT ",", sizeof(LARGE_FIELD_TEXT));
    length += sizeof(LARGE_FIELD_TEXT);
  }
  // The last cell has the LF in place of a comma.
  text[length - 1] = '\n';
  text[length] = '\0';
}

/**
 * Tell whether a record is the large one.
 *
 * @param const struct csv_record *record
 *   The record.
 *
 * @return int
 *   1 when it is; otherwise 0.
 */
static int is_large_record(const struct csv_record *record) {
  if (record->field_count != LARGE_FIELD_COUNT) {
    return 0;
  }
  for (size_t i = 0; i < record->field_count; i++) {
    if (strcmp(record->fields[i], LARGE_FIELD_TEXT) != 0) {
      return 0;
    }
  }
  return 1;
}

/**
 * Parse the large record.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result parse_large_record(void) {
  char text[LARGE_TEXT_SIZE];
  write_large_text(text);
  size_t length = strlen(text);
  char reason[CSV_REASON_SIZE];
  struct csv_record *record = csv_parse_record(text, length, NULL, reason);
  if (record == NULL) {
    return find_refusal(reason);
  }
  enum job_result result = is_large_record(record) ? JOB_DONE : JOB_WRONG;
  csv_record_destroy(record);
  return result;
}

/**
 * Read the large record from an open file.
 *
 * @param FILE *stream
 *   The file, at its start.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result read_large_record(FILE *stream) {
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  if (reader == NULL) {
    return JOB_REFUSED;
  }
  enum job_result result = JOB_WRONG;
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  if (status == CSV_RECORD) {
    result = is_large_record(record) ? JOB_DONE : JOB_WRONG;
  } else {
    // The reader says why, and a later call gives the same answer.
    enum csv_status later_status = csv_read_record(reader, &record);
    const char *error = csv_reader_error(reader);
    int is_reason_right = (strcmp(error, "line 1: there is no memory left for the record") == 0);
    if (status == CSV_FAILURE && later_status == CSV_FAILURE && is_reason_right != 0) {
      result = JOB_REFUSED;
    }
  }
  csv_reader_destroy(reader);
  return result;
}

/**
 * Write the large record to a file, and read it.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result read_large_file(void) {
  char text[LARGE_TEXT_SIZE];
  write_large_text(text);
  FILE *stream = unit_test_open_text(text, LARGE_TEXT_SIZE - 1);
  if (stream == NULL) {
    return JOB_WRONG;
  }
  enum job_result result = read_large_record(stream);
  fclose(stream);
  return result;
}

/**
 * What a counting visitor keeps about the rows it saw.
 */
struct counting_context {

  /**
   * The number of rows given to the visitor.
   *
   * @var size_t row_count.
   */
  size_t row_count;
};

/**
 * Count one row of a table.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   A pointer to the counting context.
 * @param char *reason
 *   The reason, unused.
 *
 * @return int
 *   0 always.
 */
static int counting_row(const struct csv_record *row, void *context, char *reason) {
  (void)row;
  (void)reason;
  struct counting_context *counting = context;
  counting->row_count++;
  return 0;
}

/**
 * Read a table of one row, and count its rows.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result read_table_job(void) {
  FILE *stream = unit_test_open_text("city,country\nQuito,Ecuador\n", 27);
  if (stream == NULL) {
    return JOB_WRONG;
  }
  const char *columns[] = {"city", "country"};
  struct counting_context counting;
  counting.row_count = 0;
  const struct csv_table table = {.columns = columns, .column_count = 2, .visit_row = counting_row, .context = &counting};
  char reason[CSV_REASON_SIZE] = "nothing was written";
  int status = csv_read_table(stream, &table, reason);
  fclose(stream);
  if (status != 0) {
    return find_refusal(reason);
  }
  return (counting.row_count == 1) ? JOB_DONE : JOB_WRONG;
}

/**
 * Do one job with enough memory, and then with each of its allocations failing.
 *
 * @param const struct allocating_job *job
 *   The job.
 * @param struct allocator_counter *counter
 *   The counter that is set as the allocator. It has no block now.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_job(const struct allocating_job *job, struct allocator_counter *counter) {
  size_t earlier_call_count = allocator_counter_calls(counter);
  enum job_result result = job->run();
  size_t call_count = allocator_counter_calls(counter) - earlier_call_count;
  int is_as_expected = result == JOB_DONE && call_count == job->call_count;
  for (size_t i = 1; i <= call_count; i++) {
    allocator_counter_fail_once(counter, i);
    enum job_result result_of_one = job->run();
    allocator_counter_fail_from(counter, i);
    enum job_result result_of_all = job->run();
    allocator_counter_fail_none(counter);
    size_t block_count = allocator_counter_blocks(counter);
    if (result_of_one != JOB_REFUSED || result_of_all != JOB_REFUSED || block_count != 0) {
      printf("  Allocation %zu fails: results %d and %d, and %zu blocks are left.\n", i, (int)result_of_one, (int)result_of_all, block_count);
      is_as_expected = 0;
    }
  }
  char name[MAX_NAME_LENGTH];
  snprintf(name, sizeof(name), "%s, %zu allocations of %zu, and each one failed in turn", job->name, call_count, job->call_count);
  return unit_test_report(job->subject, is_as_expected, name);
}

/** {@inheritdoc} */
int run_allocation_unit_tests(struct allocator_counter *counter) {
  // A record takes three blocks: its text, its cells and their lengths. Each begins with
  // room for 16. The large one lets the text grow five times, and the others twice.
  const struct allocating_job jobs[] = {
    {"csv_parse_record()", "two cells", parse_two_cells, 4},
    {"csv_parse_record()", "an empty cell first", parse_empty_cell, 4},
    {"csv_parse_record()", "an empty cell without a line break", parse_last_cell, 4},
    {"csv_parse_record()", "a large record", parse_large_record, 13},
    {"csv_read_record()", "a large record", read_large_file, 14},
    {"csv_read_table()", "one row", read_table_job, 5}
  };
  int failures = 0;
  for (size_t i = 0; i < sizeof(jobs) / sizeof(jobs[0]); i++) {
    failures += check_job(&jobs[i], counter);
  }
  if (failures > 0) {
    printf("%d checks without memory failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
