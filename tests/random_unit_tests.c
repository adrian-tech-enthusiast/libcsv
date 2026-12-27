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
#include "random_unit_tests.h"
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
 * The most cells in a random record.
 */
#define MAX_FIELD_COUNT 6

/**
 * The most pieces in a random cell.
 */
#define MAX_PIECE_COUNT 5

/**
 * The room for a random cell: its pieces have at most three bytes each.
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
   * The text of each cell.
   *
   * @var char text[MAX_FIELD_COUNT][FIELD_SIZE].
   */
  char text[MAX_FIELD_COUNT][FIELD_SIZE];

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
   * The line breaks inside the cells.
   *
   * @var size_t line_break_count.
   */
  size_t line_break_count;
};

/**
 * The formats of the random records.
 */
static const struct csv_format formats[] = {
  {.delimiter = ',', .quote = '"'},
  {.delimiter = ';', .quote = '"'},
  {.delimiter = '\t', .quote = '\''},
  {.delimiter = ' ', .quote = 'a'},
};

/**
 * What the random cells are made of.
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
 *   1 when they have the same cells; otherwise 0.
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
 * Compare two files, byte for byte.
 *
 * @param FILE *first
 *   A file.
 * @param FILE *second
 *   Another one.
 *
 * @return int
 *   1 when they hold the same bytes; otherwise 0.
 */
static int has_same_bytes(FILE *first, FILE *second) {
  rewind(first);
  rewind(second);
  int first_byte = 0;
  while (first_byte != EOF) {
    first_byte = fgetc(first);
    int second_byte = fgetc(second);
    if (first_byte != second_byte) {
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
    if (status != CSV_RECORD || record->line_number != line_number) {
      return i;
    }
    if (!has_same_fields(record, &expected)) {
      return i;
    }
    int copy_status = csv_write_record(copy, format, record->fields, record->field_count);
    if (copy_status != 0) {
      return i;
    }
    line_number += expected.line_break_count + 1;
  }
  return RECORD_COUNT;
}

/**
 * Write random records.
 *
 * @param const struct csv_format *format
 *   The format to write them in.
 * @param FILE *stream
 *   Receives the records.
 *
 * @return int
 *   0 when each one was written; otherwise another number.
 */
static int write_random_records(const struct csv_format *format, FILE *stream) {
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
 * Write random records in one format, and read them back.
 *
 * @param const struct csv_format *format
 *   The format.
 * @param FILE *stream
 *   An empty file.
 * @param FILE *copy
 *   Another one.
 *
 * @return int
 *   1 when every record came back as it was, and gives the same bytes when it
 *   is written again; otherwise 0.
 */
static int comes_back(const struct csv_format *format, FILE *stream, FILE *copy) {
  int status = write_random_records(format, stream);
  struct prng *prng = prng_create(SEED);
  if (status != 0 || prng == NULL) {
    prng_destroy(prng);
    return 0;
  }
  rewind(stream);
  struct csv_reader *reader = csv_reader_create(stream, format, SIZE_MAX);
  size_t record_count = read_records_back(reader, format, copy, prng);
  prng_destroy(prng);
  const struct csv_record *record = NULL;
  enum csv_status last_status = csv_read_record(reader, &record);
  csv_reader_destroy(reader);
  if (record_count != RECORD_COUNT || last_status != CSV_END) {
    printf("%zu of the records came back.\n", record_count);
    return 0;
  }
  return has_same_bytes(stream, copy);
}

/**
 * Write random records in each format, and read them back.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_records(void) {
  int failures = 0;
  size_t format_count = sizeof(formats) / sizeof(formats[0]);
  for (size_t i = 0; i < format_count; i++) {
    FILE *stream = unit_test_open_text("", 0);
    FILE *copy = unit_test_open_text("", 0);
    int is_as_expected = 0;
    if (stream != NULL && copy != NULL) {
      is_as_expected = comes_back(&formats[i], stream, copy);
    }
    failures += unit_test_report("csv_write_record() and csv_read_record()", is_as_expected, "random records come back");

    // A full disk shows when the records are read back. An error can still come
    // when a file is closed.
    int close_status = 0;
    if (stream != NULL) {
      close_status += fclose(stream);
    }
    if (copy != NULL) {
      close_status += fclose(copy);
    }
    failures += unit_test_report("fclose()", (close_status == 0), "the files of the random records are closed without an error");
  }
  return failures;
}

/**
 * Read a text with a reader, and describe its records.
 *
 * @param const char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 * @param size_t block_size
 *   The number of bytes to read at a time.
 * @param struct description *description
 *   Receives the records; one without cells when an accepted text holds none.
 *
 * @return int
 *   1 when the text is read to its end and holds at most one record; 0 when it
 *   holds more or is refused; -1 when it can't be opened.
 */
static int holds_one_record(const char *text, size_t length, size_t block_size, struct description *description) {
  char bytes[MAX_RANDOM_LENGTH];
  memcpy(bytes, text, length);
  FILE *stream = fmemopen(bytes, length, "r");
  if (stream == NULL) {
    return -1;
  }
  struct csv_reader *reader = csv_reader_create_with_block(stream, NULL, SIZE_MAX, block_size);
  const struct csv_record empty_line = {NULL, NULL, 0, 1, NULL};
  size_t record_count = 0;
  const struct csv_record *record = NULL;
  start_description(description);
  enum csv_status status = csv_read_record(reader, &record);
  while (status == CSV_RECORD && record_count <= length) {
    describe_record(description, record);
    record_count++;
    status = csv_read_record(reader, &record);
  }
  if (record_count == 0) {
    describe_record(description, &empty_line);
  }
  csv_reader_destroy(reader);
  fclose(stream);
  return status == CSV_END && record_count <= 1;
}

/**
 * Tell whether csv_parse_record() finds in a text what a reader found.
 *
 * @param const char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 * @param int is_one_record
 *   1 when the reader found one record; otherwise 0.
 * @param const struct description *expected
 *   The reader's record.
 *
 * @return int
 *   1 when they agree; otherwise 0.
 */
static int agrees_with_reader(const char *text, size_t length, int is_one_record, const struct description *expected) {
  char reason[CSV_REASON_SIZE];
  struct csv_record *record = csv_parse_record(text, length, NULL, reason);
  if (record == NULL || is_one_record == 0) {
    int is_same_answer = record == NULL && is_one_record == 0 && reason[0] != '\0';
    csv_record_destroy(record);
    return is_same_answer;
  }
  struct description description;
  start_description(&description);
  describe_record(&description, record);
  csv_record_destroy(record);
  return (strcmp(description.text, expected->text) == 0);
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
  size_t one_record_count = 0;
  size_t disagreement_count = 0;
  for (size_t i = 0; i < TEXT_COUNT; i++) {
    char text[MAX_RANDOM_LENGTH];
    size_t length = (size_t)prng_next_below(prng, MAX_RANDOM_LENGTH + 1);
    for (size_t j = 0; j < length; j++) {
      text[j] = text_bytes[prng_next_below(prng, sizeof(text_bytes))];
    }
    size_t block_size = (size_t)prng_next_below(prng, MAX_BLOCK_SIZE) + 1;
    struct description description;
    int is_one_record = holds_one_record(text, length, block_size, &description);
    if (is_one_record == -1) {
      prng_destroy(prng);
      return unit_test_report("csv_parse_record() and csv_read_record()", 0, "a random text can't be opened");
    }
    one_record_count += (is_one_record != 0);
    disagreement_count += (agrees_with_reader(text, length, is_one_record, &description) == 0);
  }
  prng_destroy(prng);
  size_t other_count = TEXT_COUNT - one_record_count;
  printf("Of %d random texts, %zu hold one record and %zu don't.\n", TEXT_COUNT, one_record_count, other_count);
  int failures = unit_test_report("csv_parse_record() and csv_read_record()", (disagreement_count == 0), "they agree on random texts");
  int is_both_sided = one_record_count >= MIN_TEXT_COUNT && other_count >= MIN_TEXT_COUNT;
  failures += unit_test_report("csv_parse_record() and csv_read_record()", is_both_sided, "enough random texts of each kind");
  return failures;
}

/** {@inheritdoc} */
int run_random_unit_tests(void) {
  int failures = check_records();
  failures += check_texts();
  if (failures > 0) {
    printf("%d checks with random records and texts failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
