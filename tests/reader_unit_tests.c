/**
 * For pipe(), write(), close() and fdopen(): plain C has no pipes.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../src/reader.h"
#include "malloc_wrapper.h"
#include "reader_unit_tests.h"
#include "report.h"
#include "text_cases.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "csv_read_record()"

/**
 * The cells of the large record: more than twice the room for the first ones,
 * so that the cells and the text both grow while it is read.
 */
#define LARGE_FIELD_COUNT 40

/**
 * The text of each cell of the large record.
 */
#define LARGE_FIELD_TEXT "0123456789"

/**
 * The allocations while the large record is read: the reader and its block, two
 * for the text, and three each for the fields and the lengths.
 */
#define LARGE_ALLOCATION_COUNT 10

/**
 * The room for what is said about one check.
 */
#define MAX_NAME_LENGTH 64

/**
 * Opens a stream that gives a text.
 */
typedef FILE *(*text_opener)(const char *text, size_t length);

/**
 * A text, read with a limit.
 */
struct limit_case {

  /**
   * The most bytes a record may take.
   *
   * @var size_t max_record_size.
   */
  size_t max_record_size;

  /**
   * The text.
   *
   * @var struct text_case text.
   */
  struct text_case text;
};

/**
 * The sizes of the blocks that each text is read in. The small ones end a block
 * at every place of a record; the last one is the size that programs get.
 */
static const size_t block_sizes[] = {1, 2, 3, 7, 16384};

/**
 * Records of exactly the limit, and of one byte more.
 */
static const struct limit_case limit_cases[] = {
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
  {4, {"a CR without an LF at the limit", NULL, "abcd\re", 0, "", "line 1: a CR has no LF after it"}},
};

/**
 * Open a temporary file that holds a text.
 *
 * @param const char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 *
 * @return FILE*
 *   The file, at its start; NULL when it can't be made.
 */
static FILE *open_file(const char *text, size_t length) {
  FILE *stream = tmpfile();
  if (stream == NULL) {
    return NULL;
  }
  size_t written_length = fwrite(text, 1, length, stream);
  rewind(stream);
  if (written_length != length) {
    fclose(stream);
    return NULL;
  }
  return stream;
}

/**
 * Open a pipe that gives a text, and that can't go back.
 *
 * @param const char *text
 *   The text. It is shorter than what a pipe holds, so writing it doesn't wait.
 * @param size_t length
 *   The length of the text.
 *
 * @return FILE*
 *   The end to read from; NULL when it can't be made.
 */
static FILE *open_pipe(const char *text, size_t length) {
  int ends[2];
  if (pipe(ends) != 0) {
    return NULL;
  }
  ssize_t written_length = write(ends[1], text, length);
  close(ends[1]);
  FILE *stream = fdopen(ends[0], "r");
  if (stream == NULL) {
    close(ends[0]);
    return NULL;
  }
  if (written_length != (ssize_t)length) {
    fclose(stream);
    return NULL;
  }
  return stream;
}

/**
 * Read all the records of a reader, and compare them with the case.
 *
 * @param struct csv_reader *reader
 *   The reader, at the start of the text.
 * @param const struct text_case *text_case
 *   The case.
 *
 * @return int
 *   1 when the records, the last answer and its reason are the ones expected,
 *   and stay when the reader is asked again; otherwise 0.
 */
static int gives_records(struct csv_reader *reader, const struct text_case *text_case) {
  struct description description;
  start_description(&description);
  size_t record_count = 0;
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  // A text can't hold more records than bytes, so a reader that never ends stops here.
  while ((status == CSV_RECORD) && (record_count <= MAX_TEXT_LENGTH)) {
    describe_record(&description, record);
    record_count++;
    status = csv_read_record(reader, &record);
  }
  enum csv_status expected_status = (text_case->error[0] == '\0') ? CSV_END : CSV_FAILURE;
  if ((status != expected_status) || (record != NULL)) {
    return 0;
  }

  // Ask again, with a pointer that must be cleared.
  const struct csv_record earlier_record = {NULL, NULL, 0, 0, NULL};
  record = &earlier_record;
  enum csv_status later_status = csv_read_record(reader, &record);
  if ((later_status != status) || (record != NULL)) {
    return 0;
  }
  later_status = csv_read_record(reader, NULL);
  const char *error = csv_reader_error(reader);
  if ((later_status != status) || (strcmp(error, text_case->error) != 0)) {
    return 0;
  }
  return (record_count == text_case->record_count) && (strcmp(description.text, text_case->expected) == 0);
}

/**
 * Read a text in blocks of each size.
 *
 * @param const struct text_case *text_case
 *   The text, and what it gives.
 * @param size_t max_record_size
 *   The most bytes a record may take.
 * @param text_opener open_text
 *   Opens the stream to read from.
 *
 * @return int
 *   1 when every size gives what is expected; otherwise 0.
 */
static int gives_records_in_blocks(const struct text_case *text_case, size_t max_record_size, text_opener open_text) {
  char text[MAX_TEXT_LENGTH];
  size_t length = copy_case_text(text_case->text, text);
  size_t size_count = sizeof(block_sizes) / sizeof(block_sizes[0]);
  int is_as_expected = 1;
  for (size_t i = 0; i < size_count; i++) {
    FILE *stream = open_text(text, length);
    if (stream == NULL) {
      printf("The text can't be opened.\n");
      return 0;
    }
    struct csv_reader *reader = csv_reader_create_with_block(stream, text_case->format, max_record_size, block_sizes[i]);
    if (gives_records(reader, text_case) == 0) {
      const char *error = csv_reader_error(reader);
      printf("Wrong in blocks of %zu bytes; the reason given is \"%s\".\n", block_sizes[i], error);
      is_as_expected = 0;
    }
    csv_reader_destroy(reader);
    fclose(stream);
  }
  return is_as_expected;
}

/**
 * Read each text of the shared table.
 *
 * @param text_opener open_text
 *   Opens the stream to read from.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_texts(text_opener open_text) {
  int failures = 0;
  for (size_t i = 0; i < text_case_count; i++) {
    int is_as_expected = gives_records_in_blocks(&text_cases[i], SIZE_MAX, open_text);
    failures += report_check(SUBJECT, is_as_expected, text_cases[i].name);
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
  int failures = 0;
  size_t case_count = sizeof(limit_cases) / sizeof(limit_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct limit_case *limit = &limit_cases[i];
    int is_as_expected = gives_records_in_blocks(&limit->text, limit->max_record_size, open_file);
    failures += report_check(SUBJECT, is_as_expected, limit->text.name);
  }
  return failures;
}

/**
 * Check the arguments that csv_reader_create() refuses.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refused_readers(void) {
  const struct csv_format format = {.delimiter = '"', .quote = '"'};
  FILE *stream = open_file("a\n", 2);
  if (stream == NULL) {
    return report_check(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_reader *reader = csv_reader_create(NULL, NULL, 1);
  int failures = report_check("csv_reader_create()", (reader == NULL), "the stream is NULL");
  csv_reader_destroy(reader);
  reader = csv_reader_create(stream, &format, 1);
  failures += report_check("csv_reader_create()", (reader == NULL), "the format is refused");
  csv_reader_destroy(reader);
  reader = csv_reader_create(stream, NULL, 0);
  failures += report_check("csv_reader_create()", (reader == NULL), "the limit is 0");
  csv_reader_destroy(reader);
  reader = csv_reader_create_with_block(stream, NULL, 1, 0);
  failures += report_check("csv_reader_create()", (reader == NULL), "the block has no bytes");
  csv_reader_destroy(reader);
  fclose(stream);
  return failures;
}

/**
 * Read with a NULL reader, and with nowhere to put the record.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_null_arguments(void) {
  const struct csv_record earlier_record = {NULL, NULL, 0, 0, NULL};
  const struct csv_record *record = &earlier_record;
  enum csv_status status = csv_read_record(NULL, &record);
  const char *error = csv_reader_error(NULL);
  int is_as_expected = (status == CSV_FAILURE) && (record == NULL) && (strcmp(error, "there is no reader") == 0);
  int failures = report_check(SUBJECT, is_as_expected, "the reader is NULL");

  FILE *stream = open_file("a\nb\n", 4);
  if (stream == NULL) {
    return failures + report_check(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  status = csv_read_record(reader, NULL);
  error = csv_reader_error(reader);
  is_as_expected = (status == CSV_FAILURE) && (strcmp(error, "there is nowhere to put the record") == 0);
  failures += report_check(SUBJECT, is_as_expected, "record_out is NULL");
  status = csv_read_record(reader, &record);
  is_as_expected = (status == CSV_FAILURE) && (record == NULL);
  failures += report_check(SUBJECT, is_as_expected, "a call after record_out was NULL");
  csv_reader_destroy(reader);

  // Its file is still the caller's: it can be read from its start.
  rewind(stream);
  int first_byte = fgetc(stream);
  failures += report_check("csv_reader_destroy()", (first_byte == 'a'), "the file stays open");
  fclose(stream);
  return failures;
}

/**
 * Lose a file after its first record.
 *
 * @param const char *text
 *   The text of the file. Its first block, of three bytes, holds the first
 *   record.
 * @param const char *place
 *   Where the file is lost, for the names of the checks.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lost_file(const char *text, const char *place) {
  size_t length = strlen(text);
  FILE *stream = open_file(text, length);
  if (stream == NULL) {
    return report_check(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_reader *reader = csv_reader_create_with_block(stream, NULL, SIZE_MAX, 1);
  const struct csv_record *record = NULL;
  enum csv_status first_status = csv_read_record(reader, &record);
  // From here on the file can only be written, so each read fails.
  FILE *lost_stream = freopen(NULL, "a", stream);
  if (lost_stream == NULL) {
    csv_reader_destroy(reader);
    return report_check(SUBJECT, 0, "the file can't be opened again");
  }
  enum csv_status status = csv_read_record(reader, &record);
  const char *error = csv_reader_error(reader);
  int is_as_expected = (first_status == CSV_RECORD) && (status == CSV_FAILURE) && (record == NULL);
  char name[MAX_NAME_LENGTH];
  snprintf(name, sizeof(name), "the file can't be read %s", place);
  int failures = report_check(SUBJECT, is_as_expected, name);
  int is_reason_right = (strcmp(error, "line 2: the file can't be read") == 0);
  snprintf(name, sizeof(name), "the reason when the file can't be read %s", place);
  failures += report_check(SUBJECT, is_reason_right, name);
  csv_reader_destroy(reader);
  fclose(lost_stream);
  return failures;
}

/**
 * Lose a file in the two places where it can happen. After a whole record, a
 * file that was cut short looks like one that ends there.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_read_error(void) {
  int failures = check_lost_file("a\nb\nc\n", "inside a record");
  failures += check_lost_file("ab\nc\n", "between two records");
  return failures;
}

/**
 * Tell whether a record is the large one.
 *
 * @param const struct csv_record *record
 *   The record, or NULL.
 *
 * @return int
 *   1 when it is; otherwise 0.
 */
static int is_large_record(const struct csv_record *record) {
  if ((record == NULL) || (record->field_count != LARGE_FIELD_COUNT)) {
    return 0;
  }
  for (size_t i = 0; i < record->field_count; i++) {
    if (strcmp(record->fields[i], LARGE_FIELD_TEXT) != 0) {
      return 0;
    }
  }
  return 1;
}

/**
 * Read the large record while one allocation fails.
 *
 * @param FILE *stream
 *   The file that holds the record.
 * @param int call_number
 *   The allocation that fails, from 1.
 *
 * @return int
 *   1 when the reader fails as it should, or reads the record when it needs
 *   fewer allocations; otherwise 0.
 */
static int survives_failed_allocation(FILE *stream, int call_number) {
  rewind(stream);
  malloc_wrapper_fail_call(call_number);
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  malloc_wrapper_fail_call(0);
  int is_as_expected = 0;
  if (call_number > LARGE_ALLOCATION_COUNT) {
    is_as_expected = (status == CSV_RECORD) && (is_large_record(record) != 0);
  } else {
    // The first two are the reader's own, and give no reader.
    const char *expected_error = (call_number <= 2) ? "there is no reader" : "line 1: there is no memory left for the record";
    const char *error = csv_reader_error(reader);
    enum csv_status later_status = csv_read_record(reader, &record);
    is_as_expected = (status == CSV_FAILURE) && (later_status == CSV_FAILURE) && (strcmp(error, expected_error) == 0);
  }
  csv_reader_destroy(reader);
  return is_as_expected;
}

/**
 * Fail each allocation in turn while a record grows.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_failed_allocations(void) {
  FILE *stream = tmpfile();
  if (stream == NULL) {
    return report_check(SUBJECT, 0, "a temporary file can't be made");
  }
  for (size_t i = 1; i < LARGE_FIELD_COUNT; i++) {
    fputs(LARGE_FIELD_TEXT ",", stream);
  }
  fputs(LARGE_FIELD_TEXT "\n", stream);
  int failures = 0;
  for (int call_number = 1; call_number <= LARGE_ALLOCATION_COUNT; call_number++) {
    int is_as_expected = survives_failed_allocation(stream, call_number);
    char name[MAX_NAME_LENGTH];
    snprintf(name, sizeof(name), "allocation %d of %d fails", call_number, LARGE_ALLOCATION_COUNT);
    failures += report_check(SUBJECT, is_as_expected, name);
  }
  // One more than there are: nothing fails, so the loop above missed none.
  int is_as_expected = survives_failed_allocation(stream, LARGE_ALLOCATION_COUNT + 1);
  failures += report_check(SUBJECT, is_as_expected, "every allocation was failed once");
  fclose(stream);
  return failures;
}

/** {@inheritdoc} */
int run_reader_unit_tests(void) {
  printf("From a file:\n");
  int failures = check_texts(open_file);
  printf("From a pipe:\n");
  failures += check_texts(open_pipe);
  printf("With a limit:\n");
  failures += check_limits();
  failures += check_refused_readers();
  failures += check_null_arguments();
  failures += check_read_error();
  failures += check_failed_allocations();
  if (failures > 0) {
    printf("%d checks of the reader failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
