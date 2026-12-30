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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <test.h>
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
 * Another action in one entry of the parser's table.
 */
struct quiet_change {

  /**
   * The state of the entry.
   *
   * @var enum csv_parser_state state.
   */
  enum csv_parser_state state;

  /**
   * Its kind of byte.
   *
   * @var enum csv_byte_kind kind.
   */
  enum csv_byte_kind kind;

  /**
   * What the entry does with the byte after the change.
   *
   * @var enum csv_byte_action action.
   */
  enum csv_byte_action action;
};

/**
 * The changes that no caller can see. All are about a line break that is skipped,
 * because it is in no field.
 *
 * Added to a field, it is in none that ends: the record ends here, or an LF has to
 * follow. Taken as an opening quote, it leaves its line as the one to name for a quote
 * that never closes. But such a quote comes later, and leaves its own line.
 */
static const struct quiet_change quiet_changes[] = {
  {CSV_STATE_RECORD_START, CSV_KIND_CARRIAGE_RETURN, CSV_ACTION_ADD},
  {CSV_STATE_RECORD_START, CSV_KIND_CARRIAGE_RETURN, CSV_ACTION_OPEN_QUOTE},
  {CSV_STATE_RECORD_START, CSV_KIND_LINE_FEED, CSV_ACTION_ADD},
  {CSV_STATE_RECORD_START, CSV_KIND_LINE_FEED, CSV_ACTION_OPEN_QUOTE},
  {CSV_STATE_LINE_END, CSV_KIND_LINE_FEED, CSV_ACTION_ADD},
  {CSV_STATE_LINE_END, CSV_KIND_LINE_FEED, CSV_ACTION_OPEN_QUOTE},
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
  {4, {"the limit, and an LF", NULL, "abcd\nefgh\n", 2, "1[abcd] 2[efgh]", ""}},
  {4, {"the limit, and a CRLF", NULL, "abcd\r\nefgh\r\n", 2, "1[abcd] 2[efgh]", ""}},
  {4, {"the limit, and no line break", NULL, "abcd", 1, "1[abcd]", ""}},
  {4, {"the limit, and a CR at the end", NULL, "abcd\r", 1, "1[abcd]", ""}},
  {4, {"the limit with delimiters", NULL, "a,b,\n", 1, "1[a][b][]", ""}},
  {4, {"the limit with quotes, and a CRLF", NULL, "\"ab\"\r\n", 1, "1[ab]", ""}},
  {6, {"the limit with a CRLF in quotes", NULL, "\"a\r\nb\"\r\n", 1, "1[a\r\nb]", ""}},
  {4, {"the limit after a byte-order mark", NULL, "\xEF\xBB\xBFzbcd\n", 1, "1[zbcd]", ""}},
  {1, {"a limit of one byte", NULL, "a\n\nb\n", 3, "1[a] 2 3[b]", ""}},
  {4, {"one byte more, and an LF", NULL, "abcde\n", 0, "", "line 1: the record that starts here is larger than 4 bytes"}},
  {4, {"one byte more, and a CRLF", NULL, "abcde\r\n", 0, "", "line 1: the record that starts here is larger than 4 bytes"}},
  {4, {"one byte more, and no line break", NULL, "abcde", 0, "", "line 1: the record that starts here is larger than 4 bytes"}},
  {4, {"a delimiter more", NULL, "abcd,\n", 0, "", "line 1: the record that starts here is larger than 4 bytes"}},
  {3, {"a closing quote more", NULL, "\"ab\"\n", 0, "", "line 1: the record that starts here is larger than 3 bytes"}},
  {5, {"a CRLF in quotes counts", NULL, "\"a\r\nb\"\r\n", 0, "", "line 1: the record that starts here is larger than 5 bytes"}},
  {4, {"one byte more in the second record", NULL, "a\nabcde\nb\n", 1, "1[a]", "line 2: the record that starts here is larger than 4 bytes"}},
  {6, {"the first line of a large record", NULL, "a\n\"b\nc\nd\"\n", 1, "1[a]", "line 2: the record that starts here is larger than 6 bytes"}},
  {0, {"0 is no limit", NULL, "abcd\nefgh", 2, "1[abcd] 2[efgh]", ""}},
  {4, {"a CR without an LF at the limit", NULL, "abcd\re", 0, "", "line 1: a CR has no LF after it"}},
};

/**
 * What a file gives before it is lost.
 */
static const struct limited_text lost_files[] = {
  {SIZE_MAX, {"the file can't be read inside a record", NULL, "a\nb", 1, "1[a]", "line 2: the file can't be read"}},
  {SIZE_MAX, {"the file can't be read on the second line of a record", NULL, "\"a\nb", 0, "", "line 2: the file can't be read"}},
  {SIZE_MAX, {"the file can't be read between two records", NULL, "a\n", 1, "1[a]", "line 2: the file can't be read"}},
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
 *
 * @return int
 *   1 when the records, the last answer and its reason are the ones expected;
 *   otherwise 0.
 */
static int gives_records(struct csv_reader *reader, const struct text_case *text_case) {
  struct reading reading;
  read_to_end(reader, NULL, &reading);
  if (!is_ended(reader, &reading) || reading.record_count != text_case->record_count) {
    return 0;
  }

  // The reason of an end is the empty text.
  const char *error = csv_reader_error(reader);
  return strcmp(error, text_case->error) == 0 && strcmp(reading.description.text, text_case->expected) == 0;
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
 * @return int
 *   1 when it does; otherwise 0, and the reason that was given is printed.
 */
static int gives_records_in_blocks(FILE *stream, const struct limited_text *limited, size_t block_size) {
  const char *reason = NULL;
  struct csv_reader *reader = csv_internal_reader_create(stream, limited->text.format, limited->max_record_size, block_size, &reason);
  int is_as_expected = gives_records(reader, &limited->text);
  if (is_as_expected == 0) {
    const char *error = csv_reader_error(reader);
    printf("Wrong in blocks of %zu bytes; the reason given is \"%s\".\n", block_size, error);
  }
  csv_reader_destroy(reader);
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
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_text(const struct limited_text *limited, const struct text_source *source) {
  char bytes[MAX_TEXT_LENGTH];
  size_t length = copy_case_text(limited->text.text, bytes, sizeof(bytes));
  if (length > sizeof(bytes)) {
    return unit_test_report(source->subject, 0, "a text is too long for these tests");
  }
  int right_count = 0;
  for (size_t i = 0; i < BLOCK_SIZE_COUNT; i++) {
    FILE *stream = source->open_stream(bytes, length);
    if (stream == NULL) {
      return unit_test_report(source->subject, 0, "a text can't be opened");
    }
    right_count += gives_records_in_blocks(stream, limited, block_sizes[i]);
    fclose(stream);
  }
  return unit_test_report(source->subject, right_count == BLOCK_SIZE_COUNT, limited->text.name);
}

/**
 * Read each text of the shared table, without a limit.
 *
 * @param const struct text_source *source
 *   From where the texts come.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_texts(const struct text_source *source) {
  int failures = 0;
  for (size_t i = 0; i < text_case_count; i++) {
    const struct limited_text limited = {.max_record_size = SIZE_MAX, .text = text_cases[i]};
    failures += check_text(&limited, source);
  }
  return failures;
}

/**
 * Read each text of the limits' table.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_limits(void) {
  static const struct text_source file = {"csv_read_record() with a limit", unit_test_open_text};
  int failures = 0;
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
 * @return int
 *   1 when they are the same; otherwise 0, and the answers are printed.
 */
static int has_open_line_when_expected(struct csv_reader *reader, const char *expected) {
  char answers[MAX_TEXT_LENGTH] = "";
  size_t answer_count = 0;
  enum csv_status status = CSV_RECORD;
  while (status == CSV_RECORD && answer_count < sizeof(answers) - 2) {
    answers[answer_count] = csv_reader_has_open_line(reader) ? '1' : '0';
    answer_count++;
    const struct csv_record *record = NULL;
    status = csv_read_record(reader, &record);
  }
  answers[answer_count] = csv_reader_has_open_line(reader) ? '1' : '0';
  if (strcmp(answers, expected) == 0) {
    return 1;
  }
  printf("The answers are %s, and not %s.\n", answers, expected);
  return 0;
}

/**
 * Ask for an open line at each place of a file, and without a reader.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_open_lines(void) {
  int answer = csv_reader_has_open_line(NULL);
  int failures = unit_test_report("csv_reader_has_open_line()", answer == 0, "the reader is NULL");
  for (size_t i = 0; i < sizeof(open_line_cases) / sizeof(open_line_cases[0]); i++) {
    FILE *stream = open_text(open_line_cases[i].text);
    if (stream == NULL) {
      return failures + unit_test_report("csv_reader_has_open_line()", 0, "a temporary file can't be made");
    }
    struct csv_reader *reader = csv_reader_create(stream, NULL, 0);
    int is_as_expected = has_open_line_when_expected(reader, open_line_cases[i].expected);
    failures += unit_test_report("csv_reader_has_open_line()", is_as_expected, open_line_cases[i].name);
    csv_reader_destroy(reader);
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
 * @return int
 *   1 when it is; otherwise 0.
 */
static int is_text_right(const struct text_case *text_case, const struct state_machine *machine) {
  FILE *stream = open_text(text_case->text);
  if (stream == NULL) {
    return 0;
  }
  int is_right = 0;
  struct csv_reader *reader = csv_reader_create(stream, text_case->format, SIZE_MAX);
  if (reader != NULL) {
    reader->parser.machine = machine;
    is_right = gives_records(reader, text_case);
  }
  csv_reader_destroy(reader);
  fclose(stream);
  return is_right;
}

/**
 * Tell whether every text of the shared table is read as it should, with another table
 * of the parser.
 *
 * @param const struct state_machine *machine
 *   The parser's table.
 *
 * @return int
 *   1 when each one is; otherwise 0.
 */
static int are_texts_right(const struct state_machine *machine) {
  for (size_t i = 0; i < text_case_count; i++) {
    if (!is_text_right(&text_cases[i], machine)) {
      return 0;
    }
  }
  return 1;
}

/**
 * Tell whether a change of the table is one that no caller can see.
 *
 * @param const struct state_machine_change *change
 *   The change.
 *
 * @return int
 *   1 when it is in the list; otherwise 0.
 */
static int is_quiet(const struct state_machine_change *change) {
  for (size_t i = 0; i < sizeof(quiet_changes) / sizeof(quiet_changes[0]); i++) {
    const struct quiet_change *quiet = &quiet_changes[i];
    if (change->state == (int)quiet->state && change->event == (int)quiet->kind && change->transition.action == (int)quiet->action) {
      return 1;
    }
  }
  return 0;
}

/**
 * Change one entry of the parser's table, and see whether the texts notice it.
 *
 * @param size_t number
 *   Which change, from 0.
 *
 * @return int
 *   1 when they notice a change that a caller can see, or don't notice a quiet one;
 *   otherwise 0, and the change is printed.
 */
static int is_change_right(size_t number) {
  struct state_machine_transition entries[CSV_STATE_COUNT * CSV_KIND_COUNT];
  const struct state_machine_room room = {.entries = entries, .entry_count = sizeof(entries) / sizeof(entries[0])};
  struct state_machine_change change;
  if (state_machine_make_change(&csv_internal_machine, number, &room, &change) != 0) {
    printf("Change %zu can't be made.\n", number);
    return 0;
  }
  int is_noticed = !are_texts_right(&change.machine);
  if (is_noticed != is_quiet(&change)) {
    return 1;
  }
  printf("State %d, kind %d, action %d, next state %d: noticed %d.\n", change.state, change.event, change.transition.action, change.transition.next_state, is_noticed);
  return 0;
}

/**
 * Change each entry of the parser's table in every way.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_changed_tables(void) {
  int is_right = are_texts_right(&csv_internal_machine);
  int failures = unit_test_report("csv_internal_machine", is_right, "every text, with the table as it is");
  size_t change_count = state_machine_count_changes(&csv_internal_machine);
  size_t right_count = 0;
  for (size_t i = 0; i < change_count; i++) {
    right_count += (size_t)is_change_right(i);
  }
  return failures + unit_test_report("csv_internal_machine", change_count > 0 && right_count == change_count, "the texts notice each change of an entry that a caller can see");
}

/**
 * Check that no reader was created.
 *
 * @param struct csv_reader *reader
 *   What csv_reader_create() gave.
 * @param const char *name
 *   Why it has to be NULL.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_no_reader(struct csv_reader *reader, const char *name) {
  int failures = unit_test_report("csv_reader_create()", reader == NULL, name);
  csv_reader_destroy(reader);
  return failures;
}

/**
 * Check the arguments that csv_reader_create() refuses.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refused_readers(void) {
  FILE *stream = open_text("a\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_reader *reader = csv_reader_create(NULL, NULL, 1);
  int failures = check_no_reader(reader, "the stream is NULL");
  const struct csv_format format = {.delimiter = '"', .quote = '"'};
  reader = csv_reader_create(stream, &format, 1);
  failures += check_no_reader(reader, "the format is refused");
  fclose(stream);
  return failures;
}

/**
 * Read without a reader.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_missing_reader(void) {
  struct reading reading;
  read_to_end(NULL, NULL, &reading);
  int is_as_expected = reading.status == CSV_FAILURE && reading.record == NULL;
  int failures = unit_test_report(SUBJECT, is_as_expected, "the reader is NULL");
  const char *error = csv_reader_error(NULL);
  return failures + unit_test_text("the reason when the reader is NULL", error, "there is no reader");
}

/**
 * Read with nowhere to put the record, and then as it should be.
 *
 * @param struct csv_reader *reader
 *   A reader over a file that isn't empty.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_missing_record(struct csv_reader *reader) {
  enum csv_status status = csv_read_record(reader, NULL);
  int failures = unit_test_report(SUBJECT, status == CSV_FAILURE, "record_out is NULL");
  const char *error = csv_reader_error(reader);
  failures += unit_test_text("the reason when record_out is NULL", error, "there is nowhere to put the record");
  struct reading reading;
  read_to_end(reader, NULL, &reading);
  int is_as_expected = reading.status == CSV_FAILURE && reading.record == NULL;
  return failures + unit_test_report(SUBJECT, is_as_expected, "a call after record_out was NULL");
}

/**
 * Use a file after its reader is gone.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_file_after_the_reader(void) {
  FILE *stream = open_text("a\nb\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  int failures = check_missing_record(reader);
  csv_reader_destroy(reader);
  int seek_status = fseek(stream, 0, SEEK_SET);
  int first_byte = fgetc(stream);
  failures += unit_test_report("csv_reader_destroy()", seek_status == 0 && first_byte == 'a', "the file stays open");
  fclose(stream);
  return failures;
}

/**
 * Read a file that begins with a line of another kind: a reader begins behind it, also
 * when it was created before, drops the byte-order mark there, and leaves nothing for a
 * second reader.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_start_in_a_file(void) {
  static const struct text_case behind_the_line = {.record_count = 2, .expected = "1[a] 2[b]", .error = ""};
  static const struct text_case nothing = {.record_count = 0, .expected = "", .error = ""};
  FILE *stream = open_text("x\n\xEF\xBB\xBF" "a\nb\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  (void)fgetc(stream);
  (void)fgetc(stream);
  int is_as_expected = gives_records(reader, &behind_the_line);
  int failures = unit_test_report(SUBJECT, is_as_expected, "a reader begins where the stream stands at its first record");
  csv_reader_destroy(reader);
  reader = csv_reader_create(stream, NULL, SIZE_MAX);
  is_as_expected = gives_records(reader, &nothing);
  failures += unit_test_report(SUBJECT, is_as_expected, "a second reader finds the end");
  csv_reader_destroy(reader);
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
 * @return int
 *   1 when it does; otherwise 0.
 */
static int sees_lost_file(const struct limited_text *lost, size_t block_size) {
  size_t length = strlen(lost->text.text);
  int writing_end = -1;
  FILE *stream = unit_test_open_unfinished_pipe(lost->text.text, length, &writing_end);
  if (stream == NULL) {
    printf("The pipe can't be opened.\n");
    return 0;
  }
  int is_seen = gives_records_in_blocks(stream, lost, block_size);
  fclose(stream);
  close(writing_end);
  return is_seen;
}

/**
 * Lose a file in the two places where it can happen. After a whole record, a file that
 * was cut short looks like one that ends there.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lost_files(void) {
  int failures = 0;
  for (size_t i = 0; i < sizeof(lost_files) / sizeof(lost_files[0]); i++) {
    int right_count = 0;
    for (size_t j = 0; j < BLOCK_SIZE_COUNT; j++) {
      right_count += sees_lost_file(&lost_files[i], block_sizes[j]);
    }
    failures += unit_test_report(SUBJECT, right_count == BLOCK_SIZE_COUNT, lost_files[i].text.name);
  }
  return failures;
}

/**
 * Lose a file inside a record, give it back, and go on reading. What comes after the hole
 * must not become the rest of the record before it.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_file_that_comes_back(void) {
  int writing_end = -1;
  FILE *stream = unit_test_open_unfinished_pipe("abcd\nef", 7, &writing_end);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a pipe can't be made");
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  int failures = unit_test_report(SUBJECT, status == CSV_RECORD, "a record before the hole");
  ssize_t written_length = write(writing_end, "gh\n", 3);
  status = csv_read_record(reader, &record);
  failures += unit_test_report(SUBJECT, written_length == 3 && status == CSV_FAILURE, "a file that comes back stays refused");
  const char *error = csv_reader_error(reader);
  failures += unit_test_text("the reason when a file comes back", error, "line 2: the file can't be read");
  csv_reader_destroy(reader);
  fclose(stream);
  close(writing_end);
  return failures;
}

/**
 * Read a stream with an error from before, and read it again after clearerr().
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_old_error(void) {
  static const struct text_case refused = {.record_count = 0, .expected = "", .error = "line 1: the file can't be read"};
  static const struct text_case whole = {.record_count = 2, .expected = "1[a] 2[b]", .error = ""};
  FILE *stream = open_text_with_error("a\nb\n");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a pipe can't be made");
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  int is_as_expected = gives_records(reader, &refused);
  int failures = unit_test_report(SUBJECT, is_as_expected, "a stream with an old error gives no record");
  csv_reader_destroy(reader);
  clearerr(stream);
  reader = csv_reader_create(stream, NULL, SIZE_MAX);
  is_as_expected = gives_records(reader, &whole);
  failures += unit_test_report(SUBJECT, is_as_expected, "after clearerr(), nothing of the text is lost");
  csv_reader_destroy(reader);
  fclose(stream);
  return failures;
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
 * @return int
 *   1 when the file is read to its end, or refused with a reason; otherwise 0.
 */
static int reads_file(FILE *stream, FILE *copy, struct reading *reading) {
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  if (reader == NULL) {
    return 0;
  }
  read_to_end(reader, copy, reading);
  int has_right_end = is_ended(reader, reading);
  csv_reader_destroy(reader);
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
 * @return int
 *   1 when it is right; otherwise 0.
 */
static int is_refused_or_comes_back(FILE *stream, FILE *copy) {
  struct reading first;
  if (!reads_file(stream, copy, &first)) {
    return 0;
  }
  if (first.status == CSV_FAILURE) {
    return 1;
  }
  struct reading second;
  if (first.copy_status != 0 || fseek(copy, 0, SEEK_SET) != 0 || !reads_file(copy, NULL, &second)) {
    return 0;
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
 * @return int
 *   0 when the copy was read as it should be; otherwise 1.
 */
static int check_damaged_copy(const char *text, size_t length, void *context) {
  (void)context;
  FILE *stream = unit_test_open_text(text, length);
  FILE *copy = unit_test_open_text("", 0);
  int is_right = 0;
  if (stream != NULL && copy != NULL) {
    is_right = is_refused_or_comes_back(stream, copy);
  }
  int close_status = close_files(stream, copy);
  return (is_right != 0 && close_status == 0) ? 0 : 1;
}

/** {@inheritdoc} */
int run_reader_unit_tests(void) {
  static const struct text_source file = {"csv_read_record() from a file", unit_test_open_text};
  static const struct text_source pipe = {"csv_read_record() from a pipe", unit_test_open_pipe};
  int failures = check_texts(&file);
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
  printf("With every damaged copy:\n");
  failures += unit_test_damaged_texts("every damaged copy of a table", damaged_table, damaged_table_length, check_damaged_copy, NULL);
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
