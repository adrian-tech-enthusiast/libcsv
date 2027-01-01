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
 * @file reader_unit_tests.c
 * @brief The tests of the reader: its texts, its limits and its errors.
 */

/**
 * close() and write() are functions of POSIX.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>
#include <state_machine_check.h>
#include <test.h>
#include <test_damaged_texts.h>
#include <test_files.h>
#include "../src/reader.h"
#include "../src/rules.h"
#include "files.h"
#include "reader_unit_tests.h"
#include "reading.h"
#include "text_cases.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "csv_read_record()"

/**
 * How many sizes of a block each text is read in.
 */
#define BLOCK_SIZE_COUNT 5

/**
 * Opens a stream that gives a text.
 */
typedef FILE* (*open_text_function)(const char *text, size_t length);

/**
 * From where the texts of a table come.
 */
struct text_source {

  /**
   * What is checked, for the lines that are printed.
   *
   * @var const char *subject.
   */
  const char *subject;

  /**
   * Opens the stream to read from.
   *
   * @var open_text_function open_stream.
   */
  open_text_function open_stream;
};

/**
 * A text, read with a limit.
 */
struct limited_text {

  /**
   * The most bytes a record may take.
   *
   * @var size_t max_record_size.
   */
  size_t max_record_size;

  /**
   * The text, and what a reader finds in it.
   *
   * @var struct text_case text.
   */
  struct text_case text;

  /**
   * The kind of the refusal; CSV_OK when the text is read to its end.
   *
   * @var enum csv_status status.
   */
  enum csv_status status;
};

/**
 * A text, and when a reader says that its last line has no line break.
 */
struct open_line_case {

  /**
   * What the text shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The text.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * What csv_reader_has_open_line() gives: before the first record, behind each one, and behind
   * the last answer.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * The changes that no caller can see. All are about a line break that is skipped,
 * because it is in no field.
 *
 * Added to a field, it is in none that ends: the record ends here, or an LF has to
 * follow. Taken as an opening quote, it leaves its line as the one to name for a quote
 * that never closes. But such a quote comes later, and leaves its own line.
 */
static const struct state_machine_change quiet_changes[] = {
  {CSV_STATE_RECORD_START, CSV_KIND_CARRIAGE_RETURN, {CSV_ACTION_ADD, CSV_STATE_LINE_END}},
  {CSV_STATE_RECORD_START, CSV_KIND_CARRIAGE_RETURN, {CSV_ACTION_OPEN_QUOTE, CSV_STATE_LINE_END}},
  {CSV_STATE_RECORD_START, CSV_KIND_LINE_FEED, {CSV_ACTION_ADD, CSV_STATE_RECORD_START}},
  {CSV_STATE_RECORD_START, CSV_KIND_LINE_FEED, {CSV_ACTION_OPEN_QUOTE, CSV_STATE_RECORD_START}},
  {CSV_STATE_LINE_END, CSV_KIND_LINE_FEED, {CSV_ACTION_ADD, CSV_STATE_RECORD_START}},
  {CSV_STATE_LINE_END, CSV_KIND_LINE_FEED, {CSV_ACTION_OPEN_QUOTE, CSV_STATE_RECORD_START}},
};

/**
 * The sizes of the blocks that each text is read in. The small ones end a block
 * at every place of a record; the last one is the size that programs get.
 */
static const size_t block_sizes[BLOCK_SIZE_COUNT] = {1, 2, 3, 7, 16384};

/**
 * Records of exactly the limit, and of one byte more.
 */
static const struct limited_text limited_texts[] = {
  {4, {"the limit, and an LF", NULL, "abcd\nefgh\n", 2, "1[abcd] 2[efgh]", ""}, CSV_OK},
  {4, {"the limit, and a CRLF", NULL, "abcd\r\nefgh\r\n", 2, "1[abcd] 2[efgh]", ""}, CSV_OK},
  {4, {"the limit, and no line break", NULL, "abcd", 1, "1[abcd]", ""}, CSV_OK},
  {4, {"the limit, and a CR at the end", NULL, "abcd\r", 1, "1[abcd]", ""}, CSV_OK},
  {4, {"the limit with delimiters", NULL, "a,b,\n", 1, "1[a][b][]", ""}, CSV_OK},
  {4, {"the limit with quotes, and a CRLF", NULL, "\"ab\"\r\n", 1, "1[ab]", ""}, CSV_OK},
  {6, {"the limit with a CRLF in quotes", NULL, "\"a\r\nb\"\r\n", 1, "1[a\r\nb]", ""}, CSV_OK},
  {4, {"the limit after a byte-order mark", NULL, "\xEF\xBB\xBFzbcd\n", 1, "1[zbcd]", ""}, CSV_OK},
  {1, {"a limit of one byte", NULL, "a\n\nb\n", 3, "1[a] 2 3[b]", ""}, CSV_OK},
  {4, {"one byte more, and an LF", NULL, "abcde\n", 0, "", "line 1: the record that starts here is larger than 4 bytes"}, CSV_TOO_LARGE},
  {4, {"one byte more, and a CRLF", NULL, "abcde\r\n", 0, "", "line 1: the record that starts here is larger than 4 bytes"}, CSV_TOO_LARGE},
  {4, {"one byte more, and no line break", NULL, "abcde", 0, "", "line 1: the record that starts here is larger than 4 bytes"}, CSV_TOO_LARGE},
  {4, {"a delimiter more", NULL, "abcd,\n", 0, "", "line 1: the record that starts here is larger than 4 bytes"}, CSV_TOO_LARGE},
  {3, {"a closing quote more", NULL, "\"ab\"\n", 0, "", "line 1: the record that starts here is larger than 3 bytes"}, CSV_TOO_LARGE},
  {5, {"a CRLF in quotes counts", NULL, "\"a\r\nb\"\r\n", 0, "", "line 1: the record that starts here is larger than 5 bytes"}, CSV_TOO_LARGE},
  {4, {"one byte more in the second record", NULL, "a\nabcde\nb\n", 1, "1[a]", "line 2: the record that starts here is larger than 4 bytes"}, CSV_TOO_LARGE},
  {6, {"the first line of a large record", NULL, "a\n\"b\nc\nd\"\n", 1, "1[a]", "line 2: the record that starts here is larger than 6 bytes"}, CSV_TOO_LARGE},
  {CSV_NO_LIMIT, {"CSV_NO_LIMIT is no limit", NULL, "abcd\nefgh", 2, "1[abcd] 2[efgh]", ""}, CSV_OK},
  {4, {"a CR without an LF at the limit", NULL, "abcd\re", 0, "", "line 1: a CR has no LF after it"}, CSV_WRONG_FORM},
};

/**
 * What a file gives before it is lost.
 */
static const struct limited_text lost_files[] = {
  {CSV_NO_LIMIT, {"the file can't be read inside a record", NULL, "a\nb", 1, "1[a]", "line 2: the file can't be read"}, CSV_READ_FAILED},
  {CSV_NO_LIMIT, {"the file can't be read on the second line of a record", NULL, "\"a\nb", 0, "", "line 2: the file can't be read"}, CSV_READ_FAILED},
  {CSV_NO_LIMIT, {"the file can't be read between two records", NULL, "a\n", 1, "1[a]", "line 2: the file can't be read"}, CSV_READ_FAILED},
};

/**
 * Files with and without a line break behind their last line.
 */
static const struct open_line_case open_line_cases[] = {
  {"a line break at the end", "a\nb\n", "0000"},
  {"a CRLF at the end", "a\r\nb\r\n", "0000"},
  {"no line break at the end", "a\nb", "0011"},
  {"a CR alone at the end", "a\r\nb\r", "0011"},
  {"a line break inside the last field, and none behind it", "a\n\"b\nc\"", "0011"},
  {"a delimiter at the end", "a,", "011"},
  {"an empty line at the end", "a\n\n", "0000"},
  {"an empty file", "", "00"},
  {"a byte-order mark alone", "\xEF\xBB\xBF", "00"},
  {"a last record that is refused", "a\n\"b", "000"},
};

/**
 * Tell whether a reader gives what a text holds, and stays at its end.
 *
 * @param struct csv_reader *reader
 *   The reader, at the start of the text.
 * @param const struct text_case *text_case
 *   The text, and what a reader finds in it.
 * @param enum csv_status status
 *   The kind of its refusal, or CSV_OK.
 *
 * @return bool
 *   True when the records, the last answer and its error are the ones expected.
 */
static bool gives_records(struct csv_reader *reader, const struct text_case *text_case, enum csv_status status) {
  struct reading reading;
  read_to_end(reader, NULL, &reading);

  // The sentence of an end is the empty text.
  char text[CSV_ERROR_TEXT_SIZE];
  csv_error_text(&reading.error, text);
  bool is_right = is_ended(reader, &reading) && reading.record_count == text_case->record_count && reading.error.status == status;
  return is_right && strcmp(text, text_case->error) == 0 && strcmp(reading.description.text, text_case->expected) == 0;
}

/**
 * Give the kind of the refusal of a text of the shared table. None of them has a limit or a file
 * that is lost, so each refusal is about the form.
 *
 * @param const struct text_case *text_case
 *   The text, and what a reader finds in it.
 *
 * @return enum csv_status
 *   CSV_WRONG_FORM when the text is refused; otherwise CSV_OK.
 */
static enum csv_status find_expected_status(const struct text_case *text_case) {
  return (text_case->error[0] == '\0') ? CSV_OK : CSV_WRONG_FORM;
}

/**
 * Tell whether a stream gives what a text holds, in blocks of one size.
 *
 * @param FILE *stream
 *   The stream, at its start.
 * @param const struct limited_text *limited
 *   The text, and its limit.
 * @param size_t block_size
 *   The number of bytes to read at a time.
 *
 * @return bool
 *   True when it does; otherwise the reason that was given is printed.
 */
static bool gives_records_in_blocks(FILE *stream, const struct limited_text *limited, size_t block_size) {
  struct csv_reader *reader = csv_internal_reader_create(stream, limited->text.format, limited->max_record_size, block_size, NULL);
  bool is_as_expected = gives_records(reader, &limited->text, limited->status);
  if (!is_as_expected) {
    const struct csv_record *record = NULL;
    struct csv_error error;
    enum csv_record_status status = csv_read_record(reader, &record, &error);
    printf("Wrong in blocks of %zu bytes: the last answer is %d, for line %zu: \"%s\".\n", block_size, (int)status, error.line, error.reason);
  }
  csv_reader_destroy(&reader);
  return is_as_expected;
}

/**
 * Read a text in blocks of each size.
 *
 * @param const struct limited_text *limited
 *   The text, and its limit.
 * @param const struct text_source *source
 *   From where the text comes.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_text(const struct limited_text *limited, const struct text_source *source) {
  char bytes[MAX_TEXT_LENGTH];
  size_t length = copy_case_text(limited->text.text, bytes, sizeof(bytes));
  if (length > sizeof(bytes)) {
    return unit_test_report(source->subject, "a text is too long for these tests", false);
  }
  size_t right_count = 0;
  for (size_t i = 0; i < BLOCK_SIZE_COUNT; i++) {
    FILE *stream = source->open_stream(bytes, length);
    if (stream == NULL) {
      return unit_test_report(source->subject, "a text can't be opened", false);
    }
    right_count += gives_records_in_blocks(stream, limited, block_sizes[i]) ? 1 : 0;
    fclose(stream);
  }
  return unit_test_report(source->subject, limited->text.name, right_count == BLOCK_SIZE_COUNT);
}

/**
 * Read each text of the shared table, without a limit.
 *
 * @param const struct text_source *source
 *   From where the texts come.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_texts(const struct text_source *source) {
  size_t failures = 0;
  for (size_t i = 0; i < text_case_count; i++) {
    enum csv_status status = find_expected_status(&text_cases[i]);
    const struct limited_text limited = {.max_record_size = CSV_NO_LIMIT, .text = text_cases[i], .status = status};
    failures += check_text(&limited, source);
  }
  return failures;
}

/**
 * Read each text of the limits' table.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_limits(void) {
  static const struct text_source file = {"csv_read_record() with a limit", unit_test_open_bytes};
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(limited_texts) / sizeof(limited_texts[0]); i++) {
    failures += check_text(&limited_texts[i], &file);
  }
  return failures;
}

/**
 * Tell whether a reader answers as it should when it is asked for an open line.
 *
 * @param struct csv_reader *reader
 *   The reader, at the start of the text.
 * @param const char *expected
 *   The answers expected, one digit each.
 *
 * @return bool
 *   True when they are the same; otherwise the answers are printed.
 */
static bool has_open_line_when_expected(struct csv_reader *reader, const char *expected) {
  char answers[MAX_TEXT_LENGTH] = "";
  size_t answer_count = 0;
  enum csv_record_status status = CSV_RECORD;
  while (status == CSV_RECORD && answer_count < sizeof(answers) - 2) {
    answers[answer_count] = csv_reader_has_open_line(reader) ? '1' : '0';
    answer_count++;
    const struct csv_record *record = NULL;
    status = csv_read_record(reader, &record, NULL);
  }
  answers[answer_count] = csv_reader_has_open_line(reader) ? '1' : '0';
  if (strcmp(answers, expected) == 0) {
    return true;
  }
  printf("The answers are %s, and not %s.\n", answers, expected);
  return false;
}

/**
 * Ask for an open line at each place of a file, and without a reader.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_open_lines(void) {
  bool has_open_line = csv_reader_has_open_line(NULL);
  size_t failures = unit_test_report("csv_reader_has_open_line()", "the reader is NULL", !has_open_line);
  for (size_t i = 0; i < sizeof(open_line_cases) / sizeof(open_line_cases[0]); i++) {
    FILE *stream = open_text(open_line_cases[i].text);
    if (stream == NULL) {
      return failures + unit_test_report("csv_reader_has_open_line()", "a temporary file can't be made", false);
    }
    struct csv_reader *reader = csv_reader_create(stream, NULL, CSV_NO_LIMIT, NULL);
    bool is_as_expected = has_open_line_when_expected(reader, open_line_cases[i].expected);
    failures += unit_test_report("csv_reader_has_open_line()", open_line_cases[i].name, is_as_expected);
    csv_reader_destroy(&reader);
    fclose(stream);
  }
  return failures;
}

/**
 * Tell whether a text is read as it should, with another table of the parser.
 *
 * @param const struct text_case *text_case
 *   The text, and what a reader finds in it.
 * @param const struct state_machine *machine
 *   The parser's table.
 *
 * @return bool
 *   True when it is.
 */
static bool is_text_right(const struct text_case *text_case, const struct state_machine *machine) {
  FILE *stream = open_text(text_case->text);
  if (stream == NULL) {
    return false;
  }
  bool is_right = false;
  struct csv_reader *reader = csv_reader_create(stream, text_case->format, CSV_NO_LIMIT, NULL);
  if (reader != NULL) {
    reader->parser.machine = machine;
    enum csv_status status = find_expected_status(text_case);
    is_right = gives_records(reader, text_case, status);
  }
  csv_reader_destroy(&reader);
  fclose(stream);
  return is_right;
}

/**
 * Tell whether every text of the shared table is read as it should, with another table
 * of the parser.
 *
 * @param const struct state_machine *machine
 *   The parser's table.
 * @param void *context
 *   Unused.
 *
 * @return bool
 *   True when each one is.
 */
static bool are_texts_right(const struct state_machine *machine, void *context) {
  (void)context;
  for (size_t i = 0; i < text_case_count; i++) {
    if (!is_text_right(&text_cases[i], machine)) {
      return false;
    }
  }
  return true;
}

/**
 * Change each entry of the parser's table in every way.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_changed_tables(void) {
  bool is_right = are_texts_right(&csv_internal_machine, NULL);
  size_t failures = unit_test_report("csv_internal_machine", "every text, with the table as it is", is_right);
  const struct state_machine_trial trial = {.passes = are_texts_right, .quiet_changes = quiet_changes, .quiet_count = sizeof(quiet_changes) / sizeof(quiet_changes[0])};
  struct state_machine_transition room[CSV_STATE_COUNT][CSV_KIND_COUNT];
  struct state_machine_finding finding = state_machine_try_changes(&csv_internal_machine, &trial, &room[0][0], sizeof(room));
  if (finding.status != STATE_MACHINE_OK) {
    const char *text = state_machine_status_text(finding.status);
    printf("State %zu, kind %zu, action %d, next state %zu: %s\n", finding.state, finding.event, finding.transition.action, finding.transition.next_state, text);
  }
  return failures + unit_test_report("csv_internal_machine", "the texts notice each change of an entry that a caller can see", finding.status == STATE_MACHINE_OK);
}

/**
 * Check that no reader is created, and that the error says why.
 *
 * @param FILE *stream
 *   The stream, or NULL.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 * @param size_t max_record_size
 *   The limit.
 * @param const char *expected_reason
 *   The reason expected.
 * @param const char *name
 *   Why there is no reader.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_no_reader(FILE *stream, const struct csv_format *format, size_t max_record_size, const char *expected_reason, const char *name) {
  struct csv_error error = {.status = CSV_OK, .line = 7, .system_error = 7, .reason = "nothing was written"};
  struct csv_reader *reader = csv_reader_create(stream, format, max_record_size, &error);
  struct csv_error expected = {.status = CSV_BAD_ARGUMENT};
  (void)snprintf(expected.reason, sizeof(expected.reason), "%s", expected_reason); // It fits: it is a reason.
  bool is_as_expected = reader == NULL && is_same_error(&error, &expected);
  if (!is_as_expected) {
    printf("The reason is \"%s\".\n", error.reason);
  }
  csv_reader_destroy(&reader);
  return unit_test_report("csv_reader_create()", name, is_as_expected);
}

/**
 * Check the arguments that csv_reader_create() refuses, and the error for those that it takes.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_refused_readers(void) {
  FILE *stream = open_text("a\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  size_t failures = check_no_reader(NULL, NULL, 1, "the stream is NULL", "the stream is NULL");
  const struct csv_format format = {.delimiter = '"', .quote = '"'};
  failures += check_no_reader(stream, &format, 1, "the format needs a delimiter and a quote: two different ASCII characters, and no line break", "the format is refused");
  failures += check_no_reader(stream, NULL, 0, "the limit is 0, and CSV_NO_LIMIT takes every record", "a limit of 0 is refused");
  struct csv_reader *reader = csv_reader_create(stream, NULL, 0, NULL);
  failures += unit_test_report("csv_reader_create()", "a limit of 0 is refused without an error too", reader == NULL);

  // A reader has an empty error, whatever stood there before.
  struct csv_error error = {.status = CSV_NO_MEMORY, .line = 7, .system_error = 7, .reason = "an old reason"};
  static const struct csv_error no_error = {.status = CSV_OK};
  reader = csv_reader_create(stream, NULL, 1, &error);
  bool is_as_expected = reader != NULL && is_same_error(&error, &no_error);
  failures += unit_test_report("csv_reader_create()", "the error is empty when there is a reader", is_as_expected);
  csv_reader_destroy(&reader);
  fclose(stream);
  return failures;
}

/**
 * Read without a reader.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_missing_reader(void) {
  struct reading reading;
  read_to_end(NULL, NULL, &reading);
  bool is_as_expected = reading.status == CSV_RECORD_FAILED && reading.record == NULL && reading.error.status == CSV_BAD_ARGUMENT;
  size_t failures = unit_test_report(SUBJECT, "the reader is NULL", is_as_expected);
  return failures + unit_test_text("the reason when the reader is NULL", reading.error.reason, "there is no reader");
}

/**
 * Read with nowhere to put the record, and then as it should be.
 *
 * @param struct csv_reader *reader
 *   A reader over a file that isn't empty.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_missing_record(struct csv_reader *reader) {
  struct csv_error error;
  enum csv_record_status status = csv_read_record(reader, NULL, &error);
  size_t failures = unit_test_report(SUBJECT, "record_out is NULL", status == CSV_RECORD_FAILED && error.status == CSV_BAD_ARGUMENT);
  failures += unit_test_text("the reason when record_out is NULL", error.reason, "there is nowhere to put the record");
  static const struct text_case whole = {.record_count = 2, .expected = "1[a] 2[b]", .error = ""};
  bool is_as_expected = gives_records(reader, &whole, CSV_OK);
  return failures + unit_test_report(SUBJECT, "a call after record_out was NULL gives the first record", is_as_expected);
}

/**
 * Use a file after its reader is gone.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_file_after_the_reader(void) {
  FILE *stream = open_text("a\nb\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, CSV_NO_LIMIT, NULL);
  size_t failures = check_missing_record(reader);
  csv_reader_destroy(&reader);
  failures += unit_test_report("csv_reader_destroy()", "the pointer of the caller is NULL afterwards", reader == NULL);
  csv_reader_destroy(&reader);
  csv_reader_destroy(NULL);
  int seek_status = fseek(stream, 0, SEEK_SET);
  int first_byte = fgetc(stream);
  failures += unit_test_report("csv_reader_destroy()", "the file stays open", seek_status == 0 && first_byte == 'a');
  fclose(stream);
  return failures;
}

/**
 * Read a file that begins with a line of another kind: a reader begins behind it, also
 * when it was created before, drops the byte-order mark there, and leaves nothing for a
 * second reader.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_start_in_a_file(void) {
  static const struct text_case behind_the_line = {.record_count = 2, .expected = "1[a] 2[b]", .error = ""};
  static const struct text_case nothing = {.record_count = 0, .expected = "", .error = ""};
  FILE *stream = open_text("x\n\xEF\xBB\xBF" "a\nb\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, CSV_NO_LIMIT, NULL);
  (void)fgetc(stream); // The letter x is read away.
  (void)fgetc(stream); // So is its line break.
  bool is_as_expected = gives_records(reader, &behind_the_line, CSV_OK);
  size_t failures = unit_test_report(SUBJECT, "a reader begins where the stream stands at its first record", is_as_expected);
  csv_reader_destroy(&reader);
  reader = csv_reader_create(stream, NULL, CSV_NO_LIMIT, NULL);
  is_as_expected = gives_records(reader, &nothing, CSV_OK);
  failures += unit_test_report(SUBJECT, "a second reader finds the end", is_as_expected);
  csv_reader_destroy(&reader);
  fclose(stream);
  return failures;
}

/**
 * Tell whether a reader sees that its file is lost, in blocks of one size.
 *
 * @param const struct limited_text *lost
 *   What the file gives before it is lost.
 * @param size_t block_size
 *   The number of bytes to read at a time.
 *
 * @return bool
 *   True when it does.
 */
static bool sees_lost_file(const struct limited_text *lost, size_t block_size) {
  int writing_end = -1;
  FILE *stream = unit_test_open_unfinished_pipe(lost->text.text, &writing_end);
  if (stream == NULL) {
    printf("The pipe can't be opened.\n");
    return false;
  }
  bool is_seen = gives_records_in_blocks(stream, lost, block_size);
  fclose(stream);
  close(writing_end);
  return is_seen;
}

/**
 * Lose a file in the two places where it can happen. After a whole record, a file that
 * was cut short looks like one that ends there.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_lost_files(void) {
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(lost_files) / sizeof(lost_files[0]); i++) {
    size_t right_count = 0;
    for (size_t j = 0; j < BLOCK_SIZE_COUNT; j++) {
      right_count += sees_lost_file(&lost_files[i], block_sizes[j]) ? 1 : 0;
    }
    failures += unit_test_report(SUBJECT, lost_files[i].text.name, right_count == BLOCK_SIZE_COUNT);
  }
  return failures;
}

/**
 * Lose a file inside a record, give it back, and go on reading. What comes after the hole
 * must not become the rest of the record before it.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_file_that_comes_back(void) {
  int writing_end = -1;
  FILE *stream = unit_test_open_unfinished_pipe("abcd\nef", &writing_end);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a pipe can't be made", false);
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, CSV_NO_LIMIT, NULL);
  const struct csv_record *record = NULL;
  struct csv_error error;
  enum csv_record_status status = csv_read_record(reader, &record, &error);
  size_t failures = unit_test_report(SUBJECT, "a record before the hole", status == CSV_RECORD);
  ssize_t written_length = write(writing_end, "gh\n", 3);
  status = csv_read_record(reader, &record, &error);
  failures += unit_test_report(SUBJECT, "a file that comes back stays refused", written_length == 3 && status == CSV_RECORD_FAILED);
  char text[CSV_ERROR_TEXT_SIZE];
  csv_error_text(&error, text);
  failures += unit_test_text("the reason when a file comes back", text, "line 2: the file can't be read");

  // The other end of the pipe is open and empty, so a read would have to wait.
  failures += unit_test_int("the number of the system when a file can't be read", error.system_error, EAGAIN);
  csv_reader_destroy(&reader);
  fclose(stream);
  close(writing_end);
  return failures;
}

/**
 * Read a stream with an error from before, and read it again after clearerr().
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_old_error(void) {
  static const struct text_case refused = {.record_count = 0, .expected = "", .error = "line 1: the file can't be read"};
  static const struct text_case whole = {.record_count = 2, .expected = "1[a] 2[b]", .error = ""};
  FILE *stream = open_text_with_error("a\nb\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a pipe can't be made", false);
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, CSV_NO_LIMIT, NULL);
  bool is_as_expected = gives_records(reader, &refused, CSV_READ_FAILED);
  size_t failures = unit_test_report(SUBJECT, "a stream with an old error gives no record", is_as_expected);
  const struct csv_record *record = NULL;
  struct csv_error error = {.system_error = 7};
  enum csv_record_status status = csv_read_record(reader, &record, &error);
  failures += unit_test_report(SUBJECT, "an old error has no number of the system", status == CSV_RECORD_FAILED && error.system_error == 0);
  csv_reader_destroy(&reader);
  clearerr(stream);
  reader = csv_reader_create(stream, NULL, CSV_NO_LIMIT, NULL);
  is_as_expected = gives_records(reader, &whole, CSV_OK);
  failures += unit_test_report(SUBJECT, "after clearerr(), nothing of the text is lost", is_as_expected);
  csv_reader_destroy(&reader);
  fclose(stream);
  return failures;
}

/**
 * Read a stream that was set to wide characters. Without the refusal, it would read like an
 * empty file.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_wide_stream(void) {
  static const struct text_case refused = {.record_count = 0, .expected = "", .error = "the stream was set to wide characters"};

  // Nobody has used this stream yet, so it can still be set.
  FILE *stream = unit_test_open_pipe("a\nb\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a pipe can't be made", false);
  }
  int orientation = fwide(stream, 1);
  struct csv_reader *reader = csv_reader_create(stream, NULL, CSV_NO_LIMIT, NULL);
  bool is_as_expected = gives_records(reader, &refused, CSV_BAD_ARGUMENT);
  csv_reader_destroy(&reader);
  fclose(stream);
  return unit_test_report(SUBJECT, "a stream that was set to wide characters is refused", orientation > 0 && is_as_expected);
}

/**
 * Read a file to its end, and tell whether the reading is one that may be.
 *
 * @param FILE *stream
 *   The file, at its start.
 * @param FILE *copy
 *   Receives each record again, or NULL.
 * @param struct reading *reading
 *   Receives what the reader gave.
 *
 * @return bool
 *   True when the file is read to its end, or refused with a reason.
 */
static bool reads_file(FILE *stream, FILE *copy, struct reading *reading) {
  struct csv_reader *reader = csv_reader_create(stream, NULL, CSV_NO_LIMIT, NULL);
  if (reader == NULL) {
    return false;
  }
  read_to_end(reader, copy, reading);
  bool has_right_end = is_ended(reader, reading);
  csv_reader_destroy(&reader);
  return has_right_end;
}

/**
 * Tell whether a file is refused with a reason, or its records come back as they were
 * when they are written again.
 *
 * @param FILE *stream
 *   The file, at its start.
 * @param FILE *copy
 *   An empty file.
 *
 * @return bool
 *   True when it is right.
 */
static bool is_refused_or_comes_back(FILE *stream, FILE *copy) {
  struct reading first;
  if (!reads_file(stream, copy, &first)) {
    return false;
  }
  if (first.status == CSV_RECORD_FAILED) {
    return true;
  }
  struct reading second;
  if (first.copy_status != CSV_OK || fseek(copy, 0, SEEK_SET) != 0 || !reads_file(copy, NULL, &second)) {
    return false;
  }
  return second.status == CSV_END && is_same_description(&first.description, &second.description);
}

/**
 * Check one damaged copy of the table.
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
  FILE *copy = unit_test_open_text("");
  bool is_right = false;
  if (stream != NULL && copy != NULL) {
    is_right = is_refused_or_comes_back(stream, copy);
  }
  int close_status = close_files(stream, copy);
  return is_right && close_status == 0;
}

/** {@inheritdoc} */
size_t run_reader_unit_tests(void) {
  static const struct text_source file = {"csv_read_record() from a file", unit_test_open_bytes};
  static const struct text_source pipe = {"csv_read_record() from a pipe", unit_test_open_pipe_bytes};
  size_t failures = check_texts(&file);
  failures += check_texts(&pipe);
  failures += check_limits();
  failures += check_open_lines();
  printf("With another table:\n");
  failures += check_changed_tables();
  failures += check_refused_readers();
  failures += check_missing_reader();
  failures += check_file_after_the_reader();
  failures += check_start_in_a_file();
  failures += check_lost_files();
  failures += check_file_that_comes_back();
  failures += check_old_error();
  failures += check_wide_stream();
  printf("With every damaged copy:\n");
  failures += unit_test_damaged_texts("every damaged copy of a table", damaged_table, damaged_table_length, is_damaged_copy_right, NULL);
  return failures;
}
