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
 * The length of the long cell: longer than the room that a text gets before it is read.
 */
#define LONG_CELL_LENGTH 5000

/**
 * The room for what is said about one job.
 */
#define MAX_NAME_LENGTH 160

/**
 * A text of one record, whose cells all hold the same.
 */
struct cells {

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
   * The text of each cell.
   *
   * @var const char *field_text.
   */
  const char *field_text;

  /**
   * The number of cells.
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
   * Handed to it: its struct cells, or NULL.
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
 * Tell whether a record has the cells that it should have.
 *
 * @param const struct csv_record *record
 *   The record.
 * @param const struct cells *cells
 *   Its text, and its cells.
 *
 * @return int
 *   1 when it has; otherwise 0.
 */
static int has_cells(const struct csv_record *record, const struct cells *cells) {
  if (record->field_count != cells->field_count) {
    return 0;
  }
  for (size_t i = 0; i < cells->field_count; i++) {
    if (strcmp(record->fields[i], cells->field_text) != 0) {
      return 0;
    }
  }
  return 1;
}

/**
 * Parse a text.
 *
 * @param void *context
 *   The text, a struct cells.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result parse_cells(void *context) {
  const struct cells *cells = context;
  char reason[CSV_REASON_SIZE];
  struct csv_record *record = csv_parse_record(cells->text, cells->length, NULL, reason);
  if (record == NULL) {
    return find_refusal(reason, 1);
  }
  int is_right = has_cells(record, cells);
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
  // The last cell has the LF in place of a comma.
  text[LARGE_TEXT_LENGTH - 1] = '\n';
}

/**
 * Read the one record of a file.
 *
 * @param struct csv_reader *reader
 *   The reader, at the start of the file.
 * @param const struct cells *cells
 *   The text of the file, and its cells.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result read_record(struct csv_reader *reader, const struct cells *cells) {
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  if (status == CSV_RECORD) {
    int is_right = has_cells(record, cells);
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
 *   The text, a struct cells.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result read_file(void *context) {
  const struct cells *cells = context;
  FILE *stream = unit_test_open_text(cells->text, cells->length);
  if (stream == NULL) {
    return ALLOCATOR_JOB_WRONG;
  }
  enum allocator_job_result result = ALLOCATOR_JOB_FAILED;
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  if (reader != NULL) {
    result = read_record(reader, cells);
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
 * Do a job with enough memory, and count how often it asks for some.
 *
 * @param const struct allocating_job *job
 *   The job.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_requests(const struct allocating_job *job) {
  const struct allocator_counter *counter = allocator_counter_of_program();
  size_t earlier_call_count = allocator_counter_calls(counter);
  enum allocator_job_result result = job->run(job->context);
  size_t call_count = allocator_counter_calls(counter) - earlier_call_count;
  char name[MAX_NAME_LENGTH];
  (void)snprintf(name, sizeof(name), "%s, with %zu requests for memory (%zu)", job->name, job->call_count, call_count);
  return unit_test_report(job->subject, result == ALLOCATOR_JOB_DONE && call_count == job->call_count, name);
}

/**
 * Do a job again and again, and let one of its requests fail each time.
 *
 * @param const struct allocating_job *job
 *   The job.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_each_failure(const struct allocating_job *job) {
  struct allocator_counter *counter = allocator_counter_of_program();
  struct allocator_counter_report report = allocator_counter_fail_each(counter, job->run, job->context, job->call_count + 1);
  char name[MAX_NAME_LENGTH];
  (void)snprintf(name, sizeof(name), "%s, and each request fails alone (%zu wrong, the first is %zu)", job->name, report.wrong_count, report.first_wrong);
  return unit_test_report(job->subject, report.wrong_count == 0 && report.failed_count == job->call_count, name);
}

/**
 * Do a job again and again, and let one of its requests and all later ones fail.
 *
 * @param const struct allocating_job *job
 *   The job.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_no_memory_from(const struct allocating_job *job) {
  struct allocator_counter *counter = allocator_counter_of_program();
  int wrong_count = 0;
  for (size_t request = 1; request <= job->call_count; request++) {
    allocator_counter_fail_from(counter, request);
    enum allocator_job_result result = job->run(job->context);
    allocator_counter_fail_none(counter);
    size_t block_count = allocator_counter_blocks(counter);
    if (result != ALLOCATOR_JOB_FAILED || block_count != 0) {
      printf("  Without memory from request %zu on: result %d, and %zu blocks are left.\n", request, (int)result, block_count);
      wrong_count++;
    }
  }
  char name[MAX_NAME_LENGTH];
  (void)snprintf(name, sizeof(name), "%s, and each request fails with all after it (%d wrong)", job->name, wrong_count);
  return unit_test_report(job->subject, wrong_count == 0, name);
}

/**
 * Do a job with enough memory, and with too little in every way.
 *
 * @param const struct allocating_job *job
 *   The job.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_job(const struct allocating_job *job) {
  int failures = check_requests(job);
  failures += check_each_failure(job);
  failures += check_no_memory_from(job);
  return failures;
}

/** {@inheritdoc} */
int run_allocation_unit_tests(void) {
  char large_text[LARGE_TEXT_LENGTH];
  write_large_text(large_text);
  char long_cell[LONG_CELL_LENGTH + 1];
  memset(long_cell, 'x', LONG_CELL_LENGTH);
  long_cell[LONG_CELL_LENGTH] = '\0';
  struct cells no_cells = {"", 0, "", 0};
  struct cells two_cells = {"a,a\n", 4, "a", 2};
  // A reader takes the room for these cells before the one for their text.
  struct cells empty_cells = {",\n", 2, "", 2};
  // This cell ends with the text, and not with a line break.
  struct cells last_cell = {"\"\"", 2, "", 1};
  // This record needs all the room that is taken: one byte more than its text.
  struct cells full_cells = {",", 1, "", 2};
  struct cells long_cells = {long_cell, LONG_CELL_LENGTH, long_cell, 1};
  struct cells large_cells = {large_text, sizeof(large_text), LARGE_FIELD_TEXT, LARGE_FIELD_COUNT};
  // A record takes three blocks: its text, its cells and their lengths. Each begins with
  // room for 16. The large one lets the cells and their lengths grow twice.
  // A reader lets the text grow five times too. csv_parse_record() knows its length, so
  // only the long cell grows there, and once.
  const struct allocating_job jobs[] = {
    {"csv_parse_record()", "an empty text", parse_cells, &no_cells, 2},
    {"csv_parse_record()", "two cells", parse_cells, &two_cells, 4},
    {"csv_parse_record()", "an empty cell first", parse_cells, &empty_cells, 4},
    {"csv_parse_record()", "an empty cell without a line break", parse_cells, &last_cell, 4},
    {"csv_parse_record()", "two empty cells without a line break", parse_cells, &full_cells, 4},
    {"csv_parse_record()", "a large record", parse_cells, &large_cells, 8},
    {"csv_parse_record()", "a cell of 5000 bytes", parse_cells, &long_cells, 5},
    {"csv_read_record()", "an empty cell first", read_file, &empty_cells, 5},
    {"csv_read_record()", "a large record", read_file, &large_cells, 14},
    {"csv_read_table()", "one row", read_small_table, NULL, 5},
  };
  int failures = 0;
  for (size_t i = 0; i < sizeof(jobs) / sizeof(jobs[0]); i++) {
    failures += check_job(&jobs[i]);
  }
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
