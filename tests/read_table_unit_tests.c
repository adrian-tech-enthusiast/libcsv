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

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <str_rule_exceptions.h>
#include <test.h>
#include <test_damaged_texts.h>
#include <test_files.h>
#include "../include/csv.h"
#include "files.h"
#include "read_table_unit_tests.h"
#include "text_cases.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "csv_read_table()"

/**
 * The length of a field that fills many blocks of the reader.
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
   * The kind of the refusal, or CSV_OK.
   *
   * @var enum csv_status status.
   */
  enum csv_status status;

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
   * @var enum csv_status status.
   */
  enum csv_status status;

  /**
   * Its error.
   *
   * @var struct csv_error error.
   */
  struct csv_error error;

  /**
   * The sentence of the error, with its line.
   *
   * @var char text[CSV_ERROR_TEXT_SIZE].
   */
  char text[CSV_ERROR_TEXT_SIZE];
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
   * The kind of the refusal, or CSV_OK.
   *
   * @var enum csv_status status.
   */
  enum csv_status status;

  /**
   * The reason of the refusal with its line; empty when the table is read to its end.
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
 * A table with one long row, and the limit that it is read with.
 */
struct large_row {

  /**
   * What the limit is.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The limit, or 0 for a table that names none.
   *
   * @var size_t max_record_size.
   */
  size_t max_record_size;

  /**
   * The size of the row in the file, without its line break.
   *
   * @var size_t row_size.
   */
  size_t row_size;

  /**
   * The status expected.
   *
   * @var enum csv_status status.
   */
  enum csv_status status;

  /**
   * The reason expected; empty when the row fits.
   *
   * @var const char *error.
   */
  const char *error;
};

/**
 * Rows at the limit of a table that names none: 1,048,576 bytes.
 */
static const struct large_row large_rows[] = {
  {"a table without a limit takes a row of 1 MiB", 0, CSV_DEFAULT_RECORD_SIZE, CSV_OK, ""},
  {"a table without a limit refuses a row of one byte more", 0, CSV_DEFAULT_RECORD_SIZE + 1, CSV_TOO_LARGE, "line 2: the record that starts here is larger than 1048576 bytes"},
  {"CSV_NO_LIMIT takes this row", CSV_NO_LIMIT, CSV_DEFAULT_RECORD_SIZE + 1, CSV_OK, ""},
};

/**
 * The tables, and what comes of each.
 */
static const struct table_case table_cases[] = {
  {"two rows", "city,country\nQuito,Ecuador\nLima,Peru\n", city_columns, 2, "2[Quito][Ecuador] 3[Lima][Peru]", CSV_OK, ""},
  {"two rows, no line break at the end", "city,country\nQuito,Ecuador\nLima,Peru", city_columns, 2, "2[Quito][Ecuador] 3[Lima][Peru]", CSV_OK, ""},
  {"a header only", "city,country\n", city_columns, 2, "", CSV_OK, ""},
  {"a header only, no line break", "city,country", city_columns, 2, "", CSV_OK, ""},
  {"an empty file", "", city_columns, 2, "", CSV_WRONG_FORM, "line 1: the file has no header"},
  {"a byte-order mark alone", "\xEF\xBB\xBF", city_columns, 2, "", CSV_WRONG_FORM, "line 1: the file has no header"},
  {"a byte-order mark before the header", "\xEF\xBB\xBF" "city,country\nQuito,Ecuador\n", city_columns, 2, "2[Quito][Ecuador]", CSV_OK, ""},
  {"CRLF lines", "city,country\r\nQuito,Ecuador\r\n", city_columns, 2, "2[Quito][Ecuador]", CSV_OK, ""},
  {"a quoted header field", "\"city\",country\nQuito,Ecuador\n", city_columns, 2, "2[Quito][Ecuador]", CSV_OK, ""},
  {"a quoted row field", "city,country\n\"Quito, Ecuador\",Peru\n", city_columns, 2, "2[Quito, Ecuador][Peru]", CSV_OK, ""},
  {"an empty field in a row", "city,country\n,Peru\n", city_columns, 2, "2[][Peru]", CSV_OK, ""},
  {"one column", "name\nAda\nGrace\n", name_columns, 1, "2[Ada] 3[Grace]", CSV_OK, ""},
  {"a header field that differs in case", "City,country\nQuito,Ecuador\n", city_columns, 2, "", CSV_WRONG_HEADER, "line 1: the header field 1 is \"City\", and \"city\" is expected"},
  {"the second header field is wrong", "city,land\nQuito,Ecuador\n", city_columns, 2, "", CSV_WRONG_HEADER, "line 1: the header field 2 is \"land\", and \"country\" is expected"},
  {"a header field that only begins with its name", "cityX,country\nQuito,Ecuador\n", city_columns, 2, "", CSV_WRONG_HEADER, "line 1: the header field 1 is \"cityX\", and \"city\" is expected"},
  {"a header field that is only the beginning of its name", "cit,country\nQuito,Ecuador\n", city_columns, 2, "", CSV_WRONG_HEADER, "line 1: the header field 1 is \"cit\", and \"city\" is expected"},
  {"an empty header field", ",country\nQuito,Ecuador\n", city_columns, 2, "", CSV_WRONG_HEADER, "line 1: the header field 1 is \"\", and \"city\" is expected"},
  {"a header field with a space behind its name", "city ,country\nQuito,Ecuador\n", city_columns, 2, "", CSV_WRONG_HEADER, "line 1: the header field 1 is \"city \", and \"city\" is expected"},
  {"a header field with a line break", "\"ci\nty\",country\nQuito,Ecuador\n", city_columns, 2, "", CSV_WRONG_HEADER, "line 1: the header field 1 is \"ci ty\", and \"city\" is expected"},
  {"an empty header line", "\nQuito,Ecuador\n", city_columns, 2, "", CSV_WRONG_HEADER, "line 1: the header has 0 fields, and should have 2"},
  {"a header with too many fields", "city,country,note\nQuito,Ecuador,high\n", city_columns, 2, "", CSV_WRONG_HEADER, "line 1: the header has 3 fields, and should have 2"},
  {"a row with too few fields", "city,country,note\nQuito,Ecuador\n", city_note_columns, 3, "", CSV_WRONG_FORM, "line 2: it has 2 fields, and the header has 3"},
  {"a row with too many fields", "city,country\nQuito,Ecuador,extra\n", city_columns, 2, "", CSV_WRONG_FORM, "line 2: it has 3 fields, and the header has 2"},
  {"a header with one field", "city;country\nQuito;Ecuador\n", city_columns, 2, "", CSV_WRONG_HEADER, "line 1: the header has 1 field, and should have 2"},
  {"a row with one field", "city,country\nQuito;Ecuador\n", city_columns, 2, "", CSV_WRONG_FORM, "line 2: it has 1 field, and the header has 2"},
  {"an empty line as a row", "city,country\n\nQuito,Ecuador\n", city_columns, 2, "", CSV_WRONG_FORM, "line 2: it has 0 fields, and the header has 2"},
  {"a wrong row after a good one", "city,country\nQuito,Ecuador\nLima,Peru,extra\nCusco,Peru\n", city_columns, 2, "2[Quito][Ecuador]", CSV_WRONG_FORM, "line 3: it has 3 fields, and the header has 2"},
  {"a quote that never closes in a row", "city,country\n\"Quito,Ecuador\n", city_columns, 2, "", CSV_WRONG_FORM, "line 2: the quote that opens here never closes"},
  {"a quote that never closes in the header", "\"city,country\n", city_columns, 2, "", CSV_WRONG_FORM, "line 1: the quote that opens here never closes"},
  {"a zero byte in a row", "city,country\nQui@to,Ecuador\n", city_columns, 2, "", CSV_WRONG_FORM, "line 2: it holds a zero byte"},
};

/**
 * The ways a file can end, when the table asks for the last line break.
 */
static const struct ending_case ending_cases[] = {
  {"a last line with its line break", "city,country\nQuito,Ecuador\nLima,Peru\n", 2, CSV_OK, ""},
  {"a last line with a CRLF", "city,country\r\nQuito,Ecuador\r\n", 1, CSV_OK, ""},
  {"a last line without a line break", "city,country\nQuito,Ecuador\nLima,Peru", 1, CSV_OPEN_LINE, "line 3: the file ends without a line break, so it can be cut off"},
  {"a last line with a CR alone", "city,country\r\nQuito,Ecuador\r", 0, CSV_OPEN_LINE, "line 2: the file ends without a line break, so it can be cut off"},
  {"a last line that lost a field too", "city,country\nQuito,Ecuador\nLima", 1, CSV_OPEN_LINE, "line 3: the file ends without a line break, so it can be cut off"},
  {"a header without a line break", "city,country", 0, CSV_OPEN_LINE, "line 1: the file ends without a line break, so it can be cut off"},
  {"a header that lost a field too", "city", 0, CSV_OPEN_LINE, "line 1: the file ends without a line break, so it can be cut off"},
  {"a last field with a line break inside, and none behind it", "city,country\nQuito,\"Ecua\ndor\"", 0, CSV_OPEN_LINE, "line 2: the file ends without a line break, so it can be cut off"},
  {"no byte at all", "", 0, CSV_WRONG_FORM, "line 1: the file has no header"},
};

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
  struct table_result result = {.status = CSV_OK};

  // A write that is missing is seen as a wrong error.
  memset(&result.error, '?', sizeof(result.error));
  result.error.reason[CSV_REASON_SIZE - 1] = '\0';
  result.status = csv_read_table(stream, table, &result.error);
  csv_error_text(&result.error, result.text);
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
 *   What csv_read_table() gave; CSV_WRITE_FAILED when the text can't be opened.
 */
static struct table_result read_text(const char *text, const struct csv_table *table) {
  FILE *stream = open_text(text);
  if (stream == NULL) {
    return (struct table_result){.status = CSV_WRITE_FAILED, .text = "the text can't be opened"};
  }
  struct table_result result = read_stream(stream, table);
  fclose(stream);
  return result;
}

/**
 * Tell whether a call gave an error, and the status that belongs to it. None of these tables
 * has a system that refuses a read, so its number is 0.
 *
 * @param const struct table_result *result
 *   What the call gave.
 * @param enum csv_status status
 *   The status expected.
 * @param const char *text
 *   The sentence expected, with its line; empty for a table that is read to its end.
 *
 * @return bool
 *   True when it did; otherwise what it gave is printed.
 */
static bool is_result(const struct table_result *result, enum csv_status status, const char *text) {
  bool is_right = result->status == status && result->error.status == status && result->error.system_error == 0;
  if (is_right && strcmp(result->text, text) == 0) {
    return true;
  }
  printf("The status is %d, and the reason is \"%s\".\n", (int)result->status, result->text);
  return false;
}

/**
 * Describe a row.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param struct csv_error *error
 *   The error, unused.
 * @param void *context
 *   The description that gets it.
 *
 * @return enum csv_status
 *   CSV_OK always.
 */
static enum csv_status describe_row(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)error;
  struct description *description = context;
  describe_record(description, row);
  return CSV_OK;
}

/**
 * Take a row without looking at it.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param struct csv_error *error
 *   The error, unused.
 * @param void *context
 *   The context. It has to be NULL.
 *
 * @return enum csv_status
 *   CSV_OK when the context is NULL; otherwise CSV_CALLBACK_FAILED.
 */
static enum csv_status ignore_row(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)row;
  (void)error;
  return (context == NULL) ? CSV_OK : CSV_CALLBACK_FAILED;
}

/**
 * Count a call, and refuse the row with a reason.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param struct csv_error *error
 *   Receives the reason.
 * @param void *context
 *   The number of calls, a size_t.
 *
 * @return enum csv_status
 *   CSV_CALLBACK_FAILED always.
 */
static enum csv_status refuse_row(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)row;
  size_t *call_count = context;
  (*call_count)++;
  return csv_refuse_row(error, "the visitor refuses this row");
}

/**
 * Count a call, and refuse the row without a reason.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param struct csv_error *error
 *   The error, unused.
 * @param void *context
 *   The number of calls, a size_t.
 *
 * @return enum csv_status
 *   CSV_CALLBACK_FAILED always.
 */
static enum csv_status refuse_row_quietly(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)row;
  (void)error;
  size_t *call_count = context;
  (*call_count)++;
  return CSV_CALLBACK_FAILED;
}

/**
 * Count a call, and refuse the row with another number than 1.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param struct csv_error *error
 *   The error, unused.
 * @param void *context
 *   The number of calls, a size_t.
 *
 * @return enum csv_status
 *   A number that is no status.
 */
static enum csv_status refuse_row_with_minus_one(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)row;
  (void)error;
  size_t *call_count = context;
  (*call_count)++;
  return (enum csv_status)-1;
}

/**
 * Count a call, take the first row, and refuse the second one with a reason.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param struct csv_error *error
 *   Receives the reason.
 * @param void *context
 *   The number of calls, a size_t.
 *
 * @return enum csv_status
 *   CSV_OK for the first row; CSV_NO_MEMORY for the second.
 */
static enum csv_status refuse_second_row(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)row;
  size_t *call_count = context;
  (*call_count)++;
  if (*call_count == 1) {
    return CSV_OK;
  }

  // The line and the numbers are the table's. What stands here doesn't count.
  *error = (struct csv_error){.status = CSV_OK, .line = 77, .system_error = 7, .reason = "the second row is refused"};
  return CSV_NO_MEMORY;
}

/**
 * Count a call, and take the row, but write a reason.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param struct csv_error *error
 *   Receives the reason.
 * @param void *context
 *   The number of calls, a size_t.
 *
 * @return enum csv_status
 *   CSV_OK always.
 */
static enum csv_status take_row_with_a_reason(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)row;
  size_t *call_count = context;
  (*call_count)++;
  *error = (struct csv_error){.status = CSV_WRONG_FORM, .line = 77, .system_error = 7, .reason = "ignored"};
  return CSV_OK;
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
 * @param struct csv_error *error
 *   Receives the reason.
 * @param void *context
 *   The context, unused.
 *
 * @return enum csv_status
 *   CSV_CALLBACK_FAILED always.
 */
static enum csv_status fill_whole_reason(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)row;
  (void)context;
  memset(error->reason, 'x', sizeof(error->reason));
  return CSV_CALLBACK_FAILED;
}

/**
 * Refuse a row with a reason that snprintf() cuts, in the middle of a character too.
 *
 * @param const struct csv_record *row
 *   The row, unused.
 * @param struct csv_error *error
 *   Receives the reason.
 * @param void *context
 *   The struct long_reason.
 *
 * @return enum csv_status
 *   CSV_CALLBACK_FAILED always.
 */
static enum csv_status refuse_at_length(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)row;
  const struct long_reason *long_reason = context;
  size_t size = strlen(long_reason->character);
  for (size_t i = 0; i < CSV_REASON_SIZE - 1; i++) {
    error->reason[i] = (i < long_reason->letter_count) ? 'x' : long_reason->character[(i - long_reason->letter_count) % size];
  }
  return CSV_CALLBACK_FAILED;
}

/**
 * A row whose field has a control character, and the reason that shows it.
 */
struct shown_field {

  /**
   * What the character is.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The table.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * The field of its only row, as the visitor has to get it.
   *
   * @var const char *field.
   */
  const char *field;

  /**
   * The text of the error.
   *
   * @var const char *error.
   */
  const char *error;
};

/**
 * Refuse a row with a reason that shows its field, when the field is the expected one.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param struct csv_error *error
 *   Receives the reason.
 * @param void *context
 *   The field that the row has, a const char.
 *
 * @return enum csv_status
 *   CSV_CALLBACK_FAILED always.
 */
static enum csv_status show_field(const struct csv_record *row, struct csv_error *error, void *context) {
  const char *expected = context;
  if (strcmp(row->fields[0], expected) != 0) {
    return csv_refuse_row(error, "the field isn't the one of the file");
  }
  str_format_text(error->reason, sizeof(error->reason), "the city '%s' isn't known", row->fields[0]);
  return CSV_CALLBACK_FAILED;
}

/**
 * Compare the row of the long table with what was written.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param struct csv_error *error
 *   The error, unused.
 * @param void *context
 *   The number of rows that came back as they were, a size_t.
 *
 * @return enum csv_status
 *   CSV_OK always.
 */
static enum csv_status count_long_row(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)error;
  if (row->lengths[0] != LONG_FIELD_LENGTH || strcmp(row->fields[1], "Ecuador") != 0) {
    return CSV_OK;
  }
  for (size_t i = 0; i < LONG_FIELD_LENGTH; i++) {
    if (row->fields[0][i] != make_long_byte(i)) {
      return CSV_OK;
    }
  }
  size_t *right_count = context;
  (*right_count)++;
  return CSV_OK;
}

/**
 * Take a row of the damaged table, when it has the right number of fields.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param struct csv_error *error
 *   The error, unused.
 * @param void *context
 *   The number of rows with another number of fields, a size_t.
 *
 * @return enum csv_status
 *   CSV_OK always.
 */
static enum csv_status count_wrong_row(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)error;
  size_t *wrong_count = context;
  *wrong_count += (row->field_count == DAMAGED_COLUMN_COUNT) ? 0 : 1;
  return CSV_OK;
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
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_table(const struct table_case *table_case, const struct csv_format *format) {
  struct description description;
  start_description(&description);
  const struct csv_table table = {.columns = table_case->columns, .column_count = table_case->column_count, .visit_row = describe_row, .context = &description, .format = format};
  struct table_result result = read_text(table_case->text, &table);
  bool is_as_expected = is_result(&result, table_case->status, table_case->error) && strcmp(description.text, table_case->expected) == 0;
  return unit_test_report(SUBJECT, table_case->name, is_as_expected);
}

/**
 * Read each table, and one in a format of its own.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_tables(void) {
  static const struct table_case semicolon_case = {"a semicolon and another quote", "city;country\n'Quito;1';\"Ecuador\"\n", city_columns, 2, "2[Quito;1][\"Ecuador\"]", CSV_OK, ""};
  size_t failures = check_table(&semicolon_case, &semicolon_format);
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
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_refused_table(FILE *stream, const struct refused_table *refused) {
  struct table_result result = read_stream(stream, &refused->table);
  bool is_as_expected = is_result(&result, CSV_BAD_ARGUMENT, refused->error);
  return unit_test_report(SUBJECT, refused->name, is_as_expected);
}

/**
 * Leave out each of the three arguments.
 *
 * @param FILE *stream
 *   A file with a right table.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_missing_arguments(FILE *stream) {
  struct table_result result = read_stream(NULL, &city_table);
  bool is_as_expected = is_result(&result, CSV_BAD_ARGUMENT, "the stream is NULL");
  size_t failures = unit_test_report(SUBJECT, "the stream is NULL", is_as_expected);
  result = read_stream(stream, NULL);
  is_as_expected = is_result(&result, CSV_BAD_ARGUMENT, "the table is NULL");
  failures += unit_test_report(SUBJECT, "the table is NULL", is_as_expected);
  enum csv_status status = csv_read_table(NULL, &city_table, NULL);
  return failures + unit_test_report(SUBJECT, "the stream and the error are NULL", status == CSV_BAD_ARGUMENT);
}

/**
 * Check the arguments that csv_read_table() refuses, and that it reads nothing then.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_refused_arguments(void) {
  FILE *stream = open_text("city,country\nQuito,Ecuador\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  size_t failures = check_missing_arguments(stream);
  for (size_t i = 0; i < sizeof(refused_tables) / sizeof(refused_tables[0]); i++) {
    failures += check_refused_table(stream, &refused_tables[i]);
  }
  int first_byte = fgetc(stream);
  failures += unit_test_report(SUBJECT, "nothing is read when an argument is refused", first_byte == 'c');
  fclose(stream);
  return failures;
}

/**
 * Check what comes of a row that is refused, and of a reason for a row that is taken.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_visitors(void) {
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(visitor_cases) / sizeof(visitor_cases[0]); i++) {
    size_t call_count = 0;
    const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = visitor_cases[i].visit_row, .context = &call_count};
    struct table_result result = read_text("city,country\nQuito,Ecuador\nLima,Peru\nCusco,Peru\n", &table);
    enum csv_status status = (visitor_cases[i].error[0] == '\0') ? CSV_OK : CSV_CALLBACK_FAILED;
    bool is_as_expected = is_result(&result, status, visitor_cases[i].error) && call_count == visitor_cases[i].call_count;
    failures += unit_test_report(SUBJECT, visitor_cases[i].name, is_as_expected);
  }
  return failures;
}

/**
 * Check reasons that show a field with a control character. The visitor gets the field as it is in
 * the file, and only the reason is changed.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_shown_fields(void) {
  static const struct shown_field cases[] = {
    {"a reason with a line break is one line", "city,country\n\"a\nError: b\",x\n", "a\nError: b", "line 2: the city 'a Error: b' isn't known"},
    {"a reason without the sequence that clears the screen", "city,country\na\x1b[2Jb,x\n", "a\x1b[2Jb", "line 2: the city 'a [2Jb' isn't known"},
    {"a reason without a control character of two bytes", "city,country\na\xC2\x9B" "2Jb,x\n", "a\xC2\x9B" "2Jb", "line 2: the city 'a 2Jb' isn't known"},
    {"a reason keeps every other character", "city,country\n\xC3\xA9\xC2\xA0~,x\n", "\xC3\xA9\xC2\xA0~", "line 2: the city '\xC3\xA9\xC2\xA0~' isn't known"},
  };
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    char field[20];
    (void)snprintf(field, sizeof(field), "%s", cases[i].field); // It fits: the longest one has 10 bytes.
    const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = show_field, .context = field};
    struct table_result result = read_text(cases[i].text, &table);
    bool is_as_expected = is_result(&result, CSV_CALLBACK_FAILED, cases[i].error);
    failures += unit_test_report(SUBJECT, cases[i].name, is_as_expected);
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
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_limit(size_t max_record_size, const char *text, const char *error, const char *name) {
  struct csv_table table = city_table;
  table.max_record_size = max_record_size;
  struct table_result result = read_text(text, &table);
  enum csv_status status = (error[0] == '\0') ? CSV_OK : CSV_TOO_LARGE;
  bool is_as_expected = is_result(&result, status, error);
  return unit_test_report(SUBJECT, name, is_as_expected);
}

/**
 * Check the limit for the size of a record. The header has 12 bytes, and the row 13.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_limits(void) {
  size_t failures = check_limit(13, "city,country\nQuito,Ecuador\n", "", "a limit that is the size of the row");
  failures += check_limit(12, "city,country\nQuito,Ecuador\n", "line 2: the record that starts here is larger than 12 bytes", "a limit that is one byte too small for the row");
  failures += check_limit(20, "city,country\n\"Quito,Ecuador\nLima,Peru\nCusco,Peru\n", "line 2: the record that starts here is larger than 20 bytes", "a limit, and a quote that never closes");
  return failures;
}

/**
 * Write a table with one long field.
 *
 * @param FILE *stream
 *   Receives the table, and stands at its start afterwards.
 * @param size_t field_length
 *   The length of the field. The row has eight bytes more.
 *
 * @return int
 *   0 on success; otherwise another number.
 */
static int write_long_table(FILE *stream, size_t field_length) {
  fputs("city,country\n", stream);
  for (size_t i = 0; i < field_length; i++) {
    char byte = make_long_byte(i);
    fputc(byte, stream);
  }
  fputs(",Ecuador\n", stream);
  return fseek(stream, 0, SEEK_SET);
}

/**
 * Read a table with a row at the limit that it has without one of its own.
 *
 * @param const struct large_row *row
 *   The row and its limit.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_large_row(const struct large_row *row) {
  FILE *stream = open_text("");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  size_t rest_length = strlen(",Ecuador");
  int write_status = write_long_table(stream, row->row_size - rest_length);
  struct csv_table table = city_table;
  table.max_record_size = row->max_record_size;
  struct table_result result = read_stream(stream, &table);
  fclose(stream);
  bool is_as_expected = write_status == 0 && is_result(&result, row->status, row->error);
  return unit_test_report(SUBJECT, row->name, is_as_expected);
}

/**
 * Read each of the large rows.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_large_rows(void) {
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(large_rows) / sizeof(large_rows[0]); i++) {
    failures += check_large_row(&large_rows[i]);
  }
  return failures;
}

/**
 * Check that a table without a limit takes a row of any size, and gives each of its bytes.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_missing_limit(void) {
  FILE *stream = open_text("");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  int write_status = write_long_table(stream, LONG_FIELD_LENGTH);
  size_t right_count = 0;
  const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = count_long_row, .context = &right_count, .max_record_size = CSV_NO_LIMIT};
  struct table_result result = read_stream(stream, &table);
  fclose(stream);
  bool is_as_expected = write_status == 0 && right_count == 1 && is_result(&result, CSV_OK, "");
  return unit_test_report(SUBJECT, "without a limit, a field of 1,000,000 bytes is read", is_as_expected);
}

/**
 * Check that a table isn't read from a stream with an error from before.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_old_error(void) {
  size_t call_count = 0;
  const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = take_row_with_a_reason, .context = &call_count};
  FILE *stream = open_text_with_error("city,country\nQuito,Ecuador\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a pipe can't be made", false);
  }
  struct table_result result = read_stream(stream, &table);
  fclose(stream);
  bool is_as_expected = is_result(&result, CSV_READ_FAILED, "line 1: the file can't be read") && call_count == 0;
  return unit_test_report(SUBJECT, "a stream with an old error gives no row", is_as_expected);
}

/**
 * Check that a table isn't read from a stream that was set to wide characters.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_wide_stream(void) {
  size_t call_count = 0;
  const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = take_row_with_a_reason, .context = &call_count};

  // Nobody has used this stream yet, so it can still be set.
  FILE *stream = unit_test_open_pipe("city,country\nQuito,Ecuador\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a pipe can't be made", false);
  }
  int orientation = fwide(stream, 1);
  struct table_result result = read_stream(stream, &table);
  fclose(stream);
  bool is_as_expected = is_result(&result, CSV_BAD_ARGUMENT, "the stream was set to wide characters") && call_count == 0;
  return unit_test_report(SUBJECT, "a stream that was set to wide characters gives no row", orientation > 0 && is_as_expected);
}

/**
 * Check that a reason ends in its room, also when the visitor left no zero byte.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_reason_without_an_end(void) {
  FILE *stream = open_text("city,country\nQuito,Ecuador\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  struct csv_table table = city_table;
  table.visit_row = fill_whole_reason;
  struct csv_error error = {.status = CSV_OK};
  enum csv_status status = csv_read_table(stream, &table, &error);
  fclose(stream);
  const char *end = memchr(error.reason, '\0', sizeof(error.reason));
  bool is_as_expected = status == CSV_CALLBACK_FAILED && end == &error.reason[CSV_REASON_SIZE - 1];
  return unit_test_report(SUBJECT, "a reason that fills the room gets its end", is_as_expected);
}

/**
 * Check one long reason: only whole characters are left of it.
 *
 * @param struct long_reason *long_reason
 *   The reason.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_long_reason(struct long_reason *long_reason) {
  const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = refuse_at_length, .context = long_reason};
  struct table_result result = read_text("city,country\nQuito,Ecuador\n", &table);
  size_t size = strlen(long_reason->character);
  size_t character_count = (CSV_REASON_SIZE - 1 - long_reason->letter_count) / size;
  char expected[CSV_REASON_SIZE] = "";
  memset(expected, 'x', long_reason->letter_count);
  for (size_t i = 0; i < character_count; i++) {
    memcpy(expected + long_reason->letter_count + (i * size), long_reason->character, size);
  }
  bool is_as_expected = result.status == CSV_CALLBACK_FAILED && result.error.line == 2 && strcmp(result.error.reason, expected) == 0;
  char name[150];

  // It fits, with two small numbers.
  (void)snprintf(name, sizeof(name), "a long reason with characters of %zu bytes after %zu letters ends with a whole one", size, long_reason->letter_count);
  return unit_test_report(SUBJECT, name, is_as_expected);
}

/**
 * Check long reasons with characters of 1 to 4 bytes, cut at each place inside them.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_long_reasons(void) {
  static const char *const characters[] = {"a", "\xC3\xA9", "\xE2\x82\xAC", "\xF0\x9F\x98\x80"};
  size_t failures = 0;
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
 * @return size_t
 *   0 when the reason shows both as it should, otherwise 1.
 */
static size_t check_long_name(const struct long_name *found, const struct long_name *expected, const char *name) {
  char text[CSV_REASON_SIZE];
  (void)snprintf(text, sizeof(text), "%s\n", found->name); // It fits: no name has 100 bytes.
  const char *columns[] = {expected->name};
  const struct csv_table table = {.columns = columns, .column_count = 1, .visit_row = ignore_row};
  FILE *stream = unit_test_open_text(text);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  struct table_result result = read_stream(stream, &table);
  fclose(stream);
  char expected_reason[CSV_ERROR_TEXT_SIZE];

  // It fits, as the reason of the library does.
  (void)snprintf(expected_reason, sizeof(expected_reason), "line 1: the header field 1 is \"%s\", and \"%s\" is expected", found->shown, expected->shown);
  bool is_as_expected = is_result(&result, CSV_WRONG_HEADER, expected_reason);
  return unit_test_report(SUBJECT, name, is_as_expected);
}

/**
 * Check a header whose names are too long for a reason: each one is cut at a whole character, and
 * fills its room otherwise.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_long_names(void) {
  static const struct long_name half_character = {.name = LETTERS_78 "\xC3\xA9y", .shown = LETTERS_78};
  static const struct long_name letters = {.name = LETTERS_78 "efg", .shown = LETTERS_78 "e"};
  size_t failures = check_long_name(&half_character, &letters, "a long name in a header is cut at a whole character");
  failures += check_long_name(&letters, &half_character, "a long expected name is cut at a whole character");
  return failures;
}

/**
 * Check a table that asks for the line break of its last line.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_endings(void) {
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(ending_cases) / sizeof(ending_cases[0]); i++) {
    size_t call_count = 0;
    const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = take_row_with_a_reason, .context = &call_count, .needs_last_line_break = true};
    struct table_result result = read_text(ending_cases[i].text, &table);
    bool is_as_expected = is_result(&result, ending_cases[i].status, ending_cases[i].error) && call_count == ending_cases[i].call_count;
    failures += unit_test_report(SUBJECT, ending_cases[i].name, is_as_expected);
  }
  return failures;
}

/**
 * Cut a table off at each of its bytes: only a copy that ends with a line is taken.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_cut_tables(void) {
  static const char text[] = "city,country\nQuito,Ecuador\nLima,Peru\n";
  size_t wrong_count = 0;
  size_t line_count = 0;
  for (size_t length = 1; length < sizeof(text); length++) {
    char copy[sizeof(text)] = "";
    memcpy(copy, text, length);
    bool is_whole = (text[length - 1] == '\n');
    line_count += is_whole ? 1 : 0;
    size_t call_count = 0;
    const struct csv_table table = {.columns = city_columns, .column_count = 2, .visit_row = take_row_with_a_reason, .context = &call_count, .needs_last_line_break = true};
    struct table_result result = read_text(copy, &table);
    enum csv_status expected_status = is_whole ? CSV_OK : CSV_OPEN_LINE;
    size_t expected_count = (line_count == 0) ? 0 : line_count - 1;
    wrong_count += (result.status == expected_status && call_count == expected_count) ? 0 : 1;
  }
  return unit_test_report(SUBJECT, "a table cut off at any byte is refused, unless a line ends there", wrong_count == 0);
}

/**
 * Read a table without a context, and use its file afterwards.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_file_after_the_table(void) {
  FILE *stream = open_text("city,country\nQuito,Ecuador\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  struct table_result result = read_stream(stream, &city_table);
  bool is_as_expected = is_result(&result, CSV_OK, "");
  size_t failures = unit_test_report(SUBJECT, "the context is NULL", is_as_expected);
  int seek_status = fseek(stream, 0, SEEK_SET);
  int first_byte = fgetc(stream);
  failures += unit_test_report(SUBJECT, "the stream stays open", seek_status == 0 && first_byte == 'c');
  seek_status = fseek(stream, 0, SEEK_SET);
  enum csv_status status = csv_read_table(stream, &city_table, NULL);
  failures += unit_test_report(SUBJECT, "the error is NULL, and the table is right", seek_status == 0 && status == CSV_OK);

  // This visitor writes into its error, so it has to get one here too.
  struct csv_table table = city_table;
  table.visit_row = fill_whole_reason;
  seek_status = fseek(stream, 0, SEEK_SET);
  status = csv_read_table(stream, &table, NULL);
  fclose(stream);
  return failures + unit_test_report(SUBJECT, "the error is NULL, and a row is refused", seek_status == 0 && status == CSV_CALLBACK_FAILED);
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
 * @return bool
 *   True when the copy was read as it should be.
 */
static bool is_damaged_copy_right(const char *text, size_t length, void *context) {
  (void)context;
  FILE *stream = unit_test_open_bytes(text, length);
  if (stream == NULL) {
    return false;
  }
  size_t wrong_count = 0;
  const struct csv_table table = {.columns = city_note_columns, .column_count = DAMAGED_COLUMN_COUNT, .visit_row = count_wrong_row, .context = &wrong_count};
  struct table_result result = read_stream(stream, &table);
  fclose(stream);
  static const char header_start[] = "line 1: the header ";
  bool is_header_wrong = (strncmp(result.text, header_start, sizeof(header_start) - 1) == 0);
  enum csv_status refused_status = is_header_wrong ? CSV_WRONG_HEADER : CSV_WRONG_FORM;
  enum csv_status expected_status = (result.text[0] == '\0') ? CSV_OK : refused_status;
  return wrong_count == 0 && result.status == expected_status;
}

/** {@inheritdoc} */
size_t run_read_table_unit_tests(void) {
  size_t failures = check_tables();
  failures += check_refused_arguments();
  failures += check_visitors();
  failures += check_limits();
  failures += check_missing_limit();
  failures += check_large_rows();
  failures += check_old_error();
  failures += check_wide_stream();
  failures += check_shown_fields();
  failures += check_reason_without_an_end();
  failures += check_long_reasons();
  failures += check_long_names();
  failures += check_endings();
  failures += check_cut_tables();
  failures += check_file_after_the_table();
  failures += unit_test_damaged_texts("every damaged copy of a table, read as a table", damaged_table, damaged_table_length, is_damaged_copy_right, NULL);
  return failures;
}
