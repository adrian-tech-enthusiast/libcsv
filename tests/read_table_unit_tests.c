/**
 * @file read_table_unit_tests.c
 * @brief The tests of csv_read_table(): its rows, its reasons and its arguments.
 */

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
 *   The buffer, CSV_REASON_SIZE bytes.
 */
static void fill_reason(char *reason) {
  for (size_t i = 0; i + 1 < CSV_REASON_SIZE; i++) {
    reason[i] = '?';
  }
  reason[CSV_REASON_SIZE - 1] = '\0';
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
  (void)snprintf(reason, CSV_REASON_SIZE, "the visitor refuses this row");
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
  (void)snprintf(reason, CSV_REASON_SIZE, "the second row is refused");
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
  (void)snprintf(reason, CSV_REASON_SIZE, "ignored");
  return 0;
}

/**
 * The table of the cities. Nobody keeps its rows.
 */
static const struct csv_table city_table = {.columns = city_columns, .column_count = 2, .visit_row = ignore_row};

/**
 * Refuse a row with a reason that fills the whole room, and has no zero byte.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The context, unused.
 * @param char *reason
 *   Receives the reason.
 *
 * @return int
 *   1 always.
 */
static int filling_row(const struct csv_record *row, void *context, char *reason) {
  (void)row;
  (void)context;
  memset(reason, 'x', CSV_REASON_SIZE);
  return 1;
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
  const struct csv_table table = {.columns = table_case->columns, .column_count = table_case->column_count, .visit_row = collect_row, .context = &collected};
  char reason[CSV_REASON_SIZE];
  fill_reason(reason);
  int status = csv_read_table(stream, &table, reason);
  fclose(stream);
  int is_status_right = (status == table_case->expected_status);
  int is_reason_right = (strcmp(reason, table_case->error) == 0);
  int is_rows_right = (strcmp(collected.description.text, table_case->expected) == 0);
  void *expected_context = NULL;
  if (collected.row_count > 0) {
    expected_context = &collected;
  }
  int is_context_right = (collected.seen_context == expected_context);
  int right_count = is_status_right + is_reason_right + is_rows_right + is_context_right;
  return (right_count == 4);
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
  char reason[CSV_REASON_SIZE];
  fill_reason(reason);
  int status = csv_read_table(stream, &city_table, reason);
  fclose(stream);
  int is_as_expected = status == 1 && strcmp(reason, "line 2: it holds a zero byte") == 0;
  return unit_test_report(SUBJECT, is_as_expected, "a zero byte in a row");
}

/**
 * A table that csv_read_table() refuses before it reads.
 */
struct refused_table {

  /**
   * What is wrong with it.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The table.
   *
   * @var struct csv_table table.
   */
  struct csv_table table;

  /**
   * The reason expected.
   *
   * @var const char *reason.
   */
  const char *reason;
};

/**
 * Names of which the second is missing.
 */
static const char *const broken_columns[] = {"city", NULL};

/**
 * A format whose quote was left out.
 */
static const struct csv_format format_without_quote = {.delimiter = ';'};

/**
 * The tables that are refused, in the order in which their fields are looked at.
 */
static const struct refused_table refused_tables[] = {
  {"the list of columns is NULL", {NULL, 2, ignore_row, NULL, NULL}, "the list of columns is NULL"},
  {"the column count is 0", {city_columns, 0, ignore_row, NULL, NULL}, "the table has no columns"},
  {"visit_row is NULL", {city_columns, 2, NULL, NULL, NULL}, "visit_row is NULL"},
  {"a column name is NULL", {broken_columns, 2, ignore_row, NULL, NULL}, "a column name is NULL"},
  {"the format has no quote", {city_columns, 2, ignore_row, NULL, &format_without_quote}, "the format needs a delimiter and a quote: two different ASCII characters, and no line break"},
};

/**
 * Check a call that is refused before anything is read.
 *
 * @param FILE *stream
 *   The stream, or NULL.
 * @param const struct csv_table *table
 *   The table, or NULL.
 * @param const char *expected_reason
 *   The reason expected.
 * @param const char *name
 *   What is checked.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_refusal(FILE *stream, const struct csv_table *table, const char *expected_reason, const char *name) {
  char reason[CSV_REASON_SIZE];
  fill_reason(reason);
  int status = csv_read_table(stream, table, reason);
  int is_reason_right = strcmp(reason, expected_reason) == 0;
  return unit_test_report(SUBJECT, status == 1 && is_reason_right, name);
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
  int failures = check_refusal(NULL, &city_table, "the stream is NULL", "the stream is NULL");
  failures += check_refusal(stream, NULL, "the table is NULL", "the table is NULL");
  for (size_t i = 0; i < sizeof(refused_tables) / sizeof(refused_tables[0]); i++) {
    failures += check_refusal(stream, &refused_tables[i].table, refused_tables[i].reason, refused_tables[i].name);
  }
  int status = csv_read_table(stream, &city_table, NULL);
  failures += unit_test_report(SUBJECT, status == 1, "the reason is NULL");
  status = csv_read_table(NULL, &city_table, NULL);
  failures += unit_test_report(SUBJECT, status == 1, "the stream and the reason are NULL");
  int first_byte = fgetc(stream);
  failures += unit_test_report(SUBJECT, first_byte == 'c', "nothing is read when an argument is refused");
  fclose(stream);
  return failures;
}

/**
 * Read a table in a format of its own.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_format(void) {
  const char *text = "city;country\n'Quito;1';\"Ecuador\"\n";
  size_t length = strlen(text);
  FILE *stream = unit_test_open_text(text, length);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  const struct csv_format format = {.delimiter = ';', .quote = '\''};
  struct collected_rows collected = {.row_count = 0, .seen_context = NULL};
  start_description(&collected.description);
  const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = collect_row, .context = &collected, .format = &format};
  char reason[CSV_REASON_SIZE];
  fill_reason(reason);
  int status = csv_read_table(stream, &table, reason);
  fclose(stream);
  int is_as_expected = status == 0 && strcmp(collected.description.text, "2[Quito;1][\"Ecuador\"]") == 0;
  return unit_test_report(SUBJECT, is_as_expected, "a semicolon and another quote");
}

/**
 * Check that a reason ends in its room, also when the visitor left no zero byte.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_reason_without_an_end(void) {
  FILE *stream = unit_test_open_text("city,country\nQuito,Ecuador\n", 27);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_table table = city_table;
  table.visit_row = filling_row;
  // The room goes on, so that a missing end is seen, and nothing behind the array is read.
  char reason[CSV_REASON_SIZE + 2];
  memset(reason, '?', sizeof(reason));
  reason[CSV_REASON_SIZE + 1] = '\0';
  int status = csv_read_table(stream, &table, reason);
  fclose(stream);
  int is_as_expected = status == 1 && strlen(reason) == CSV_REASON_SIZE - 1 && reason[CSV_REASON_SIZE] == '?';
  return unit_test_report(SUBJECT, is_as_expected, "a reason that fills the room gets its end");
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
  char reason[CSV_REASON_SIZE];
  fill_reason(reason);
  const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = visitor, .context = context};
  int status = csv_read_table(stream, &table, reason);
  fclose(stream);
  return status == expected_status && strcmp(reason, expected_reason) == 0;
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
  int failures = unit_test_report(SUBJECT, is_refused && counter.call_count == 1, "the visitor refuses the first row");
  counter.call_count = 0;
  int is_quiet = reads_with_visitor("city,country\nQuito,Ecuador\n", quiet_refusing_row, &counter, "line 2: the visitor refused the row", 1);
  failures += unit_test_report(SUBJECT, is_quiet && counter.call_count == 1, "the visitor refuses without a reason");
  counter.call_count = 0;
  int is_second = reads_with_visitor("city,country\nQuito,Ecuador\nLima,Peru\nCusco,Peru\n", refusing_second_row, &counter, "the second row is refused", 1);
  failures += unit_test_report(SUBJECT, is_second && counter.call_count == 2, "the visitor refuses the second row");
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
  char reason[CSV_REASON_SIZE];
  fill_reason(reason);
  FILE *stream = unit_test_open_text("city,country\nQuito,Ecuador\nLima,Peru\n", 37);
  if (stream == NULL) {
    return failures + unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = collect_row, .context = &collected};
  int status = csv_read_table(stream, &table, reason);
  fclose(stream);
  int is_as_expected = status == 0 && collected.row_count == 2 && collected.seen_context == &collected;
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
  char reason[CSV_REASON_SIZE];
  fill_reason(reason);
  int status = csv_read_table(stream, &city_table, reason);
  rewind(stream);
  int first_byte = fgetc(stream);
  fclose(stream);
  int is_as_expected = status == 0 && first_byte == 'c';
  return unit_test_report(SUBJECT, is_as_expected, "the stream stays open");
}

/**
 * The table that the damaged-text test damages: the same 68-byte table as
 * in tests/reader_unit_tests.c, with a header, quoted cells, a doubled
 * quote, a comma and a line end inside quotes, an empty cell, and lines
 * that end with CR LF and with LF.
 */
static const char damaged_table_text[] = "city,country,note\r\n\"Quito, EC\",\"Ecu\"\"ador\",\r\nLima,Peru,\"by\nthe sea\"\n";

/**
 * What the damaged-text visitor checks about the rows it sees.
 */
struct damaged_table_state {

  /**
   * The number of cells every row must have.
   *
   * @var size_t expected_column_count.
   */
  size_t expected_column_count;

  /**
   * 1 when the visitor was given a row with another number of cells;
   * otherwise 0.
   *
   * @var int saw_wrong_row.
   */
  int saw_wrong_row;
};

/**
 * Accept a row of the right shape, and refuse one of another shape.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param void *context
 *   A pointer to the damaged table state.
 * @param char *reason
 *   The reason, unused.
 *
 * @return int
 *   0 when the row has the expected number of cells; 1 otherwise.
 */
static int check_row_shape(const struct csv_record *row, void *context, char *reason) {
  (void)reason;
  struct damaged_table_state *state = context;
  if (row->field_count != state->expected_column_count) {
    state->saw_wrong_row = 1;
    return 1;
  }
  return 0;
}

/**
 * Check one damaged copy: the table is accepted with an empty reason or
 * refused with a non-empty one, and the visitor never sees a row with
 * another number of cells than the header has.
 *
 * @param const char *text
 *   The copy, in a block of exactly length bytes.
 * @param size_t length
 *   How many bytes the copy has.
 * @param void *context
 *   Unused.
 *
 * @return int
 *   0 when the copy was read as it should be; otherwise 1.
 */
static int check_damaged_copy(const char *text, size_t length, void *context) {
  (void)context;
  FILE *stream = unit_test_open_text(text, length);
  if (stream == NULL) {
    return 1;
  }
  struct damaged_table_state state;
  state.expected_column_count = sizeof(city_note_columns) / sizeof(city_note_columns[0]);
  state.saw_wrong_row = 0;
  char reason[CSV_REASON_SIZE];
  // Fill the reason first, so a missing write is seen as a wrong reason.
  fill_reason(reason);
  const struct csv_table table = {.columns = city_note_columns, .column_count = state.expected_column_count, .visit_row = check_row_shape, .context = &state};
  int status = csv_read_table(stream, &table, reason);
  fclose(stream);
  if (state.saw_wrong_row != 0) {
    return 1;
  }
  if (status == 0) {
    return (reason[0] == '\0') ? 0 : 1;
  }
  if (status == 1) {
    return (reason[0] != '\0') ? 0 : 1;
  }
  return 1;
}

/**
 * Give csv_read_table() every damaged copy of the table, and then the
 * table as it is.
 *
 * @return int
 *   The number of copies that were read wrong.
 */
static int check_damaged_texts(void) {
  size_t length = sizeof(damaged_table_text) - 1;
  return unit_test_damaged_texts("every damaged copy of a table, read as a table", damaged_table_text, length, check_damaged_copy, NULL);
}

/** {@inheritdoc} */
int run_read_table_unit_tests(void) {
  int failures = check_tables();
  failures += check_zero_byte();
  failures += check_refused_arguments();
  failures += check_format();
  failures += check_reason_without_an_end();
  failures += check_visitor_refusals();
  failures += check_context();
  failures += check_stream_stays_open();
  failures += check_damaged_texts();
  if (failures > 0) {
    printf("%d checks of csv_read_table() failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
