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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/csv.h"
#include "write_record_unit_tests.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "csv_write_record()"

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
 * @return int
 *   1 when the file holds the bytes, a status of 0 goes with bytes and 1 with none, and the
 *   stream has no error; otherwise 0.
 */
static int is_written_right(const struct record_case *record) {
  FILE *stream = unit_test_open_text("", 0);
  if (stream == NULL) {
    printf("A temporary file can't be made.\n");
    return 0;
  }
  int status = csv_write_record(stream, record->format, record->fields, record->field_count);
  size_t length = strlen(record->expected);
  int is_refused = (length == 0);
  int has_error = ferror(stream);
  int is_right = status == is_refused && has_error == 0 && unit_test_stream_holds(stream, record->expected, length);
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
 * @return int
 *   The number of checks that failed.
 */
static int check_records(const struct record_case *records, size_t record_count) {
  int failures = 0;
  for (size_t i = 0; i < record_count; i++) {
    int is_right = is_written_right(&records[i]);
    failures += unit_test_report(SUBJECT, is_right, records[i].name);
  }
  return failures;
}

/**
 * Write in each format that is refused: a record of one field, and one without fields.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refused_formats(void) {
  int failures = 0;
  for (size_t i = 0; i < sizeof(refused_formats) / sizeof(refused_formats[0]); i++) {
    const struct csv_format *format = &refused_formats[i].format;
    const struct record_case one_field = {.format = format, .fields = {"a"}, .field_count = 1, .expected = ""};
    const struct record_case no_fields = {.format = format, .field_count = 0, .expected = ""};
    int is_right = is_written_right(&one_field) && is_written_right(&no_fields);
    failures += unit_test_report(SUBJECT, is_right, refused_formats[i].name);
  }
  return failures;
}

/**
 * Check the arguments that may be NULL, and the ones that may not.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_null_arguments(void) {
  const char *fields[] = {"a"};
  int status = csv_write_record(NULL, NULL, fields, 1);
  int failures = unit_test_report(SUBJECT, status == 1, "the stream is NULL");
  FILE *stream = unit_test_open_text("", 0);
  if (stream == NULL) {
    return failures + unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  status = csv_write_record(stream, NULL, NULL, 1);
  int is_as_expected = status == 1 && unit_test_stream_holds(stream, "", 0);
  failures += unit_test_report(SUBJECT, is_as_expected, "the fields are NULL");
  status = fseek(stream, 0, SEEK_SET);
  status += csv_write_record(stream, NULL, NULL, 0);
  is_as_expected = status == 0 && unit_test_stream_holds(stream, "\n", 1);
  failures += unit_test_report(SUBJECT, is_as_expected, "with a count of 0, the fields may be NULL");
  fclose(stream);
  return failures;
}

/**
 * Check that records follow one another in a file.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_records_in_a_row(void) {
  FILE *stream = unit_test_open_text("", 0);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  const char *header[] = {"id", "note"};
  const char *row[] = {"1", "a,b"};
  int status = csv_write_record(stream, NULL, header, 2);
  status += csv_write_record(stream, NULL, row, 2);
  const char *expected = "id,note\n1,\"a,b\"\n";
  size_t length = strlen(expected);
  int is_as_expected = status == 0 && unit_test_stream_holds(stream, expected, length);
  fclose(stream);
  return unit_test_report(SUBJECT, is_as_expected, "two records in a row");
}

/**
 * Write a record to a disk with little room.
 *
 * @param const struct record_case *record
 *   The record.
 * @param size_t room
 *   The number of bytes that the disk takes.
 *
 * @return int
 *   What csv_write_record() returned; -1 when the disk can't be opened, or ferror() says
 *   something else.
 */
static int write_to_small_disk(const struct record_case *record, size_t room) {
  char buffer[DISK_BUFFER_SIZE];
  FILE *stream = unit_test_open_nearly_full_disk(buffer, sizeof(buffer), room);
  if (stream == NULL) {
    return -1;
  }
  int status = csv_write_record(stream, record->format, record->fields, record->field_count);

  int has_error = (ferror(stream) != 0);

  // What is in the buffer can't be written either.
  fclose(stream);
  return (status == has_error) ? status : -1;
}

/**
 * Fail the write at each byte of a record.
 *
 * @param const struct record_case *record
 *   The record.
 *
 * @return int
 *   1 when csv_write_record() gives 1 each time, and 0 when there is room for the whole
 *   record; otherwise 0. Only fclose() can see then that the disk is full.
 */
static int is_each_failure_told(const struct record_case *record) {
  size_t length = strlen(record->expected);
  for (size_t room = 0; room <= length; room++) {
    int status = write_to_small_disk(record, room);
    int is_too_small = (room < length);
    if (status != is_too_small) {
      printf("With room for %zu bytes, csv_write_record() returned %d.\n", room, status);
      return 0;
    }
  }
  return 1;
}

/**
 * Write each record of the table to a disk that is too small for it.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_failed_writes(void) {
  int failures = 0;
  for (size_t i = 0; i < RECORD_CASE_COUNT; i++) {
    int is_told = is_each_failure_told(&record_cases[i]);
    failures += unit_test_report("csv_write_record() on a full disk", is_told, record_cases[i].name);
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
 * @param int expected_status
 *   What csv_write_record() has to return.
 * @param const char *expected
 *   What has to be in the memory.
 *
 * @return int
 *   1 when both are right; otherwise 0.
 */
static int leaves_in_memory(struct small_memory *small, const char *city, int expected_status, const char *expected) {
  const char *fields[] = {city, "Peru"};
  int status = csv_write_record(small->stream, NULL, fields, 2);
  return status == expected_status && strcmp(small->bytes, expected) == 0;
}

/**
 * Check a record after one that failed in its middle, when the stream has room again.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_record_after_a_failed_one(void) {
  struct small_memory small = {.bytes = ""};
  small.stream = fmemopen(small.bytes, sizeof(small.bytes), "w");
  if (small.stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a stream to a small memory can't be made");
  }
  setbuf(small.stream, NULL);
  int is_right = leaves_in_memory(&small, "Arequipa", 1, "Arequipa,Pe");
  int failures = unit_test_report(SUBJECT, is_right, "the room ends in the middle of a record");

  // There is room at the start again. fseek() leaves the error of the stream.
  int seek_status = fseek(small.stream, 0, SEEK_SET);
  is_right = seek_status == 0 && leaves_in_memory(&small, "Lima", 1, "Arequipa,Pe");
  failures += unit_test_report(SUBJECT, is_right, "nothing is written after a failed write, also when there is room again");
  clearerr(small.stream);
  is_right = leaves_in_memory(&small, "Lima", 0, "Lima,Peru\ne");
  failures += unit_test_report(SUBJECT, is_right, "clearerr() lets the next record through");
  fclose(small.stream);
  return failures;
}

/** {@inheritdoc} */
int run_write_record_unit_tests(void) {
  int failures = check_records(record_cases, RECORD_CASE_COUNT);
  failures += check_records(refused_records, sizeof(refused_records) / sizeof(refused_records[0]));
  failures += check_refused_formats();
  failures += check_null_arguments();
  failures += check_records_in_a_row();
  failures += check_failed_writes();
  failures += check_record_after_a_failed_one();
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
