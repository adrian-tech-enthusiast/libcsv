/**
 * @file write_record_unit_tests.c
 * @brief The tests of csv_write_record(): its cells, its refusals and its errors.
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
 * The most cells in a record of these tests.
 */
#define MAX_FIELD_COUNT 4

/**
 * The room for the first eight bytes of a record, and a zero byte.
 */
#define SMALL_MEMORY_SIZE 9

/**
 * The size of the buffer in front of the full disk. It is large enough for the
 * C library to fill it before it asks the disk.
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
   * The cells.
   *
   * @var const char *fields[MAX_FIELD_COUNT].
   */
  const char *fields[MAX_FIELD_COUNT];

  /**
   * The number of cells.
   *
   * @var size_t field_count.
   */
  size_t field_count;

  /**
   * The bytes expected.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * A call that is refused before it writes.
 */
struct refusal_case {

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

  /**
   * The cells.
   *
   * @var const char *fields[MAX_FIELD_COUNT].
   */
  const char *fields[MAX_FIELD_COUNT];

  /**
   * The number of cells.
   *
   * @var size_t field_count.
   */
  size_t field_count;
};

/**
 * The format of many spreadsheets where a comma is the decimal separator.
 */
static const struct csv_format semicolon_format = {.delimiter = ';', .quote = '"'};

/**
 * Cells between tabs, with another quote.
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
  {"plain cells", NULL, {"id", "name", "price"}, 3, "id,name,price\n"},
  {"one cell", NULL, {"id"}, 1, "id\n"},
  {"a delimiter", NULL, {"a,b", "c"}, 2, "\"a,b\",c\n"},
  {"a quote", NULL, {"say \"hi\"", "c"}, 2, "\"say \"\"hi\"\"\",c\n"},
  {"a quote alone", NULL, {"\""}, 1, "\"\"\"\"\n"},
  {"an LF", NULL, {"two\nlines", "c"}, 2, "\"two\nlines\",c\n"},
  {"a CR", NULL, {"c", "two\rlines"}, 2, "c,\"two\rlines\"\n"},
  {"a CR and an LF", NULL, {"end\r\n"}, 1, "\"end\r\n\"\n"},
  {"spaces, which are kept", NULL, {" a ", "b c", "\t"}, 3, " a ,b c,\t\n"},
  {"letters above 127", NULL, {"caf\xC3\xA9", "\xE2\x82\xAC"}, 2, "caf\xC3\xA9,\xE2\x82\xAC\n"},
  {"characters of other formats", NULL, {"a;b", "c'd"}, 2, "a;b,c'd\n"},
  {"an empty cell inside", NULL, {"a", "", "c"}, 3, "a,,c\n"},
  {"empty cells at both ends", NULL, {"", "b", ""}, 3, ",b,\n"},
  {"two empty cells", NULL, {"", ""}, 2, ",\n"},
  {"one empty cell alone", NULL, {""}, 1, "\"\"\n"},
  {"no cells", NULL, {NULL}, 0, "\n"},
  {"a byte-order mark first", NULL, {"\xEF\xBB\xBFid", "b"}, 2, "\"\xEF\xBB\xBFid\",b\n"},
  {"a byte-order mark in a later cell", NULL, {"a", "\xEF\xBB\xBF"}, 2, "a,\"\xEF\xBB\xBF\"\n"},
  {"a byte-order mark inside a cell", NULL, {"id\xEF\xBB\xBF"}, 1, "id\xEF\xBB\xBF\n"},
  {"two bytes of a byte-order mark", NULL, {"\xEF\xBB"}, 1, "\xEF\xBB\n"},
  {"a semicolon as the delimiter", &semicolon_format, {"1,5", "a;b", "\""}, 3, "1,5;\"a;b\";\"\"\"\"\n"},
  {"a tab and another quote", &tab_format, {"a\tb", "it's", "\"c\"", "d,e"}, 4, "'a\tb'\t'it''s'\t\"c\"\td,e\n"},
  {"the byte 127 as the delimiter", &largest_format, {"a,b", "c\x7F"}, 2, "a,b\x7F\"c\x7F\"\n"},
  {"one empty cell and another quote", &tab_format, {""}, 1, "''\n"},
};

/**
 * The calls that are refused.
 */
static const struct refusal_case refusal_cases[] = {
  {"the first cell is NULL", {',', '"'}, {NULL, "b"}, 2},
  {"the last cell is NULL", {',', '"'}, {"a", "b", NULL}, 3},
  {"the delimiter is the quote", {'"', '"'}, {"a"}, 1},
  {"the delimiter is a zero byte", {'\0', '"'}, {"a"}, 1},
  {"the delimiter is a CR", {'\r', '"'}, {"a"}, 1},
  {"the delimiter is an LF", {'\n', '"'}, {"a"}, 1},
  {"the delimiter is the byte 128", {'\x80', '"'}, {"a"}, 1},
  {"the delimiter is the byte 255", {'\xFF', '"'}, {"a"}, 1},
  {"the quote is a zero byte", {',', '\0'}, {"a"}, 1},
  {"the quote is a CR", {',', '\r'}, {"a"}, 1},
  {"the quote is an LF", {',', '\n'}, {"a"}, 1},
  {"the quote is the byte 128", {',', '\x80'}, {"a"}, 1},
  {"the format is refused and there are no cells", {',', ','}, {NULL}, 0},
};

/**
 * Write each record of the table into an empty file, and compare its bytes.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_records(void) {
  int failures = 0;
  size_t case_count = sizeof(record_cases) / sizeof(record_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct record_case *record = &record_cases[i];
    FILE *stream = unit_test_open_text("", 0);
    if (stream == NULL) {
      failures += unit_test_report(SUBJECT, 0, "a temporary file can't be made");
      continue;
    }
    int status = csv_write_record(stream, record->format, record->fields, record->field_count);
    size_t expected_length = strlen(record->expected);
    int is_as_expected = status == 0 && unit_test_stream_holds(stream, record->expected, expected_length) != 0;
    failures += unit_test_report(SUBJECT, is_as_expected, record->name);
    fclose(stream);
  }
  return failures;
}

/**
 * Make each call of the refusals' table, and check that nothing is written.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refusals(void) {
  int failures = 0;
  size_t case_count = sizeof(refusal_cases) / sizeof(refusal_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct refusal_case *refusal = &refusal_cases[i];
    FILE *stream = unit_test_open_text("", 0);
    if (stream == NULL) {
      failures += unit_test_report(SUBJECT, 0, "a temporary file can't be made");
      continue;
    }
    int status = csv_write_record(stream, &refusal->format, refusal->fields, refusal->field_count);
    int is_as_expected = status == 1 && unit_test_stream_holds(stream, "", 0) != 0;
    failures += unit_test_report(SUBJECT, is_as_expected, refusal->name);
    fclose(stream);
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
  FILE *stream = unit_test_open_text("", 0);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  int failures = 0;
  int status = csv_write_record(NULL, NULL, fields, 1);
  failures += unit_test_report(SUBJECT, (status == 1), "the stream is NULL");
  status = csv_write_record(stream, NULL, NULL, 1);
  int is_as_expected = status == 1 && unit_test_stream_holds(stream, "", 0) != 0;
  failures += unit_test_report(SUBJECT, is_as_expected, "the cells are NULL");
  rewind(stream);
  status = csv_write_record(stream, NULL, NULL, 0);
  is_as_expected = status == 0 && unit_test_stream_holds(stream, "\n", 1) != 0;
  failures += unit_test_report(SUBJECT, is_as_expected, "no cells may be NULL");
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
  const char *header[] = {"id", "note"};
  const char *row[] = {"1", "a,b"};
  FILE *stream = unit_test_open_text("", 0);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  int status = csv_write_record(stream, NULL, header, 2);
  status += csv_write_record(stream, NULL, row, 2);
  int is_as_expected = status == 0 && unit_test_stream_holds(stream, "id,note\n1,\"a,b\"\n", 16) != 0;
  int failures = unit_test_report(SUBJECT, is_as_expected, "two records in a row");
  fclose(stream);
  return failures;
}

/**
 * Write a record to a full disk, through a buffer with little room left.
 *
 * @param const struct record_case *record
 *   The record.
 * @param size_t room
 *   The number of bytes that the buffer still takes. The next one is the first
 *   that the disk is asked for.
 *
 * @return int
 *   What csv_write_record() returned; -1 when the test itself failed.
 */
static int write_to_full_disk(const struct record_case *record, size_t room) {
  char buffer[DISK_BUFFER_SIZE];
  FILE *stream = unit_test_open_full_disk();
  if (stream == NULL) {
    return -1;
  }
  if (setvbuf(stream, buffer, _IOFBF, sizeof(buffer)) != 0) {
    fclose(stream);
    return -1;
  }
  for (size_t i = room; i < sizeof(buffer); i++) {
    fputc('x', stream);
  }
  int status = -1;
  if (ferror(stream) == 0) {
    status = csv_write_record(stream, record->format, record->fields, record->field_count);
  }
  // What is in the buffer can't be written either.
  fclose(stream);
  return status;
}

/**
 * Check a record after one that failed in its middle, when the stream has room again.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_record_after_a_failed_one(void) {
  // The stream keeps the last byte for a zero, so the text ends there.
  char memory[SMALL_MEMORY_SIZE] = "";
  FILE *stream = fmemopen(memory, sizeof(memory), "w");
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a stream to a small memory can't be made");
  }
  setbuf(stream, NULL);
  const char *city_and_country[] = {"Quito", "Ecuador"};
  const char *city[] = {"Lima"};
  int status = csv_write_record(stream, NULL, city_and_country, 2);
  int is_half = strcmp(memory, "Quito,Ec") == 0;
  int failures = unit_test_report(SUBJECT, status == 1 && is_half, "the room ends in the middle of a record");
  // There is room at the start again. fseek() leaves the error of the stream.
  int seek_status = fseek(stream, 0, SEEK_SET);
  status = csv_write_record(stream, NULL, city, 1);
  is_half = strcmp(memory, "Quito,Ec") == 0;
  failures += unit_test_report(SUBJECT, seek_status == 0 && status == 1 && is_half, "nothing is written after a failed write, also when there is room again");
  clearerr(stream);
  status = csv_write_record(stream, NULL, city, 1);
  int is_written = strcmp(memory, "Lima\n,Ec") == 0;
  failures += unit_test_report(SUBJECT, status == 0 && is_written, "clearerr() lets the next record through");
  fclose(stream);
  return failures;
}

/**
 * Fail the write at each byte of each record of the table.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_failed_writes(void) {
  int failures = 0;
  size_t case_count = sizeof(record_cases) / sizeof(record_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct record_case *record = &record_cases[i];
    size_t length = strlen(record->expected);
    int is_each_reported = 1;
    for (size_t room = 0; room < length; room++) {
      int status = write_to_full_disk(record, room);
      if (status != 1) {
        printf("With room for %zu bytes, csv_write_record() returned %d.\n", room, status);
        is_each_reported = 0;
      }
    }
    // With room for the whole record, only fclose() can see the full disk.
    int whole_status = write_to_full_disk(record, length);
    failures += unit_test_report(SUBJECT, is_each_reported != 0 && whole_status == 0, record->name);
  }
  return failures;
}

/** {@inheritdoc} */
int run_write_record_unit_tests(void) {
  int failures = check_records();
  failures += check_refusals();
  failures += check_null_arguments();
  failures += check_records_in_a_row();
  printf("On a full disk:\n");
  failures += check_failed_writes();
  failures += check_record_after_a_failed_one();
  if (failures > 0) {
    printf("%d checks of csv_write_record() failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
