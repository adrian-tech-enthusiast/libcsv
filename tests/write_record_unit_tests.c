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
 * @file write_record_unit_tests.c
 * @brief The tests of csv_write_record(): its fields, its refusals and its errors.
 */

/**
 * fmemopen() is a function of POSIX.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <test.h>
#include <test_files.h>
#include "../include/csv.h"
#include "write_record_unit_tests.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "csv_write_record()"

/**
 * The most fields that an array can have.
 */
#define MOST_FIELDS ((size_t)PTRDIFF_MAX / sizeof(const char*))

/**
 * The most fields in a record of these tests.
 */
#define MAX_FIELD_COUNT 4

/**
 * The room for "Arequipa,Pe", the beginning of a record, and a zero byte.
 */
#define SMALL_MEMORY_SIZE 12

/**
 * The size of the buffer in front of a full disk: larger than each record.
 */
#define DISK_BUFFER_SIZE 256

/**
 * A record, and the bytes it is written as.
 */
struct record_case {

  /**
   * What the record shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The delimiter and the quote, or NULL.
   *
   * @var const struct csv_format *format.
   */
  const struct csv_format *format;

  /**
   * The fields.
   *
   * @var const char *fields[MAX_FIELD_COUNT].
   */
  const char *fields[MAX_FIELD_COUNT];

  /**
   * The number of fields.
   *
   * @var size_t field_count.
   */
  size_t field_count;

  /**
   * The bytes expected; none when the record is refused.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * A format that is refused.
 */
struct refused_format {

  /**
   * What is wrong.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The delimiter and the quote.
   *
   * @var struct csv_format format.
   */
  struct csv_format format;
};

/**
 * A stream to a memory with little room.
 */
struct small_memory {

  /**
   * What was written. The stream keeps the last byte for a zero, so the text ends there.
   *
   * @var char bytes[SMALL_MEMORY_SIZE].
   */
  char bytes[SMALL_MEMORY_SIZE];

  /**
   * The stream, without a buffer.
   *
   * @var FILE *stream.
   */
  FILE *stream;
};

/**
 * The format of many spreadsheets where a comma is the decimal separator.
 */
static const struct csv_format semicolon_format = {.delimiter = ';', .quote = '"'};

/**
 * Fields between tabs, with another quote.
 */
static const struct csv_format tab_format = {.delimiter = '\t', .quote = '\''};

/**
 * The largest character that a format takes.
 */
static const struct csv_format largest_format = {.delimiter = '\x7F', .quote = '"'};

/**
 * The records that are written, each with its bytes.
 */
static const struct record_case record_cases[] = {
  {"plain fields", NULL, {"id", "name", "price"}, 3, "id,name,price\n"},
  {"one field", NULL, {"id"}, 1, "id\n"},
  {"a delimiter", NULL, {"a,b", "c"}, 2, "\"a,b\",c\n"},
  {"a quote", NULL, {"say \"hi\"", "c"}, 2, "\"say \"\"hi\"\"\",c\n"},
  {"a quote alone", NULL, {"\""}, 1, "\"\"\"\"\n"},
  {"an LF", NULL, {"two\nlines", "c"}, 2, "\"two\nlines\",c\n"},
  {"a CR", NULL, {"c", "two\rlines"}, 2, "c,\"two\rlines\"\n"},
  {"a CR and an LF", NULL, {"end\r\n"}, 1, "\"end\r\n\"\n"},
  {"spaces, which are kept", NULL, {" a ", "b c", "\t"}, 3, " a ,b c,\t\n"},
  {"letters above 127", NULL, {"caf\xC3\xA9", "\xE2\x82\xAC"}, 2, "caf\xC3\xA9,\xE2\x82\xAC\n"},
  {"characters of other formats", NULL, {"a;b", "c'd"}, 2, "a;b,c'd\n"},
  {"an empty field inside", NULL, {"a", "", "c"}, 3, "a,,c\n"},
  {"empty fields at both ends", NULL, {"", "b", ""}, 3, ",b,\n"},
  {"two empty fields", NULL, {"", ""}, 2, ",\n"},
  {"one empty field alone", NULL, {""}, 1, "\"\"\n"},
  {"no fields", NULL, {NULL}, 0, "\n"},
  {"a byte-order mark first", NULL, {"\xEF\xBB\xBFid", "b"}, 2, "\"\xEF\xBB\xBFid\",b\n"},
  {"a byte-order mark in a later field", NULL, {"a", "\xEF\xBB\xBF"}, 2, "a,\"\xEF\xBB\xBF\"\n"},
  {"a byte-order mark inside a field", NULL, {"id\xEF\xBB\xBF"}, 1, "id\xEF\xBB\xBF\n"},
  {"two bytes of a byte-order mark", NULL, {"\xEF\xBB"}, 1, "\xEF\xBB\n"},
  {"a semicolon as the delimiter", &semicolon_format, {"1,5", "a;b", "\""}, 3, "1,5;\"a;b\";\"\"\"\"\n"},
  {"a tab and another quote", &tab_format, {"a\tb", "it's", "\"c\"", "d,e"}, 4, "'a\tb'\t'it''s'\t\"c\"\td,e\n"},
  {"the byte 127 as the delimiter", &largest_format, {"a,b", "c\x7F"}, 2, "a,b\x7F\"c\x7F\"\n"},
  {"one empty field and another quote", &tab_format, {""}, 1, "''\n"},
};

/**
 * The number of records that are written.
 */
#define RECORD_CASE_COUNT (sizeof(record_cases) / sizeof(record_cases[0]))

/**
 * Records with a field that is missing.
 */
static const struct record_case refused_records[] = {
  {"the first field is NULL", NULL, {NULL, "b"}, 2, ""},
  {"the last field is NULL", NULL, {"a", "b", NULL}, 3, ""},
};

/**
 * The formats that are refused.
 */
static const struct refused_format refused_formats[] = {
  {"the delimiter is the quote", {'"', '"'}},
  {"the delimiter is a zero byte", {'\0', '"'}},
  {"the delimiter is a CR", {'\r', '"'}},
  {"the delimiter is an LF", {'\n', '"'}},
  {"the delimiter is the byte 128", {'\x80', '"'}},
  {"the delimiter is the byte 255", {'\xFF', '"'}},
  {"the quote is a zero byte", {',', '\0'}},
  {"the quote is a CR", {',', '\r'}},
  {"the quote is an LF", {',', '\n'}},
  {"the quote is the byte 128", {',', '\x80'}},
};

/**
 * Write a record into an empty file.
 *
 * @param const struct record_case *record
 *   The record, and the bytes it is written as.
 *
 * @return bool
 *   True when the file holds the bytes, CSV_OK goes with bytes and CSV_BAD_ARGUMENT with none, and
 *   neither the stream nor the system has an error.
 */
static bool is_written_right(const struct record_case *record) {
  FILE *stream = unit_test_open_text("");
  if (stream == NULL) {
    printf("A temporary file can't be made.\n");
    return false;
  }
  int system_error = 7;
  enum csv_status status = csv_write_record(stream, record->format, record->fields, record->field_count, &system_error);
  size_t length = strlen(record->expected);
  enum csv_status expected_status = (length == 0) ? CSV_BAD_ARGUMENT : CSV_OK;
  bool has_error = (ferror(stream) != 0);
  bool is_right = status == expected_status && !has_error && system_error == 0;
  is_right = is_right && unit_test_has_stream_bytes(stream, record->expected, length);
  fclose(stream);
  return is_right;
}

/**
 * Write each record of a table.
 *
 * @param const struct record_case *records
 *   The records.
 * @param size_t record_count
 *   The number of records.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_records(const struct record_case *records, size_t record_count) {
  size_t failures = 0;
  for (size_t i = 0; i < record_count; i++) {
    bool is_right = is_written_right(&records[i]);
    failures += unit_test_report(SUBJECT, records[i].name, is_right);
  }
  return failures;
}

/**
 * Write in each format that is refused: a record of one field, and one without fields.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_refused_formats(void) {
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(refused_formats) / sizeof(refused_formats[0]); i++) {
    const struct csv_format *format = &refused_formats[i].format;
    const struct record_case one_field = {.format = format, .fields = {"a"}, .field_count = 1, .expected = ""};
    const struct record_case no_fields = {.format = format, .field_count = 0, .expected = ""};
    bool is_right = is_written_right(&one_field) && is_written_right(&no_fields);
    failures += unit_test_report(SUBJECT, refused_formats[i].name, is_right);
  }
  return failures;
}

/**
 * Check the arguments that may be NULL, and the ones that may not.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_null_arguments(void) {
  const char *fields[] = {"a"};
  enum csv_status status = csv_write_record(NULL, NULL, fields, 1, NULL);
  size_t failures = unit_test_report(SUBJECT, "the stream is NULL", status == CSV_BAD_ARGUMENT);
  FILE *stream = unit_test_open_text("");
  if (stream == NULL) {
    return failures + unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  status = csv_write_record(stream, NULL, NULL, 1, NULL);
  bool is_as_expected = status == CSV_BAD_ARGUMENT && unit_test_has_stream_bytes(stream, "", 0);
  failures += unit_test_report(SUBJECT, "the fields are NULL", is_as_expected);
  int seek_status = fseek(stream, 0, SEEK_SET);
  status = csv_write_record(stream, NULL, NULL, 0, NULL);
  is_as_expected = seek_status == 0 && status == CSV_OK && unit_test_has_stream_bytes(stream, "\n", 1);
  failures += unit_test_report(SUBJECT, "with a count of 0, the fields may be NULL", is_as_expected);
  fclose(stream);
  return failures;
}

/**
 * Check numbers of fields that no record can have. Behind the two fields stands somebody else's
 * memory, and nothing of it may come into the file.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_impossible_counts(void) {
  FILE *stream = unit_test_open_text("");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  const char *fields[] = {"id", "note"};
  enum csv_status below = csv_write_record(stream, NULL, fields, (size_t)(3 - 4), NULL);
  enum csv_status above = csv_write_record(stream, NULL, fields, MOST_FIELDS + 1, NULL);
  size_t failures = unit_test_report(SUBJECT, "a number of fields that went below 0", below == CSV_BAD_ARGUMENT);
  failures += unit_test_report(SUBJECT, "one field more than an array can have", above == CSV_BAD_ARGUMENT);
  struct csv_writer writer = csv_writer_start(stream, NULL, fields, (size_t)(3 - 4));
  enum csv_status table = csv_writer_finish(&writer, NULL);
  failures += unit_test_report("csv_writer_start()", "a number of columns that went below 0", table == CSV_BAD_ARGUMENT);
  bool is_empty = unit_test_has_stream_bytes(stream, "", 0);
  fclose(stream);
  return failures + unit_test_report(SUBJECT, "nothing is written for an impossible number of fields", is_empty);
}

/**
 * Check that records follow one another in a file.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_records_in_a_row(void) {
  FILE *stream = unit_test_open_text("");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  const char *header[] = {"id", "note"};
  const char *row[] = {"1", "a,b"};
  enum csv_status header_status = csv_write_record(stream, NULL, header, 2, NULL);
  enum csv_status row_status = csv_write_record(stream, NULL, row, 2, NULL);
  const char *expected = "id,note\n1,\"a,b\"\n";
  size_t length = strlen(expected);
  bool is_as_expected = header_status == CSV_OK && row_status == CSV_OK && unit_test_has_stream_bytes(stream, expected, length);
  fclose(stream);
  return unit_test_report(SUBJECT, "two records in a row", is_as_expected);
}

/**
 * Write a record to a disk with little room.
 *
 * @param const struct record_case *record
 *   The record.
 * @param size_t room
 *   The number of bytes that the disk takes.
 *
 * @return enum csv_status
 *   What csv_write_record() returned; CSV_READ_FAILED when the disk can't be opened, or ferror() or
 *   the number of the system says something else.
 */
static enum csv_status write_to_small_disk(const struct record_case *record, size_t room) {
  char buffer[DISK_BUFFER_SIZE];
  FILE *stream = unit_test_open_nearly_full_disk(buffer, sizeof(buffer), room);
  if (stream == NULL) {
    return CSV_READ_FAILED;
  }
  int system_error = 7;
  enum csv_status status = csv_write_record(stream, record->format, record->fields, record->field_count, &system_error);
  enum csv_status expected_status = (ferror(stream) != 0) ? CSV_WRITE_FAILED : CSV_OK;
  int expected_error = (status == CSV_OK) ? 0 : ENOSPC;

  // What is in the buffer can't be written either.
  fclose(stream);
  return (status == expected_status && system_error == expected_error) ? status : CSV_READ_FAILED;
}

/**
 * Fail the write at each byte of a record.
 *
 * @param const struct record_case *record
 *   The record.
 *
 * @return bool
 *   True when csv_write_record() refuses at each byte, and takes the record when there is room for
 *   the whole one; otherwise false. Only fclose() can see then that the disk is full.
 */
static bool is_each_failure_told(const struct record_case *record) {
  size_t length = strlen(record->expected);
  for (size_t room = 0; room <= length; room++) {
    enum csv_status status = write_to_small_disk(record, room);
    enum csv_status expected_status = (room < length) ? CSV_WRITE_FAILED : CSV_OK;
    if (status != expected_status) {
      printf("With room for %zu bytes, csv_write_record() returned %d.\n", room, (int)status);
      return false;
    }
  }
  return true;
}

/**
 * Write each record of the table to a disk that is too small for it.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_failed_writes(void) {
  size_t failures = 0;
  for (size_t i = 0; i < RECORD_CASE_COUNT; i++) {
    bool is_told = is_each_failure_told(&record_cases[i]);
    failures += unit_test_report("csv_write_record() on a full disk", record_cases[i].name, is_told);
  }
  return failures;
}

/**
 * Write a record into a small memory, and compare what is there afterwards.
 *
 * @param struct small_memory *small
 *   The memory, and the stream to it.
 * @param const char *city
 *   The first field.
 * @param enum csv_status expected_status
 *   What csv_write_record() has to return.
 * @param const char *expected
 *   What has to be in the memory.
 *
 * @return bool
 *   True when both are right.
 */
static bool leaves_in_memory(struct small_memory *small, const char *city, enum csv_status expected_status, const char *expected) {
  const char *fields[] = {city, "Peru"};
  enum csv_status status = csv_write_record(small->stream, NULL, fields, 2, NULL);
  return status == expected_status && strcmp(small->bytes, expected) == 0;
}

/**
 * Check a record after one that failed in its middle, when the stream has room again.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_record_after_a_failed_one(void) {
  struct small_memory small = {.bytes = ""};
  small.stream = fmemopen(small.bytes, sizeof(small.bytes), "w");
  if (small.stream == NULL) {
    return unit_test_report(SUBJECT, "a stream to a small memory can't be made", false);
  }
  setbuf(small.stream, NULL);
  bool is_right = leaves_in_memory(&small, "Arequipa", CSV_WRITE_FAILED, "Arequipa,Pe");
  size_t failures = unit_test_report(SUBJECT, "the room ends in the middle of a record", is_right);

  // There is room at the start again. fseek() leaves the error of the stream.
  int seek_status = fseek(small.stream, 0, SEEK_SET);
  is_right = seek_status == 0 && leaves_in_memory(&small, "Lima", CSV_WRITE_FAILED, "Arequipa,Pe");
  failures += unit_test_report(SUBJECT, "nothing is written after a failed write, also when there is room again", is_right);
  const char *fields[] = {"Lima"};
  int system_error = 7;
  enum csv_status status = csv_write_record(small.stream, NULL, fields, 1, &system_error);
  failures += unit_test_report(SUBJECT, "an error from before has no number of the system", status == CSV_WRITE_FAILED && system_error == 0);
  clearerr(small.stream);
  is_right = leaves_in_memory(&small, "Lima", CSV_OK, "Lima,Peru\ne");
  failures += unit_test_report(SUBJECT, "clearerr() lets the next record through", is_right);
  fclose(small.stream);
  return failures;
}

/**
 * Write to a stream that was set to wide characters. It takes no byte.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_wide_stream(void) {
  FILE *stream = unit_test_open_text("");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, "a temporary file can't be made", false);
  }
  int orientation = fwide(stream, 1);
  const char *fields[] = {"a"};
  enum csv_status status = csv_write_record(stream, NULL, fields, 1, NULL);
  bool has_error = (ferror(stream) != 0);
  fclose(stream);
  return unit_test_report(SUBJECT, "a stream that was set to wide characters is refused", orientation > 0 && status == CSV_BAD_ARGUMENT && !has_error);
}

/** {@inheritdoc} */
size_t run_write_record_unit_tests(void) {
  size_t failures = check_records(record_cases, RECORD_CASE_COUNT);
  failures += check_records(refused_records, sizeof(refused_records) / sizeof(refused_records[0]));
  failures += check_refused_formats();
  failures += check_null_arguments();
  failures += check_records_in_a_row();
  failures += check_impossible_counts();
  failures += check_failed_writes();
  failures += check_record_after_a_failed_one();
  failures += check_wide_stream();
  return failures;
}
