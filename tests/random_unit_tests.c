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
 * @file random_unit_tests.c
 * @brief The tests with random records and random texts.
 */

/**
 * For fmemopen(): 100,000 files on a disk would take minutes.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <prng.h>
#include <test.h>
#include "../src/reader.h"
#include "files.h"
#include "random_unit_tests.h"
#include "reading.h"
#include "text_cases.h"

/**
 * Where the random numbers start: a fixed number makes every run the same.
 */
#define SEED 20261222

/**
 * The random records in each format.
 */
#define RECORD_COUNT 2500

/**
 * The most fields in a random record.
 */
#define MAX_FIELD_COUNT 6

/**
 * The most pieces in a random field.
 */
#define MAX_PIECE_COUNT 5

/**
 * The room for a random field: its pieces have at most three bytes each.
 */
#define FIELD_SIZE 16

/**
 * The number of random texts.
 */
#define TEXT_COUNT 100000

/**
 * The most bytes in a random text.
 */
#define MAX_RANDOM_LENGTH 12

/**
 * The largest block that a random text is read in.
 */
#define MAX_BLOCK_SIZE 5

/**
 * The fewest random texts that must be read, and that must be refused: less
 * would mean that they test only one side.
 */
#define MIN_TEXT_COUNT 10000

/**
 * A random record.
 */
struct random_record {

  /**
   * The text of each field.
   *
   * @var char text[MAX_FIELD_COUNT][FIELD_SIZE].
   */
  char text[MAX_FIELD_COUNT][FIELD_SIZE];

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
   * The line breaks inside the fields.
   *
   * @var size_t line_break_count.
   */
  size_t line_break_count;
};

/**
 * A random text.
 */
struct random_text {

  /**
   * Its bytes, which may be zero too.
   *
   * @var char bytes[MAX_RANDOM_LENGTH].
   */
  char bytes[MAX_RANDOM_LENGTH];

  /**
   * The number of bytes.
   *
   * @var size_t length.
   */
  size_t length;

  /**
   * The number of bytes that a reader takes at a time.
   *
   * @var size_t block_size.
   */
  size_t block_size;
};

/**
 * The answers about the random texts.
 */
struct answer_counts {

  /**
   * How many texts a reader found one record in at most.
   *
   * @var size_t taken_count.
   */
  size_t taken_count;

  /**
   * How often csv_parse_record() gave the answer of the reader.
   *
   * @var size_t agreement_count.
   */
  size_t agreement_count;
};

/**
 * A format of the random records.
 */
struct random_format {

  /**
   * The format.
   *
   * @var struct csv_format format.
   */
  struct csv_format format;

  /**
   * What is checked, for the lines that are printed.
   *
   * @var const char *subject.
   */
  const char *subject;

  /**
   * The line about the records that are written again.
   *
   * @var const char *copy_name.
   */
  const char *copy_name;
};

/**
 * The formats of the random records.
 */
static const struct random_format formats[] = {
  {{.delimiter = ',', .quote = '"'}, "random records with a comma", "random records with a comma give the same bytes when they are written again"},
  {{.delimiter = ';', .quote = '"'}, "random records with a semicolon", "random records with a semicolon give the same bytes when they are written again"},
  {{.delimiter = '\t', .quote = '\''}, "random records with a tab", "random records with a tab give the same bytes when they are written again"},
  {{.delimiter = ' ', .quote = 'a'}, "random records with a space", "random records with a space give the same bytes when they are written again"},
};

/**
 * What the random fields are made of.
 */
static const char *const pieces[] = {
  ",", ";", "\t", "\"", "'", "\r", "\n", "\r\n", " ", "a", "bc", "\xC3\xA9", "\xE2\x82\xAC", "\xEF\xBB\xBF",
};

/**
 * The bytes of the random texts. The ones that make records are there several
 * times, so that enough of the texts are read to their end.
 */
static const char text_bytes[] = {',', ',', ',', '"', '"', '"', '"', '"', '\n', '\n', '\r', '\0', 'a', 'a', 'b', 'b'};

/**
 * Make the next random record.
 *
 * @param struct random_record *record
 *   Receives the record.
 * @param struct prng *prng
 *   The random numbers. The same state gives the same record.
 */
static void make_record(struct random_record *record, struct prng *prng) {
  size_t piece_kinds = sizeof(pieces) / sizeof(pieces[0]);
  record->field_count = (size_t)prng_next_below(prng, MAX_FIELD_COUNT + 1);
  record->line_break_count = 0;
  for (size_t i = 0; i < record->field_count; i++) {
    size_t length = 0;
    size_t piece_count = (size_t)prng_next_below(prng, MAX_PIECE_COUNT + 1);
    for (size_t j = 0; j < piece_count; j++) {
      const char *piece = pieces[prng_next_below(prng, piece_kinds)];
      size_t piece_length = strlen(piece);
      memcpy(record->text[i] + length, piece, piece_length);
      length += piece_length;
      record->line_break_count += (piece[piece_length - 1] == '\n');
    }
    record->text[i][length] = '\0';
    record->fields[i] = record->text[i];
  }
}

/**
 * Compare a record that was read with the random one that was written.
 *
 * @param const struct csv_record *record
 *   The record that was read.
 * @param const struct random_record *expected
 *   The record that was written.
 *
 * @return int
 *   1 when they have the same fields; otherwise 0.
 */
static int has_same_fields(const struct csv_record *record, const struct random_record *expected) {
  if (record->field_count != expected->field_count) {
    return 0;
  }
  for (size_t i = 0; i < record->field_count; i++) {
    size_t length = strlen(expected->fields[i]);
    if (record->lengths[i] != length || strcmp(record->fields[i], expected->fields[i]) != 0) {
      return 0;
    }
  }
  return 1;
}

/**
 * Read the random records back, compare each one, and write it again.
 *
 * @param struct csv_reader *reader
 *   The reader of the file that holds them.
 * @param const struct csv_format *format
 *   The format to write them in.
 * @param FILE *copy
 *   Receives the records again.
 * @param struct prng *prng
 *   A generator that starts as the one that made the records.
 *
 * @return size_t
 *   The number of records that came back as they were, on the right line.
 */
static size_t read_records_back(struct csv_reader *reader, const struct csv_format *format, FILE *copy, struct prng *prng) {
  size_t line_number = 1;
  for (size_t i = 0; i < RECORD_COUNT; i++) {
    struct random_record expected;
    make_record(&expected, prng);
    const struct csv_record *record = NULL;
    enum csv_status status = csv_read_record(reader, &record);
    if (status != CSV_RECORD || record->line_number != line_number || !has_same_fields(record, &expected)) {
      return i;
    }
    if (csv_write_record(copy, format, record->fields, record->field_count) != 0) {
      return i;
    }
    line_number += expected.line_break_count + 1;
  }
  return RECORD_COUNT;
}

/**
 * Write the random records.
 *
 * @param const struct csv_format *format
 *   The format to write them in.
 * @param FILE *stream
 *   Receives the records.
 *
 * @return int
 *   0 when each one was written; otherwise another number.
 */
static int write_records(const struct csv_format *format, FILE *stream) {
  struct prng *prng = prng_create(SEED);
  if (prng == NULL) {
    return 1;
  }
  int status = 0;
  for (size_t i = 0; i < RECORD_COUNT; i++) {
    struct random_record record;
    make_record(&record, prng);
    status += csv_write_record(stream, format, record.fields, record.field_count);
  }
  prng_destroy(prng);
  return status;
}

/**
 * Tell whether a reader gives the random records, and then the end.
 *
 * @param struct csv_reader *reader
 *   The reader of the file that holds them.
 * @param const struct csv_format *format
 *   The format to write them in again.
 * @param FILE *copy
 *   Receives the records again.
 *
 * @return int
 *   1 when it does; otherwise 0, and the number of right records is printed.
 */
static int gives_random_records(struct csv_reader *reader, const struct csv_format *format, FILE *copy) {
  struct prng *prng = prng_create(SEED);
  if (prng == NULL) {
    return 0;
  }
  size_t record_count = read_records_back(reader, format, copy, prng);
  prng_destroy(prng);
  const struct csv_record *record = NULL;
  enum csv_status last_status = csv_read_record(reader, &record);
  if (record_count == RECORD_COUNT && last_status == CSV_END) {
    return 1;
  }
  printf("%zu of the records came back.\n", record_count);
  return 0;
}

/**
 * Write the random records in one format, and read them back.
 *
 * @param const struct random_format *random_format
 *   The format.
 * @param FILE *stream
 *   An empty file.
 * @param FILE *copy
 *   Another one.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_records_in_files(const struct random_format *random_format, FILE *stream, FILE *copy) {
  const struct csv_format *format = &random_format->format;
  int write_status = write_records(format, stream);
  write_status += fseek(stream, 0, SEEK_SET);
  struct csv_reader *reader = csv_reader_create(stream, format, SIZE_MAX);
  int come_back = gives_random_records(reader, format, copy);
  csv_reader_destroy(reader);
  int failures = unit_test_report(random_format->subject, write_status == 0 && come_back != 0, "they come back");
  if (fseek(stream, 0, SEEK_SET) != 0 || fseek(copy, 0, SEEK_SET) != 0) {
    return failures + unit_test_report(random_format->subject, 0, "the files can't be read again");
  }
  return failures + unit_test_streams(random_format->copy_name, stream, copy);
}

/**
 * Write random records in each format, and read them back.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_records(void) {
  int failures = 0;
  for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); i++) {
    FILE *stream = unit_test_open_text("", 0);
    FILE *copy = unit_test_open_text("", 0);
    if (stream != NULL && copy != NULL) {
      failures += check_records_in_files(&formats[i], stream, copy);
    } else {
      failures += unit_test_report(formats[i].subject, 0, "a temporary file can't be made");
    }

    // A full disk shows when the records are read back. An error can still come when a
    // file is closed.
    int close_status = close_files(stream, copy);
    failures += unit_test_report(formats[i].subject, close_status == 0, "their files are closed without an error");
  }
  return failures;
}

/**
 * Make the next random text.
 *
 * @param struct random_text *text
 *   Receives the text.
 * @param struct prng *prng
 *   The random numbers.
 */
static void make_text(struct random_text *text, struct prng *prng) {
  text->length = (size_t)prng_next_below(prng, MAX_RANDOM_LENGTH + 1);
  for (size_t i = 0; i < text->length; i++) {
    text->bytes[i] = text_bytes[prng_next_below(prng, sizeof(text_bytes))];
  }
  text->block_size = (size_t)prng_next_below(prng, MAX_BLOCK_SIZE) + 1;
}

/**
 * Read a random text with a reader.
 *
 * @param struct random_text *text
 *   The text. It stays as it is.
 * @param struct reading *reading
 *   Receives what the reader gave.
 *
 * @return int
 *   0 on success; 1 when the text can't be opened.
 */
static int read_text(struct random_text *text, struct reading *reading) {
  FILE *stream = fmemopen(text->bytes, text->length, "r");
  if (stream == NULL) {
    return 1;
  }
  const char *reason = NULL;
  struct csv_reader *reader = csv_internal_reader_create(stream, NULL, SIZE_MAX, text->block_size, &reason);
  read_to_end(reader, NULL, reading);
  csv_reader_destroy(reader);
  fclose(stream);
  return 0;
}

/**
 * Tell whether a text is one that csv_parse_record() has to take: a reader comes to its
 * end, and finds one record at most.
 *
 * @param const struct reading *reading
 *   What the reader gave.
 *
 * @return int
 *   1 when it is; otherwise 0.
 */
static int is_one_record(const struct reading *reading) {
  return reading->status == CSV_END && reading->record_count <= 1;
}

/**
 * Tell whether csv_parse_record() finds in a text what a reader found.
 *
 * @param const struct random_text *text
 *   The text.
 * @param const struct reading *reading
 *   What the reader gave.
 *
 * @return int
 *   1 when they agree; otherwise 0.
 */
static int agrees_with_reader(const struct random_text *text, const struct reading *reading) {
  char reason[CSV_REASON_SIZE];
  struct csv_record *record = csv_parse_record(text->bytes, text->length, NULL, reason);
  if (record == NULL) {
    return !is_one_record(reading) && reason[0] != '\0';
  }
  struct description description;
  start_description(&description);
  describe_record(&description, record);
  csv_record_destroy(record);

  // A text without a record is an empty line: a record with no fields.
  const char *expected = (reading->record_count == 0) ? "1" : reading->description.text;
  return is_one_record(reading) && strcmp(description.text, expected) == 0;
}

/**
 * Read random texts in both ways, and count the answers.
 *
 * @param struct answer_counts *counts
 *   Receives the counts.
 * @param struct prng *prng
 *   The random numbers.
 *
 * @return int
 *   0 on success; 1 when a text can't be opened.
 */
static int count_answers(struct answer_counts *counts, struct prng *prng) {
  for (size_t i = 0; i < TEXT_COUNT; i++) {
    struct random_text text;
    make_text(&text, prng);
    struct reading reading;
    if (read_text(&text, &reading) != 0) {
      return 1;
    }
    counts->taken_count += (size_t)is_one_record(&reading);
    counts->agreement_count += (size_t)agrees_with_reader(&text, &reading);
  }
  return 0;
}

/**
 * Read random texts in both ways, and compare the answers.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_texts(void) {
  struct prng *prng = prng_create(SEED);
  if (prng == NULL) {
    return unit_test_report("prng_create()", 0, "there is no memory for a generator");
  }
  struct answer_counts counts = {.taken_count = 0, .agreement_count = 0};
  int status = count_answers(&counts, prng);
  prng_destroy(prng);
  if (status != 0) {
    return unit_test_report("csv_parse_record() and csv_read_record()", 0, "a random text can't be opened");
  }
  size_t refused_count = TEXT_COUNT - counts.taken_count;
  printf("Of %d random texts, %zu hold one record and %zu don't.\n", TEXT_COUNT, counts.taken_count, refused_count);
  int failures = unit_test_report("csv_parse_record() and csv_read_record()", counts.agreement_count == TEXT_COUNT, "they agree on random texts");
  int is_both_sided = counts.taken_count >= MIN_TEXT_COUNT && refused_count >= MIN_TEXT_COUNT;
  return failures + unit_test_report("csv_parse_record() and csv_read_record()", is_both_sided, "enough random texts of each kind");
}

/** {@inheritdoc} */
int run_random_unit_tests(void) {
  int failures = check_records();
  failures += check_texts();
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
