#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../src/reader.h"
#include "reader_unit_tests.h"
#include "text_cases.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "csv_read_record()"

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
 * because it is in no cell.
 *
 * Added to a cell, it is in none that ends: the record ends here, or an LF has to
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
    failures += unit_test_report(SUBJECT, is_as_expected, text_cases[i].name);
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
    int is_as_expected = gives_records_in_blocks(&limit->text, limit->max_record_size, unit_test_open_text);
    failures += unit_test_report(SUBJECT, is_as_expected, limit->text.name);
  }
  return failures;
}

/**
 * Read every text of the shared table with another table of the parser.
 *
 * @param const struct state_machine *machine
 *   The parser's machine.
 *
 * @return size_t
 *   The number of texts that give what is expected, up to the first that doesn't.
 */
static size_t count_right_texts(const struct state_machine *machine) {
  size_t right_count = 0;
  int is_right = 1;
  while ((right_count < text_case_count) && (is_right == 1)) {
    const struct text_case *text_case = &text_cases[right_count];
    char text[MAX_TEXT_LENGTH];
    size_t length = copy_case_text(text_case->text, text);
    FILE *stream = unit_test_open_text(text, length);
    struct csv_reader *reader = csv_reader_create(stream, text_case->format, SIZE_MAX);
    if (reader == NULL) {
      printf("The text can't be opened.\n");
      return 0;
    }
    reader->parser.machine = machine;
    is_right = gives_records(reader, text_case);
    csv_reader_destroy(reader);
    fclose(stream);
    right_count += (size_t)is_right;
  }
  return right_count;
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
  size_t quiet_count = sizeof(quiet_changes) / sizeof(quiet_changes[0]);
  for (size_t i = 0; i < quiet_count; i++) {
    const struct quiet_change *quiet = &quiet_changes[i];
    if ((change->state == (int)quiet->state) && (change->event == (int)quiet->kind) && (change->transition.action == (int)quiet->action)) {
      return 1;
    }
  }
  return 0;
}

/**
 * Change each entry of the parser's table in every way, and see whether the texts
 * notice it.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_changed_tables(void) {
  size_t right_count = count_right_texts(&csv_machine);
  int failures = unit_test_report("csv_machine", (right_count == text_case_count), "every text, with the table as it is");
  struct state_machine_transition room[CSV_STATE_COUNT * CSV_KIND_COUNT];
  size_t change_count = state_machine_count_changes(&csv_machine);
  size_t wrong_count = 0;
  for (size_t i = 0; i < change_count; i++) {
    struct state_machine_change change;
    if (state_machine_make_change(&csv_machine, i, room, sizeof(room) / sizeof(room[0]), &change) != 0) {
      return failures + unit_test_report("csv_machine", 0, "a change can't be made");
    }
    int is_noticed = (count_right_texts(&change.machine) < text_case_count);
    if (is_noticed == is_quiet(&change)) {
      printf("State %d, kind %d, action %d, next state %d: noticed %d.\n", change.state, change.event, change.transition.action, change.transition.next_state, is_noticed);
      wrong_count++;
    }
  }
  failures += unit_test_report("csv_machine", (change_count > 0) && (wrong_count == 0), "the texts notice each change of an entry that a caller can see");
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
  FILE *stream = unit_test_open_text("a\n", 2);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_reader *reader = csv_reader_create(NULL, NULL, 1);
  int failures = unit_test_report("csv_reader_create()", (reader == NULL), "the stream is NULL");
  csv_reader_destroy(reader);
  reader = csv_reader_create(stream, &format, 1);
  failures += unit_test_report("csv_reader_create()", (reader == NULL), "the format is refused");
  csv_reader_destroy(reader);
  reader = csv_reader_create(stream, NULL, 0);
  failures += unit_test_report("csv_reader_create()", (reader == NULL), "the limit is 0");
  csv_reader_destroy(reader);
  reader = csv_reader_create_with_block(stream, NULL, 1, 0);
  failures += unit_test_report("csv_reader_create()", (reader == NULL), "the block has no bytes");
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
  int failures = unit_test_report(SUBJECT, is_as_expected, "the reader is NULL");

  FILE *stream = unit_test_open_text("a\nb\n", 4);
  if (stream == NULL) {
    return failures + unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  status = csv_read_record(reader, NULL);
  error = csv_reader_error(reader);
  is_as_expected = (status == CSV_FAILURE) && (strcmp(error, "there is nowhere to put the record") == 0);
  failures += unit_test_report(SUBJECT, is_as_expected, "record_out is NULL");
  status = csv_read_record(reader, &record);
  is_as_expected = (status == CSV_FAILURE) && (record == NULL);
  failures += unit_test_report(SUBJECT, is_as_expected, "a call after record_out was NULL");
  csv_reader_destroy(reader);

  // Its file is still the caller's: it can be read from its start.
  rewind(stream);
  int first_byte = fgetc(stream);
  failures += unit_test_report("csv_reader_destroy()", (first_byte == 'a'), "the file stays open");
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
  FILE *stream = unit_test_open_text(text, length);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_reader *reader = csv_reader_create_with_block(stream, NULL, SIZE_MAX, 1);
  const struct csv_record *record = NULL;
  enum csv_status first_status = csv_read_record(reader, &record);
  // From here on the file can only be written, so each read fails.
  FILE *lost_stream = freopen(NULL, "a", stream);
  if (lost_stream == NULL) {
    csv_reader_destroy(reader);
    return unit_test_report(SUBJECT, 0, "the file can't be opened again");
  }
  enum csv_status status = csv_read_record(reader, &record);
  const char *error = csv_reader_error(reader);
  int is_as_expected = (first_status == CSV_RECORD) && (status == CSV_FAILURE) && (record == NULL);
  char name[MAX_NAME_LENGTH];
  snprintf(name, sizeof(name), "the file can't be read %s", place);
  int failures = unit_test_report(SUBJECT, is_as_expected, name);
  int is_reason_right = (strcmp(error, "line 2: the file can't be read") == 0);
  snprintf(name, sizeof(name), "the reason when the file can't be read %s", place);
  failures += unit_test_report(SUBJECT, is_reason_right, name);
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

/** {@inheritdoc} */
int run_reader_unit_tests(void) {
  printf("From a file:\n");
  int failures = check_texts(unit_test_open_text);
  printf("From a pipe:\n");
  failures += check_texts(unit_test_open_pipe);
  printf("With a limit:\n");
  failures += check_limits();
  printf("With another table:\n");
  failures += check_changed_tables();
  failures += check_refused_readers();
  failures += check_null_arguments();
  failures += check_read_error();
  if (failures > 0) {
    printf("%d checks of the reader failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
