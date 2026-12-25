#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/csv.h"
#include "read_table_unit_tests.h"
#include "text_cases.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "csv_read_table()"

/**
 * The names of a table with two columns.
 */
static const char *const city_columns[] = {"city", "country"};

/**
 * The names of a table with three columns.
 */
static const char *const city_note_columns[] = {"city", "country", "note"};

/**
 * The names of a table with one column.
 */
static const char *const name_columns[] = {"name"};

/**
 * What a collecting visitor keeps about the rows it saw.
 */
struct collected_rows {

  /**
   * The rows, as describe_record() writes them.
   *
   * @var struct description description.
   */
  struct description description;

  /**
   * The number of rows given to the visitor.
   *
   * @var size_t row_count.
   */
  size_t row_count;

  /**
   * The context that the last call gave, or NULL when no row was given.
   *
   * @var void *seen_context.
   */
  void *seen_context;
};

/**
 * One way a table can read.
 */
struct table_case {

  /**
   * What the table shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The text of the file.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * The expected names of the header, column_count of them.
   *
   * @var const char *const *columns.
   */
  const char *const *columns;

  /**
   * The number of expected names.
   *
   * @var size_t column_count.
   */
  size_t column_count;

  /**
   * The rows the visitor should see, as describe_record() writes them.
   *
   * @var const char *expected.
   */
  const char *expected;

  /**
   * The reason expected; empty when the table reads to its end.
   *
   * @var const char *error.
   */
  const char *error;

  /**
   * The return expected: 0 or 1.
   *
   * @var int expected_status.
   */
  int expected_status;
};

/**
 * The tables, and what a collecting visitor should see for each.
 */
static const struct table_case table_cases[] = {
  {"two rows", "city,country\nQuito,Ecuador\nLima,Peru\n", city_columns, 2, "2[Quito][Ecuador] 3[Lima][Peru]", "", 0},
  {"two rows, no line break at the end", "city,country\nQuito,Ecuador\nLima,Peru", city_columns, 2, "2[Quito][Ecuador] 3[Lima][Peru]", "", 0},
  {"a header only", "city,country\n", city_columns, 2, "", "", 0},
  {"a header only, no line break", "city,country", city_columns, 2, "", "", 0},
  {"an empty file", "", city_columns, 2, "", "line 1: the file has no header", 1},
  {"a byte-order mark alone", "\xEF\xBB\xBF", city_columns, 2, "", "line 1: the file has no header", 1},
  {"a byte-order mark before the header", "\xEF\xBB\xBF" "city,country\nQuito,Ecuador\n", city_columns, 2, "2[Quito][Ecuador]", "", 0},
  {"CRLF lines", "city,country\r\nQuito,Ecuador\r\n", city_columns, 2, "2[Quito][Ecuador]", "", 0},
  {"a quoted header cell", "\"city\",country\nQuito,Ecuador\n", city_columns, 2, "2[Quito][Ecuador]", "", 0},
  {"a quoted row cell", "city,country\n\"Quito, Ecuador\",Peru\n", city_columns, 2, "2[Quito, Ecuador][Peru]", "", 0},
  {"an empty cell in a row", "city,country\n,Peru\n", city_columns, 2, "2[][Peru]", "", 0},
  {"one column", "name\nAda\nGrace\n", name_columns, 1, "2[Ada] 3[Grace]", "", 0},
  {"a header cell that differs in case", "City,country\nQuito,Ecuador\n", city_columns, 2, "", "line 1: the header cell 1 is not the expected name", 1},
  {"the second header cell is wrong", "city,land\nQuito,Ecuador\n", city_columns, 2, "", "line 1: the header cell 2 is not the expected name", 1},
  {"an empty header line", "\nQuito,Ecuador\n", city_columns, 2, "", "line 1: the header has 0 cells, and 2 are expected", 1},
  {"a header with too many cells", "city,country,note\nQuito,Ecuador,high\n", city_columns, 2, "", "line 1: the header has 3 cells, and 2 are expected", 1},
  {"a row with too few cells", "city,country,note\nQuito,Ecuador\n", city_note_columns, 3, "", "line 2: it has 2 cells, and the header has 3", 1},
  {"a row with too many cells", "city,country\nQuito,Ecuador,extra\n", city_columns, 2, "", "line 2: it has 3 cells, and the header has 2", 1},
  {"an empty line as a row", "city,country\n\nQuito,Ecuador\n", city_columns, 2, "", "line 2: it has 0 cells, and the header has 2", 1},
  {"a wrong row after a good one", "city,country\nQuito,Ecuador\nLima,Peru,extra\nCusco,Peru\n", city_columns, 2, "2[Quito][Ecuador]", "line 3: it has 3 cells, and the header has 2", 1},
  {"a quote that never closes in a row", "city,country\n\"Quito,Ecuador\n", city_columns, 2, "", "line 2: the quote that opens here never closes", 1},
  {"a quote that never closes in the header", "\"city,country\n", city_columns, 2, "", "line 1: the quote that opens here never closes", 1}
};

/**
 * How many calls a refusing visitor has had.
 */
struct refusal_counter {

  /**
   * The number of calls.
   *
   * @var size_t call_count.
   */
  size_t call_count;
};

/**
 * Fill a reason buffer with a mark no expected reason holds, so that a
 * missing write is seen as a wrong reason and not as leftover text.
 *
 * @param char *reason
 *   The buffer, CSV_TABLE_REASON_SIZE bytes.
 */
static void fill_reason(char *reason) {
  for (size_t i = 0; i + 1 < CSV_TABLE_REASON_SIZE; i++) {
    reason[i] = '?';
  }
  reason[CSV_TABLE_REASON_SIZE - 1] = '\0';
}

/**
 * Keep one row, as describe_record() writes it.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param void *context
 *   A pointer to the collected rows.
 * @param char *reason
 *   The reason, unused.
 *
 * @return int
 *   0 always.
 */
static int collect_row(const struct csv_record *row, void *context, char *reason) {
  (void)reason;
  struct collected_rows *collected = context;
  collected->seen_context = context;
  collected->row_count++;
  describe_record(&collected->description, row);
  return 0;
}

/**
 * Take no row.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The context, unused.
 * @param char *reason
 *   The reason, unused.
 *
 * @return int
 *   0 always.
 */
static int ignore_row(const struct csv_record *row, void *context, char *reason) {
  (void)row;
  (void)context;
  (void)reason;
  return 0;
}

/**
 * Refuse the first row, with a reason.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   A pointer to the refusal counter.
 * @param char *reason
 *   Receives the reason.
 *
 * @return int
 *   1 always.
 */
static int refusing_row(const struct csv_record *row, void *context, char *reason) {
  (void)row;
  struct refusal_counter *counter = context;
  counter->call_count++;
  (void)snprintf(reason, CSV_TABLE_REASON_SIZE, "the visitor refuses this row");
  return 1;
}

/**
 * Refuse the first row, without writing a reason.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   A pointer to the refusal counter.
 * @param char *reason
 *   The reason, unused.
 *
 * @return int
 *   1 always.
 */
static int quiet_refusing_row(const struct csv_record *row, void *context, char *reason) {
  (void)row;
  (void)reason;
  struct refusal_counter *counter = context;
  counter->call_count++;
  return 1;
}

/**
 * Refuse the second row, with a reason.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   A pointer to the refusal counter.
 * @param char *reason
 *   Receives the reason when the second row is refused.
 *
 * @return int
 *   0 for the first row; 1 for the second.
 */
static int refusing_second_row(const struct csv_record *row, void *context, char *reason) {
  (void)row;
  struct refusal_counter *counter = context;
  counter->call_count++;
  if (counter->call_count != 2) {
    return 0;
  }
  (void)snprintf(reason, CSV_TABLE_REASON_SIZE, "the second row is refused");
  return 1;
}

/**
 * Write a reason and still accept the row, so that a later success
 * proves the reason is cleared.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The context, unused.
 * @param char *reason
 *   Receives a reason that must not survive.
 *
 * @return int
 *   0 always.
 */
static int writing_accepting_row(const struct csv_record *row, void *context, char *reason) {
  (void)row;
  (void)context;
  (void)snprintf(reason, CSV_TABLE_REASON_SIZE, "ignored");
  return 0;
}

/**
 * Tell whether every check of a table case is right.
 *
 * @param int is_status_right
 *   Whether the return is the one expected.
 * @param int is_reason_right
 *   Whether the reason is the one expected.
 * @param int is_rows_right
 *   Whether the rows seen are the ones expected.
 * @param int is_context_right
 *   Whether the context was given as it was passed.
 *
 * @return int
 *   1 when all four are right; otherwise 0.
 */
static int is_table_case_right(int is_status_right, int is_reason_right, int is_rows_right, int is_context_right) {
  return is_status_right && is_reason_right && is_rows_right && is_context_right;
}

/**
 * Read one table case with a collecting visitor.
 *
 * @param const struct table_case *table_case
 *   The case.
 *
 * @return int
 *   1 when the return, the reason and the rows seen are the ones
 *   expected; otherwise 0.
 */
static int reads_table(const struct table_case *table_case) {
  size_t length = strlen(table_case->text);
  FILE *stream = unit_test_open_text(table_case->text, length);
  if (stream == NULL) {
    printf("The text can't be opened.\n");
    return 0;
  }
  struct collected_rows collected;
  start_description(&collected.description);
  collected.row_count = 0;
  collected.seen_context = NULL;
  char reason[CSV_TABLE_REASON_SIZE];
  fill_reason(reason);
  int status = csv_read_table(stream, table_case->columns, table_case->column_count, collect_row, &collected, reason);
  fclose(stream);
  int is_status_right = (status == table_case->expected_status);
  int is_reason_right = (strcmp(reason, table_case->error) == 0);
  int is_rows_right = (strcmp(collected.description.text, table_case->expected) == 0);
  void *expected_context = NULL;
  if (collected.row_count > 0) {
    expected_context = &collected;
  }
  int is_context_right = (collected.seen_context == expected_context);
  return is_table_case_right(is_status_right, is_reason_right, is_rows_right, is_context_right);
}

/**
 * Read each table of the table.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_tables(void) {
  int failures = 0;
  for (size_t i = 0; i < sizeof(table_cases) / sizeof(table_cases[0]); i++) {
    int is_as_expected = reads_table(&table_cases[i]);
    failures += unit_test_report(SUBJECT, is_as_expected, table_cases[i].name);
  }
  return failures;
}

/**
 * Read a row holding a zero byte, with its length given so the byte
 * is not lost to the text's end.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_zero_byte(void) {
  const char text[] = "city,country\nQui\0to,Ecuador\n";
  FILE *stream = unit_test_open_text(text, sizeof(text) - 1);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  char reason[CSV_TABLE_REASON_SIZE];
  fill_reason(reason);
  int status = csv_read_table(stream, city_columns, 2, ignore_row, NULL, reason);
  fclose(stream);
  int is_as_expected = (status == 1) && (strcmp(reason, "line 2: it holds a zero byte") == 0);
  return unit_test_report(SUBJECT, is_as_expected, "a zero byte in a row");
}

/**
 * Tell whether one call with a bad argument is refused as expected.
 * A NULL expected_reason means the call gave no reason buffer, so
 * only its return is checked.
 *
 * @param FILE *stream
 *   The stream, or NULL.
 * @param const char *const *columns
 *   The columns, or NULL.
 * @param size_t column_count
 *   The number of columns.
 * @param csv_table_visitor visitor
 *   The visitor, or NULL.
 * @param char *reason
 *   The reason buffer, or NULL.
 * @param const char *expected_reason
 *   The reason expected, or NULL when there is no buffer.
 *
 * @return int
 *   1 when the call returns 1 and, when there is a buffer, writes the
 *   reason; otherwise 0.
 */
static int argument_is_refused(FILE *stream, const char *const *columns, size_t column_count, csv_table_visitor visitor, char *reason, const char *expected_reason) {
  int status = csv_read_table(stream, columns, column_count, visitor, NULL, reason);
  if (expected_reason == NULL) {
    return (status == 1);
  }
  return (status == 1) && (strcmp(reason, expected_reason) == 0);
}

/**
 * Check the arguments that csv_read_table() refuses, one at a time.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refused_arguments(void) {
  FILE *stream = unit_test_open_text("city,country\nQuito,Ecuador\n", 27);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  char reason[CSV_TABLE_REASON_SIZE];
  fill_reason(reason);
  int is_stream_refused = argument_is_refused(NULL, city_columns, 2, ignore_row, reason, "the stream is NULL");
  int failures = unit_test_report(SUBJECT, is_stream_refused, "the stream is NULL");
  fill_reason(reason);
  int is_columns_refused = argument_is_refused(stream, NULL, 2, ignore_row, reason, "the list of columns is NULL");
  failures += unit_test_report(SUBJECT, is_columns_refused, "the list of columns is NULL");
  fill_reason(reason);
  int is_count_refused = argument_is_refused(stream, city_columns, 0, ignore_row, reason, "the table has no columns");
  failures += unit_test_report(SUBJECT, is_count_refused, "the column count is 0");
  fill_reason(reason);
  int is_visitor_refused = argument_is_refused(stream, city_columns, 2, NULL, reason, "the visitor is NULL");
  failures += unit_test_report(SUBJECT, is_visitor_refused, "the visitor is NULL");
  int is_reason_refused = argument_is_refused(stream, city_columns, 2, ignore_row, NULL, NULL);
  failures += unit_test_report(SUBJECT, is_reason_refused, "the reason is NULL");
  int is_both_refused = argument_is_refused(NULL, city_columns, 2, ignore_row, NULL, NULL);
  failures += unit_test_report(SUBJECT, is_both_refused, "the stream and the reason are NULL");
  const char *const broken_columns[] = {"city", NULL};
  fill_reason(reason);
  int is_name_refused = argument_is_refused(stream, broken_columns, 2, ignore_row, reason, "a column name is NULL");
  failures += unit_test_report(SUBJECT, is_name_refused, "a column name is NULL");
  fclose(stream);
  return failures;
}

/**
 * Read a table with a visitor that is not a collector.
 *
 * @param const char *text
 *   The text.
 * @param csv_table_visitor visitor
 *   The visitor.
 * @param void *context
 *   The context to give it.
 * @param const char *expected_reason
 *   The reason expected; empty on success.
 * @param int expected_status
 *   The return expected: 0 or 1.
 *
 * @return int
 *   1 when the return and the reason are the ones expected; otherwise 0.
 */
static int reads_with_visitor(const char *text, csv_table_visitor visitor, void *context, const char *expected_reason, int expected_status) {
  size_t length = strlen(text);
  FILE *stream = unit_test_open_text(text, length);
  if (stream == NULL) {
    printf("The text can't be opened.\n");
    return 0;
  }
  char reason[CSV_TABLE_REASON_SIZE];
  fill_reason(reason);
  int status = csv_read_table(stream, city_columns, 2, visitor, context, reason);
  fclose(stream);
  return (status == expected_status) && (strcmp(reason, expected_reason) == 0);
}

/**
 * Check what happens when a visitor refuses, and when it writes a
 * reason but accepts.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_visitor_refusals(void) {
  struct refusal_counter counter;
  counter.call_count = 0;
  int is_refused = reads_with_visitor("city,country\nQuito,Ecuador\nLima,Peru\n", refusing_row, &counter, "the visitor refuses this row", 1);
  int failures = unit_test_report(SUBJECT, is_refused && (counter.call_count == 1), "the visitor refuses the first row");
  counter.call_count = 0;
  int is_quiet = reads_with_visitor("city,country\nQuito,Ecuador\n", quiet_refusing_row, &counter, "line 2: the visitor refused the row", 1);
  failures += unit_test_report(SUBJECT, is_quiet && (counter.call_count == 1), "the visitor refuses without a reason");
  counter.call_count = 0;
  int is_second = reads_with_visitor("city,country\nQuito,Ecuador\nLima,Peru\nCusco,Peru\n", refusing_second_row, &counter, "the second row is refused", 1);
  failures += unit_test_report(SUBJECT, is_second && (counter.call_count == 2), "the visitor refuses the second row");
  int is_written = reads_with_visitor("city,country\nQuito,Ecuador\n", writing_accepting_row, NULL, "", 0);
  failures += unit_test_report(SUBJECT, is_written, "a reason written by an accepting visitor does not survive");
  return failures;
}

/**
 * Check that the context is given as it was passed, and may be NULL.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_context(void) {
  int is_null_context = reads_with_visitor("city,country\nQuito,Ecuador\n", ignore_row, NULL, "", 0);
  int failures = unit_test_report(SUBJECT, is_null_context, "the context is NULL");
  struct collected_rows collected;
  start_description(&collected.description);
  collected.row_count = 0;
  collected.seen_context = NULL;
  char reason[CSV_TABLE_REASON_SIZE];
  fill_reason(reason);
  FILE *stream = unit_test_open_text("city,country\nQuito,Ecuador\nLima,Peru\n", 37);
  if (stream == NULL) {
    return failures + unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  int status = csv_read_table(stream, city_columns, 2, collect_row, &collected, reason);
  fclose(stream);
  int is_as_expected = (status == 0) && (collected.row_count == 2) && (collected.seen_context == &collected);
  failures += unit_test_report(SUBJECT, is_as_expected, "the context is given as it was passed");
  return failures;
}

/**
 * Check that the stream stays the caller's after a read.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_stream_stays_open(void) {
  FILE *stream = unit_test_open_text("city,country\nQuito,Ecuador\n", 27);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  char reason[CSV_TABLE_REASON_SIZE];
  fill_reason(reason);
  int status = csv_read_table(stream, city_columns, 2, ignore_row, NULL, reason);
  rewind(stream);
  int first_byte = fgetc(stream);
  fclose(stream);
  int is_as_expected = (status == 0) && (first_byte == 'c');
  return unit_test_report(SUBJECT, is_as_expected, "the stream stays open");
}

/** {@inheritdoc} */
int run_read_table_unit_tests(void) {
  int failures = check_tables();
  failures += check_zero_byte();
  failures += check_refused_arguments();
  failures += check_visitor_refusals();
  failures += check_context();
  failures += check_stream_stays_open();
  if (failures > 0) {
    printf("%d checks of csv_read_table() failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
