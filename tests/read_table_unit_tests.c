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
 * @file read_table_unit_tests.c
 * @brief The tests of csv_read_table(): its rows, its reasons and its arguments.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/csv.h"
#include "files.h"
#include "read_table_unit_tests.h"
#include "text_cases.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "csv_read_table()"

/**
 * The length of a field that is larger than any limit which a program would choose.
 */
#define LONG_FIELD_LENGTH 1000000

/**
 * The number of fields in a row of the damaged table.
 */
#define DAMAGED_COLUMN_COUNT 3

/**
 * A table that is read, and what comes of it.
 */
struct table_case {

  /**
   * What the table shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The text of the file. A @ stands for a zero byte.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * The names that the header has to hold, column_count of them.
   *
   * @var const char *const *columns.
   */
  const char *const *columns;

  /**
   * The number of names.
   *
   * @var size_t column_count.
   */
  size_t column_count;

  /**
   * The rows that visit_row gets, as describe_record() writes them.
   *
   * @var const char *expected.
   */
  const char *expected;

  /**
   * The reason of the refusal; empty when the table is read to its end.
   *
   * @var const char *error.
   */
  const char *error;
};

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
   * The reason of the refusal.
   *
   * @var const char *error.
   */
  const char *error;
};

/**
 * A function for the rows that doesn't take every row, and what comes of it.
 */
struct visitor_case {

  /**
   * What the function does.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The function. Its context is the number of its calls.
   *
   * @var csv_visit_row_function visit_row.
   */
  csv_visit_row_function visit_row;

  /**
   * How many of the three rows it gets.
   *
   * @var size_t call_count.
   */
  size_t call_count;

  /**
   * The reason of the refusal; empty when it takes every row.
   *
   * @var const char *error.
   */
  const char *error;
};

/**
 * What a call of csv_read_table() gave.
 */
struct table_result {

  /**
   * Its status.
   *
   * @var int status.
   */
  int status;

  /**
   * Its reason.
   *
   * @var char reason[CSV_REASON_SIZE].
   */
  char reason[CSV_REASON_SIZE];
};

/**
 * A table that asks for the line break of its last line.
 */
struct ending_case {

  /**
   * How the file ends.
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
   * How many rows visit_row gets.
   *
   * @var size_t call_count.
   */
  size_t call_count;

  /**
   * The reason of the refusal; empty when the table is read to its end.
   *
   * @var const char *error.
   */
  const char *error;
};

/**
 * A long reason: some letters, and then one character again and again.
 */
struct long_reason {

  /**
   * The character, in UTF-8.
   *
   * @var const char *character.
   */
  const char *character;

  /**
   * How many letters x stand before the first one.
   *
   * @var size_t letter_count.
   */
  size_t letter_count;
};

/**
 * The names of the header of most tables.
 */
static const char *const city_columns[] = {"city", "country"};

/**
 * The names of a header of three fields, as the damaged table has it.
 */
static const char *const city_note_columns[DAMAGED_COLUMN_COUNT] = {"city", "country", "note"};

/**
 * The name of a header of one field.
 */
static const char *const name_columns[] = {"name"};

/**
 * Names of which the second is missing.
 */
static const char *const broken_columns[] = {"city", NULL};

/**
 * A semicolon, and another quote.
 */
static const struct csv_format semicolon_format = {.delimiter = ';', .quote = '\''};

/**
 * A format whose quote was left out.
 */
static const struct csv_format format_without_quote = {.delimiter = ';'};

/**
 * The tables, and what comes of each.
 */
static const struct table_case table_cases[] = {
  {"two rows", "city,country\nQuito,Ecuador\nLima,Peru\n", city_columns, 2, "2[Quito][Ecuador] 3[Lima][Peru]", ""},
  {"two rows, no line break at the end", "city,country\nQuito,Ecuador\nLima,Peru", city_columns, 2, "2[Quito][Ecuador] 3[Lima][Peru]", ""},
  {"a header only", "city,country\n", city_columns, 2, "", ""},
  {"a header only, no line break", "city,country", city_columns, 2, "", ""},
  {"an empty file", "", city_columns, 2, "", "line 1: the file has no header"},
  {"a byte-order mark alone", "\xEF\xBB\xBF", city_columns, 2, "", "line 1: the file has no header"},
  {"a byte-order mark before the header", "\xEF\xBB\xBF" "city,country\nQuito,Ecuador\n", city_columns, 2, "2[Quito][Ecuador]", ""},
  {"CRLF lines", "city,country\r\nQuito,Ecuador\r\n", city_columns, 2, "2[Quito][Ecuador]", ""},
  {"a quoted header field", "\"city\",country\nQuito,Ecuador\n", city_columns, 2, "2[Quito][Ecuador]", ""},
  {"a quoted row field", "city,country\n\"Quito, Ecuador\",Peru\n", city_columns, 2, "2[Quito, Ecuador][Peru]", ""},
  {"an empty field in a row", "city,country\n,Peru\n", city_columns, 2, "2[][Peru]", ""},
  {"one column", "name\nAda\nGrace\n", name_columns, 1, "2[Ada] 3[Grace]", ""},
  {"a header field that differs in case", "City,country\nQuito,Ecuador\n", city_columns, 2, "", "line 1: the header field 1 is \"City\", and \"city\" is expected"},
  {"the second header field is wrong", "city,land\nQuito,Ecuador\n", city_columns, 2, "", "line 1: the header field 2 is \"land\", and \"country\" is expected"},
  {"a header field that only begins with its name", "cityX,country\nQuito,Ecuador\n", city_columns, 2, "", "line 1: the header field 1 is \"cityX\", and \"city\" is expected"},
  {"a header field that is only the beginning of its name", "cit,country\nQuito,Ecuador\n", city_columns, 2, "", "line 1: the header field 1 is \"cit\", and \"city\" is expected"},
  {"an empty header field", ",country\nQuito,Ecuador\n", city_columns, 2, "", "line 1: the header field 1 is \"\", and \"city\" is expected"},
  {"a header field with a space behind its name", "city ,country\nQuito,Ecuador\n", city_columns, 2, "", "line 1: the header field 1 is \"city \", and \"city\" is expected"},
  {"a header field with a line break", "\"ci\nty\",country\nQuito,Ecuador\n", city_columns, 2, "", "line 1: the header field 1 is \"ci ty\", and \"city\" is expected"},
  {"an empty header line", "\nQuito,Ecuador\n", city_columns, 2, "", "line 1: the header has 0 fields, and 2 are expected"},
  {"a header with too many fields", "city,country,note\nQuito,Ecuador,high\n", city_columns, 2, "", "line 1: the header has 3 fields, and 2 are expected"},
  {"a row with too few fields", "city,country,note\nQuito,Ecuador\n", city_note_columns, 3, "", "line 2: it has 2 fields, and the header has 3"},
  {"a row with too many fields", "city,country\nQuito,Ecuador,extra\n", city_columns, 2, "", "line 2: it has 3 fields, and the header has 2"},
  {"an empty line as a row", "city,country\n\nQuito,Ecuador\n", city_columns, 2, "", "line 2: it has 0 fields, and the header has 2"},
  {"a wrong row after a good one", "city,country\nQuito,Ecuador\nLima,Peru,extra\nCusco,Peru\n", city_columns, 2, "2[Quito][Ecuador]", "line 3: it has 3 fields, and the header has 2"},
  {"a quote that never closes in a row", "city,country\n\"Quito,Ecuador\n", city_columns, 2, "", "line 2: the quote that opens here never closes"},
  {"a quote that never closes in the header", "\"city,country\n", city_columns, 2, "", "line 1: the quote that opens here never closes"},
  {"a zero byte in a row", "city,country\nQui@to,Ecuador\n", city_columns, 2, "", "line 2: it holds a zero byte"},
};

/**
 * The ways a file can end, when the table asks for the last line break.
 */
static const struct ending_case ending_cases[] = {
  {"a last line with its line break", "city,country\nQuito,Ecuador\nLima,Peru\n", 2, ""},
  {"a last line with a CRLF", "city,country\r\nQuito,Ecuador\r\n", 1, ""},
  {"a last line without a line break", "city,country\nQuito,Ecuador\nLima,Peru", 1, "line 3: the file ends without a line break, so it can be cut off"},
  {"a last line with a CR alone", "city,country\r\nQuito,Ecuador\r", 0, "line 2: the file ends without a line break, so it can be cut off"},
  {"a last line that lost a field too", "city,country\nQuito,Ecuador\nLima", 1, "line 3: the file ends without a line break, so it can be cut off"},
  {"a header without a line break", "city,country", 0, "line 1: the file ends without a line break, so it can be cut off"},
  {"a header that lost a field too", "city", 0, "line 1: the file ends without a line break, so it can be cut off"},
  {"a last field with a line break inside, and none behind it", "city,country\nQuito,\"Ecua\ndor\"", 0, "line 2: the file ends without a line break, so it can be cut off"},
  {"no byte at all", "", 0, "line 1: the file has no header"},
};

/**
 * Fill the room of a reason, so that a missing write is seen as a wrong reason.
 *
 * @param char reason[CSV_REASON_SIZE]
 *   The room.
 */
static void fill_reason(char reason[CSV_REASON_SIZE]) {
  memset(reason, '?', CSV_REASON_SIZE - 1);
  reason[CSV_REASON_SIZE - 1] = '\0';
}

/**
 * Read a table from a stream.
 *
 * @param FILE *stream
 *   The stream, or NULL.
 * @param const struct csv_table *table
 *   The table, or NULL.
 *
 * @return struct table_result
 *   What csv_read_table() gave.
 */
static struct table_result read_stream(FILE *stream, const struct csv_table *table) {
  struct table_result result;
  fill_reason(result.reason);
  result.status = csv_read_table(stream, table, result.reason);
  return result;
}

/**
 * Read a table from a text.
 *
 * @param const char *text
 *   The text. A @ stands for a zero byte.
 * @param const struct csv_table *table
 *   The table.
 *
 * @return struct table_result
 *   What csv_read_table() gave; a status of -1 when the text can't be opened.
 */
static struct table_result read_text(const char *text, const struct csv_table *table) {
  FILE *stream = open_text(text);
  if (stream == NULL) {
    return (struct table_result){.status = -1, .reason = "the text can't be opened"};
  }
  struct table_result result = read_stream(stream, table);
  fclose(stream);
  return result;
}

/**
 * Tell whether a call gave a reason, and the status that belongs to it.
 *
 * @param const struct table_result *result
 *   What the call gave.
 * @param const char *error
 *   The reason expected; empty for a table that is read to its end.
 *
 * @return int
 *   1 when it did; otherwise 0, and what it gave is printed.
 */
static int is_result(const struct table_result *result, const char *error) {
  int expected_status = (error[0] != '\0');
  if (result->status == expected_status && strcmp(result->reason, error) == 0) {
    return 1;
  }
  printf("The status is %d, and the reason is \"%s\".\n", result->status, result->reason);
  return 0;
}

/**
 * Describe a row.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param void *context
 *   The description that gets it.
 * @param char reason[CSV_REASON_SIZE]
 *   The reason, unused.
 *
 * @return int
 *   0 always.
 */
static int describe_row(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)reason;
  struct description *description = context;
  describe_record(description, row);
  return 0;
}

/**
 * Take a row without looking at it.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The context. It has to be NULL.
 * @param char reason[CSV_REASON_SIZE]
 *   The reason, unused.
 *
 * @return int
 *   0 when the context is NULL; otherwise 1.
 */
static int ignore_row(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)row;
  (void)reason;
  return context != NULL;
}

/**
 * Count a call, and refuse the row with a reason.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The number of calls, a size_t.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives the reason.
 *
 * @return int
 *   1 always.
 */
static int refuse_row(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)row;
  size_t *call_count = context;
  (*call_count)++;
  (void)snprintf(reason, CSV_REASON_SIZE, "the visitor refuses this row");
  return 1;
}

/**
 * Count a call, and refuse the row without a reason.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The number of calls, a size_t.
 * @param char reason[CSV_REASON_SIZE]
 *   The reason, unused.
 *
 * @return int
 *   1 always.
 */
static int refuse_row_quietly(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)row;
  (void)reason;
  size_t *call_count = context;
  (*call_count)++;
  return 1;
}

/**
 * Count a call, and refuse the row with another number than 1.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The number of calls, a size_t.
 * @param char reason[CSV_REASON_SIZE]
 *   The reason, unused.
 *
 * @return int
 *   -1 always.
 */
static int refuse_row_with_minus_one(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)refuse_row_quietly(row, context, reason);
  return -1;
}

/**
 * Count a call, take the first row, and refuse the second one with a reason.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The number of calls, a size_t.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives the reason.
 *
 * @return int
 *   0 for the first row; 1 for the second.
 */
static int refuse_second_row(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)row;
  size_t *call_count = context;
  (*call_count)++;
  if (*call_count == 1) {
    return 0;
  }
  (void)snprintf(reason, CSV_REASON_SIZE, "the second row is refused");
  return 1;
}

/**
 * Count a call, and take the row, but write a reason.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The number of calls, a size_t.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives a reason that nobody may see.
 *
 * @return int
 *   0 always.
 */
static int take_row_with_a_reason(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)row;
  size_t *call_count = context;
  (*call_count)++;
  (void)snprintf(reason, CSV_REASON_SIZE, "ignored");
  return 0;
}

/**
 * Give one byte of the long field. The letters come again after 26 bytes, which divides no size
 * of a block, so a piece that is lost or stands in the wrong place is seen.
 *
 * @param size_t index
 *   Which byte, from 0.
 *
 * @return char
 *   The byte.
 */
static char make_long_byte(size_t index) {
  return (char)('a' + (int)(index % 26));
}

/**
 * Refuse a row with a reason that fills the whole room, and has no zero byte.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The context, unused.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives the reason.
 *
 * @return int
 *   1 always.
 */
static int fill_whole_reason(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)row;
  (void)context;
  memset(reason, 'x', CSV_REASON_SIZE);
  return 1;
}

/**
 * Refuse a row with a reason that snprintf() cuts, in the middle of a character too.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param void *context
 *   The struct long_reason.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives the reason.
 *
 * @return int
 *   1 always.
 */
static int refuse_at_length(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)row;
  const struct long_reason *long_reason = context;
  size_t size = strlen(long_reason->character);
  for (size_t i = 0; i < CSV_REASON_SIZE - 1; i++) {
    reason[i] = (i < long_reason->letter_count) ? 'x' : long_reason->character[(i - long_reason->letter_count) % size];
  }
  return 1;
}

/**
 * Compare the row of the long table with what was written.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param void *context
 *   The number of rows that came back as they were, an int.
 * @param char reason[CSV_REASON_SIZE]
 *   The reason, unused.
 *
 * @return int
 *   0 always.
 */
static int count_long_row(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)reason;
  if (row->lengths[0] != LONG_FIELD_LENGTH || strcmp(row->fields[1], "Ecuador") != 0) {
    return 0;
  }
  for (size_t i = 0; i < LONG_FIELD_LENGTH; i++) {
    if (row->fields[0][i] != make_long_byte(i)) {
      return 0;
    }
  }
  int *right_count = context;
  (*right_count)++;
  return 0;
}

/**
 * Take a row of the damaged table, when it has the right number of fields.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param void *context
 *   The number of rows with another number of fields, an int.
 * @param char reason[CSV_REASON_SIZE]
 *   The reason, unused.
 *
 * @return int
 *   0 always.
 */
static int count_wrong_row(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)reason;
  int *wrong_count = context;
  *wrong_count += (row->field_count != DAMAGED_COLUMN_COUNT);
  return 0;
}

/**
 * The table of the cities. Nobody looks at its rows.
 */
static const struct csv_table city_table = {.columns = city_columns, .column_count = 2, .visit_row = ignore_row};

/**
 * The tables that are refused, in the order in which their members are looked at.
 */
static const struct refused_table refused_tables[] = {
  {"the list of columns is NULL", {.column_count = 2, .visit_row = ignore_row}, "the list of columns is NULL"},
  {"the column count is 0", {.columns = city_columns, .visit_row = ignore_row}, "the table has no columns"},
  {"visit_row is NULL", {.columns = city_columns, .column_count = 2}, "visit_row is NULL"},
  {"a column name is NULL", {.columns = broken_columns, .column_count = 2, .visit_row = ignore_row}, "a column name is NULL"},
  {"the format has no quote", {.columns = city_columns, .column_count = 2, .visit_row = ignore_row, .format = &format_without_quote}, "the format needs a delimiter and a quote: two different ASCII characters, and no line break"},
};

/**
 * The functions that don't take every row. The table has three rows, in the lines 2 to 4.
 */
static const struct visitor_case visitor_cases[] = {
  {"the visitor refuses the first row", refuse_row, 1, "line 2: the visitor refuses this row"},
  {"the visitor refuses without a reason", refuse_row_quietly, 1, "line 2: the visitor refused the row"},
  {"the visitor refuses with -1", refuse_row_with_minus_one, 1, "line 2: the visitor refused the row"},
  {"the visitor refuses the second row", refuse_second_row, 2, "line 3: the second row is refused"},
  {"a reason written by an accepting visitor does not survive", take_row_with_a_reason, 3, ""},
};

/**
 * Read a table, and compare its rows and its reason.
 *
 * @param const struct table_case *table_case
 *   The table, and what comes of it.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_table(const struct table_case *table_case, const struct csv_format *format) {
  struct description description;
  start_description(&description);
  const struct csv_table table = {.columns = table_case->columns, .column_count = table_case->column_count, .visit_row = describe_row, .context = &description, .format = format};
  struct table_result result = read_text(table_case->text, &table);
  int is_as_expected = is_result(&result, table_case->error) && strcmp(description.text, table_case->expected) == 0;
  return unit_test_report(SUBJECT, is_as_expected, table_case->name);
}

/**
 * Read each table, and one in a format of its own.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_tables(void) {
  static const struct table_case semicolon_case = {"a semicolon and another quote", "city;country\n'Quito;1';\"Ecuador\"\n", city_columns, 2, "2[Quito;1][\"Ecuador\"]", ""};
  int failures = check_table(&semicolon_case, &semicolon_format);
  for (size_t i = 0; i < sizeof(table_cases) / sizeof(table_cases[0]); i++) {
    failures += check_table(&table_cases[i], NULL);
  }
  return failures;
}

/**
 * Check a call that is refused before anything is read.
 *
 * @param FILE *stream
 *   The stream, or NULL.
 * @param const struct refused_table *refused
 *   The table, and the reason expected.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_refused_table(FILE *stream, const struct refused_table *refused) {
  struct table_result result = read_stream(stream, &refused->table);
  int is_as_expected = is_result(&result, refused->error);
  return unit_test_report(SUBJECT, is_as_expected, refused->name);
}

/**
 * Leave out each of the three arguments.
 *
 * @param FILE *stream
 *   A file with a right table.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_missing_arguments(FILE *stream) {
  struct table_result result = read_stream(NULL, &city_table);
  int is_as_expected = is_result(&result, "the stream is NULL");
  int failures = unit_test_report(SUBJECT, is_as_expected, "the stream is NULL");
  result = read_stream(stream, NULL);
  is_as_expected = is_result(&result, "the table is NULL");
  failures += unit_test_report(SUBJECT, is_as_expected, "the table is NULL");
  int status = csv_read_table(stream, &city_table, NULL);
  failures += unit_test_report(SUBJECT, status == 1, "the reason is NULL");
  status = csv_read_table(NULL, &city_table, NULL);
  return failures + unit_test_report(SUBJECT, status == 1, "the stream and the reason are NULL");
}

/**
 * Check the arguments that csv_read_table() refuses, and that it reads nothing then.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refused_arguments(void) {
  FILE *stream = open_text("city,country\nQuito,Ecuador\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  int failures = check_missing_arguments(stream);
  for (size_t i = 0; i < sizeof(refused_tables) / sizeof(refused_tables[0]); i++) {
    failures += check_refused_table(stream, &refused_tables[i]);
  }
  int first_byte = fgetc(stream);
  failures += unit_test_report(SUBJECT, first_byte == 'c', "nothing is read when an argument is refused");
  fclose(stream);
  return failures;
}

/**
 * Check what comes of a row that is refused, and of a reason for a row that is taken.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_visitors(void) {
  int failures = 0;
  for (size_t i = 0; i < sizeof(visitor_cases) / sizeof(visitor_cases[0]); i++) {
    size_t call_count = 0;
    const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = visitor_cases[i].visit_row, .context = &call_count};
    struct table_result result = read_text("city,country\nQuito,Ecuador\nLima,Peru\nCusco,Peru\n", &table);
    int is_as_expected = is_result(&result, visitor_cases[i].error) && call_count == visitor_cases[i].call_count;
    failures += unit_test_report(SUBJECT, is_as_expected, visitor_cases[i].name);
  }
  return failures;
}

/**
 * Read a table with a limit for the size of a record.
 *
 * @param size_t max_record_size
 *   The limit.
 * @param const char *text
 *   The text of the table.
 * @param const char *error
 *   The reason expected; empty when each record fits.
 * @param const char *name
 *   What the limit is.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_limit(size_t max_record_size, const char *text, const char *error, const char *name) {
  struct csv_table table = city_table;
  table.max_record_size = max_record_size;
  struct table_result result = read_text(text, &table);
  int is_as_expected = is_result(&result, error);
  return unit_test_report(SUBJECT, is_as_expected, name);
}

/**
 * Check the limit for the size of a record. The header has 12 bytes, and the row 13.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_limits(void) {
  int failures = check_limit(13, "city,country\nQuito,Ecuador\n", "", "a limit that is the size of the row");
  failures += check_limit(12, "city,country\nQuito,Ecuador\n", "line 2: the record that starts here is larger than 12 bytes", "a limit that is one byte too small for the row");
  failures += check_limit(20, "city,country\n\"Quito,Ecuador\nLima,Peru\nCusco,Peru\n", "line 2: the record that starts here is larger than 20 bytes", "a limit, and a quote that never closes");
  return failures;
}

/**
 * Write a table with one long field.
 *
 * @param FILE *stream
 *   Receives the table, and stands at its start afterwards.
 *
 * @return int
 *   0 on success; otherwise another number.
 */
static int write_long_table(FILE *stream) {
  fputs("city,country\n", stream);
  for (size_t i = 0; i < LONG_FIELD_LENGTH; i++) {
    char byte = make_long_byte(i);
    fputc(byte, stream);
  }
  fputs(",Ecuador\n", stream);
  return fseek(stream, 0, SEEK_SET);
}

/**
 * Check that a table without a limit takes a row of any size, and gives each of its bytes.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_missing_limit(void) {
  FILE *stream = open_text("");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  int write_status = write_long_table(stream);
  int right_count = 0;
  const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = count_long_row, .context = &right_count};
  struct table_result result = read_stream(stream, &table);
  fclose(stream);
  int is_as_expected = write_status == 0 && right_count == 1 && is_result(&result, "");
  return unit_test_report(SUBJECT, is_as_expected, "without a limit, a field of 1,000,000 bytes is read");
}

/**
 * Check that a table isn't read from a stream with an error from before.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_old_error(void) {
  size_t call_count = 0;
  const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = take_row_with_a_reason, .context = &call_count};
  FILE *stream = open_text_with_error("city,country\nQuito,Ecuador\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a pipe can't be made");
  }
  struct table_result result = read_stream(stream, &table);
  fclose(stream);
  int is_as_expected = is_result(&result, "line 1: the file can't be read") && call_count == 0;
  return unit_test_report(SUBJECT, is_as_expected, "a stream with an old error gives no row");
}

/**
 * Check that a reason ends in its room, also when the visitor left no zero byte.
 *
 * Only the sanitizers and Valgrind can see that its end is missing. Without them the text is
 * cut to the same length, whatever stands behind the visitor's room.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_reason_without_an_end(void) {
  FILE *stream = open_text("city,country\nQuito,Ecuador\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_table table = city_table;
  table.visit_row = fill_whole_reason;

  // The room goes on, so that a missing end is seen, and nothing behind the array is read.
  char reason[CSV_REASON_SIZE + 2] = "";
  reason[CSV_REASON_SIZE] = '?';
  int status = csv_read_table(stream, &table, reason);
  fclose(stream);
  int is_as_expected = status == 1 && strlen(reason) == CSV_REASON_SIZE - 1 && reason[CSV_REASON_SIZE] == '?';
  return unit_test_report(SUBJECT, is_as_expected, "a reason that fills the room gets its end");
}

/**
 * Check one long reason: its line stands in front, and only whole characters are left.
 *
 * @param struct long_reason *long_reason
 *   The reason.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_long_reason(struct long_reason *long_reason) {
  static const char line[] = "line 2: ";
  const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = refuse_at_length, .context = long_reason};
  struct table_result result = read_text("city,country\nQuito,Ecuador\n", &table);
  size_t size = strlen(long_reason->character);
  size_t line_length = strlen(line);
  size_t start_length = line_length + long_reason->letter_count;
  size_t character_count = (CSV_REASON_SIZE - 1 - start_length) / size;
  char expected[CSV_REASON_SIZE] = "";
  memcpy(expected, line, line_length);
  memset(expected + line_length, 'x', long_reason->letter_count);
  for (size_t i = 0; i < character_count; i++) {
    memcpy(expected + start_length + (i * size), long_reason->character, size);
  }
  int is_as_expected = is_result(&result, expected);
  char name[150];
  (void)snprintf(name, sizeof(name), "a long reason with characters of %zu bytes after %zu letters ends with a whole one", size, long_reason->letter_count);
  return unit_test_report(SUBJECT, is_as_expected, name);
}

/**
 * Check long reasons with characters of 1 to 4 bytes, cut at each place inside them.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_long_reasons(void) {
  static const char *const characters[] = {"a", "\xC3\xA9", "\xE2\x82\xAC", "\xF0\x9F\x98\x80"};
  int failures = 0;
  for (size_t i = 0; i < sizeof(characters) / sizeof(characters[0]); i++) {
    for (size_t letter_count = 0; letter_count < 4; letter_count++) {
      struct long_reason long_reason = {.character = characters[i], .letter_count = letter_count};
      failures += check_long_reason(&long_reason);
    }
  }
  return failures;
}

/**
 * 78 letters: of a longer name, a reason shows at most 79 bytes.
 */
#define LETTERS_78 "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"

/**
 * A name that is too long for a reason.
 */
struct long_name {

  /**
   * The name.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * What the reason shows of it.
   *
   * @var const char *shown.
   */
  const char *shown;
};

/**
 * Check the reason for a header with one long name, where another long one is expected.
 *
 * @param const struct long_name *found
 *   The name in the file.
 * @param const struct long_name *expected
 *   The name in the table.
 * @param const char *name
 *   What the check is about.
 *
 * @return int
 *   0 when the reason shows both as it should, otherwise 1.
 */
static int check_long_name(const struct long_name *found, const struct long_name *expected, const char *name) {
  char text[CSV_REASON_SIZE];
  int length = snprintf(text, sizeof(text), "%s\n", found->name);
  const char *columns[] = {expected->name};
  const struct csv_table table = {.columns = columns, .column_count = 1, .visit_row = ignore_row};
  FILE *stream = unit_test_open_text(text, (size_t)length);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct table_result result = read_stream(stream, &table);
  fclose(stream);
  char expected_reason[CSV_REASON_SIZE];
  (void)snprintf(expected_reason, sizeof(expected_reason), "line 1: the header field 1 is \"%s\", and \"%s\" is expected", found->shown, expected->shown);
  int is_as_expected = is_result(&result, expected_reason);
  return unit_test_report(SUBJECT, is_as_expected, name);
}

/**
 * Check a header whose names are too long for a reason: each one is cut at a whole character, and
 * fills its room otherwise.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_long_names(void) {
  static const struct long_name half_character = {.name = LETTERS_78 "\xC3\xA9y", .shown = LETTERS_78};
  static const struct long_name letters = {.name = LETTERS_78 "efg", .shown = LETTERS_78 "e"};
  int failures = check_long_name(&half_character, &letters, "a long name in a header is cut at a whole character");
  failures += check_long_name(&letters, &half_character, "a long expected name is cut at a whole character");
  return failures;
}

/**
 * Check a table that asks for the line break of its last line.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_endings(void) {
  int failures = 0;
  for (size_t i = 0; i < sizeof(ending_cases) / sizeof(ending_cases[0]); i++) {
    size_t call_count = 0;
    const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = take_row_with_a_reason, .context = &call_count, .needs_last_line_break = 1};
    struct table_result result = read_text(ending_cases[i].text, &table);
    int is_as_expected = is_result(&result, ending_cases[i].error) && call_count == ending_cases[i].call_count;
    failures += unit_test_report(SUBJECT, is_as_expected, ending_cases[i].name);
  }
  return failures;
}

/**
 * Cut a table off at each of its bytes: only a copy that ends with a line is taken.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_cut_tables(void) {
  static const char text[] = "city,country\nQuito,Ecuador\nLima,Peru\n";
  int wrong_count = 0;
  size_t line_count = 0;
  for (size_t length = 1; length < sizeof(text); length++) {
    char copy[sizeof(text)] = "";
    memcpy(copy, text, length);
    int is_whole = (text[length - 1] == '\n');
    line_count += (is_whole != 0) ? 1 : 0;
    size_t call_count = 0;
    const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = take_row_with_a_reason, .context = &call_count, .needs_last_line_break = 1};
    struct table_result result = read_text(copy, &table);
    int is_taken = (result.status == 0);
    size_t expected_count = (line_count == 0) ? 0 : line_count - 1;
    wrong_count += (is_taken == is_whole && call_count == expected_count) ? 0 : 1;
  }
  return unit_test_report(SUBJECT, wrong_count == 0, "a table cut off at any byte is refused, unless a line ends there");
}

/**
 * Read a table without a context, and use its file afterwards.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_file_after_the_table(void) {
  FILE *stream = open_text("city,country\nQuito,Ecuador\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct table_result result = read_stream(stream, &city_table);
  int is_as_expected = is_result(&result, "");
  int failures = unit_test_report(SUBJECT, is_as_expected, "the context is NULL");
  int seek_status = fseek(stream, 0, SEEK_SET);
  int first_byte = fgetc(stream);
  fclose(stream);
  return failures + unit_test_report(SUBJECT, seek_status == 0 && first_byte == 'c', "the stream stays open");
}

/**
 * Check one damaged copy of a table: it is read without a reason, or refused with one,
 * and each row that visit_row gets has the fields of the header.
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
  int wrong_count = 0;
  const struct csv_table table = {.columns = city_note_columns, .column_count = DAMAGED_COLUMN_COUNT, .visit_row = count_wrong_row, .context = &wrong_count};
  struct table_result result = read_stream(stream, &table);
  fclose(stream);
  int has_reason = (result.reason[0] != '\0');
  return (wrong_count == 0 && result.status == has_reason) ? 0 : 1;
}

/** {@inheritdoc} */
int run_read_table_unit_tests(void) {
  int failures = check_tables();
  failures += check_refused_arguments();
  failures += check_visitors();
  failures += check_limits();
  failures += check_missing_limit();
  failures += check_old_error();
  failures += check_reason_without_an_end();
  failures += check_long_reasons();
  failures += check_long_names();
  failures += check_endings();
  failures += check_cut_tables();
  failures += check_file_after_the_table();
  failures += unit_test_damaged_texts("every damaged copy of a table, read as a table", damaged_table, damaged_table_length, check_damaged_copy, NULL);
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
