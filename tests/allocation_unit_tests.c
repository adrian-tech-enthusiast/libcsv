/**
 * @file allocation_unit_tests.c
 * @brief The tests of missing memory: each allocation of each job fails once.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/csv.h"
#include "allocation_unit_tests.h"
#include "files.h"
#include "test_memory.h"

/**
 * The cells of the large record: more than twice the room for the first ones, so that
 * the cells and the text both grow while it is read.
 */
#define LARGE_FIELD_COUNT 40

/**
 * The text of each cell of the large record.
 */
#define LARGE_FIELD_TEXT "0123456789"

/**
 * The length of the large record: each cell with the comma or the LF after it, which has
 * the place of its zero byte.
 */
#define LARGE_TEXT_LENGTH (LARGE_FIELD_COUNT * sizeof(LARGE_FIELD_TEXT))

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
 * Tell how a job ended whose work is done.
 *
 * @param int is_right
 *   1 when what the library gave is right; otherwise 0.
 *
 * @return enum job_result
 *   JOB_DONE or JOB_WRONG.
 */
static enum job_result find_result(int is_right) {
  return (is_right != 0) ? JOB_DONE : JOB_WRONG;
}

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
 * Tell whether each cell of a record holds one text.
 *
 * @param const struct csv_record *record
 *   The record.
 * @param const char *text
 *   The text.
 * @param size_t field_count
 *   The number of cells that the record has to have.
 *
 * @return int
 *   1 when the record is right; otherwise 0.
 */
static int has_cells(const struct csv_record *record, const char *text, size_t field_count) {
  if (record->field_count != field_count) {
    return 0;
  }
  for (size_t i = 0; i < field_count; i++) {
    if (strcmp(record->fields[i], text) != 0) {
      return 0;
    }
  }
  return 1;
}

/**
 * Parse a record whose cells all hold one text.
 *
 * @param const char *text
 *   The text of the record.
 * @param size_t length
 *   Its length.
 * @param const char *field_text
 *   The text of each cell.
 * @param size_t field_count
 *   The number of cells.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result parse_cells(const char *text, size_t length, const char *field_text, size_t field_count) {
  char reason[CSV_REASON_SIZE];
  struct csv_record *record = csv_parse_record(text, length, NULL, reason);
  if (record == NULL) {
    return find_refusal(reason);
  }
  int is_right = has_cells(record, field_text, field_count);
  csv_record_destroy(record);
  return find_result(is_right);
}

/**
 * Parse two cells.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result parse_two_cells(void) {
  return parse_cells("a,a\n", 4, "a", 2);
}

/**
 * Parse a record whose first cell is empty: there, the room for the cells grows
 * before the one for the text.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result parse_empty_cell(void) {
  return parse_cells(",\n", 2, "", 2);
}

/**
 * Parse a cell that ends with the text, and not with a line break.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result parse_last_cell(void) {
  return parse_cells("\"\"", 2, "", 1);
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
  // The last cell has the LF in place of a comma.
  text[LARGE_TEXT_LENGTH - 1] = '\n';
}

/**
 * Parse the large record.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result parse_large_record(void) {
  char text[LARGE_TEXT_LENGTH];
  write_large_text(text);
  return parse_cells(text, sizeof(text), LARGE_FIELD_TEXT, LARGE_FIELD_COUNT);
}

/**
 * Read the large record.
 *
 * @param struct csv_reader *reader
 *   The reader, at the start of the file.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result read_large_record(struct csv_reader *reader) {
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  if (status == CSV_RECORD) {
    int is_right = has_cells(record, LARGE_FIELD_TEXT, LARGE_FIELD_COUNT);
    return find_result(is_right);
  }
  // The reader says why, and a later call gives the same answer.
  enum csv_status later_status = csv_read_record(reader, &record);
  if (status != CSV_FAILURE || later_status != CSV_FAILURE) {
    return JOB_WRONG;
  }
  const char *error = csv_reader_error(reader);
  return find_refusal(error);
}

/**
 * Write the large record to a file, and read it.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result read_large_file(void) {
  char text[LARGE_TEXT_LENGTH];
  write_large_text(text);
  FILE *stream = unit_test_open_text(text, sizeof(text));
  if (stream == NULL) {
    return JOB_WRONG;
  }
  enum job_result result = JOB_REFUSED;
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  if (reader != NULL) {
    result = read_large_record(reader);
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
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result read_small_table(void) {
  FILE *stream = open_text("city,country\nQuito,Ecuador\n");
  if (stream == NULL) {
    return JOB_WRONG;
  }
  const char *columns[] = {"city", "country"};
  size_t row_count = 0;
  const struct csv_table table = {.columns = columns, .column_count = 2, .visit_row = count_row, .context = &row_count};
  char reason[CSV_REASON_SIZE] = "nothing was written";
  int status = csv_read_table(stream, &table, reason);
  fclose(stream);
  if (status != 0) {
    return find_refusal(reason);
  }
  return find_result(row_count == 1);
}

/**
 * Do a job twice without one of its allocations: once it alone fails, and once each one
 * after it fails too.
 *
 * @param const struct allocating_job *job
 *   The job.
 * @param size_t number
 *   Which allocation fails, from 1.
 *
 * @return int
 *   1 when the job is refused both times, and no block is left; otherwise 0.
 */
static int is_refused_without(const struct allocating_job *job, size_t number) {
  struct allocator_counter *counter = test_memory_counter();
  allocator_counter_fail_once(counter, number);
  enum job_result result_of_one = job->run();
  allocator_counter_fail_from(counter, number);
  enum job_result result_of_all = job->run();
  allocator_counter_fail_none(counter);
  size_t block_count = allocator_counter_blocks(counter);
  if (result_of_one == JOB_REFUSED && result_of_all == JOB_REFUSED && block_count == 0) {
    return 1;
  }
  printf("  Allocation %zu fails: results %d and %d, and %zu blocks are left.\n", number, (int)result_of_one, (int)result_of_all, block_count);
  return 0;
}

/**
 * Do one job with enough memory, and then with each of its allocations failing.
 *
 * @param const struct allocating_job *job
 *   The job.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_job(const struct allocating_job *job) {
  const struct allocator_counter *counter = test_memory_counter();
  size_t earlier_call_count = allocator_counter_calls(counter);
  enum job_result result = job->run();
  size_t call_count = allocator_counter_calls(counter) - earlier_call_count;
  size_t refused_count = 0;
  for (size_t i = 1; i <= call_count; i++) {
    refused_count += (size_t)is_refused_without(job, i);
  }
  char name[MAX_NAME_LENGTH];
  (void)snprintf(name, sizeof(name), "%s, %zu allocations of %zu, and each one failed in turn", job->name, call_count, job->call_count);
  int is_as_expected = result == JOB_DONE && call_count == job->call_count && refused_count == call_count;
  return unit_test_report(job->subject, is_as_expected, name);
}

/** {@inheritdoc} */
int run_allocation_unit_tests(void) {
  // A record takes three blocks: its text, its cells and their lengths. Each begins with
  // room for 16. The large one lets the text grow five times, and the others twice.
  static const struct allocating_job jobs[] = {
    {"csv_parse_record()", "two cells", parse_two_cells, 4},
    {"csv_parse_record()", "an empty cell first", parse_empty_cell, 4},
    {"csv_parse_record()", "an empty cell without a line break", parse_last_cell, 4},
    {"csv_parse_record()", "a large record", parse_large_record, 13},
    {"csv_read_record()", "a large record", read_large_file, 14},
    {"csv_read_table()", "one row", read_small_table, 5},
  };
  int failures = 0;
  for (size_t i = 0; i < sizeof(jobs) / sizeof(jobs[0]); i++) {
    failures += check_job(&jobs[i]);
  }
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
