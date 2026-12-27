/**
 * @file reader_unit_tests.c
 * @brief The tests of the reader: its texts, its limits and its errors.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <allocator.h>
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
  while (status == CSV_RECORD && record_count <= MAX_TEXT_LENGTH) {
    describe_record(&description, record);
    record_count++;
    status = csv_read_record(reader, &record);
  }
  enum csv_status expected_status = (text_case->error[0] == '\0') ? CSV_END : CSV_FAILURE;
  if (status != expected_status || record != NULL) {
    return 0;
  }

  // Ask again, with a pointer that must be cleared.
  const struct csv_record earlier_record = {NULL, NULL, 0, 0, NULL};
  record = &earlier_record;
  enum csv_status later_status = csv_read_record(reader, &record);
  if (later_status != status || record != NULL) {
    return 0;
  }
  later_status = csv_read_record(reader, NULL);
  const char *error = csv_reader_error(reader);
  if (later_status != status || strcmp(error, text_case->error) != 0) {
    return 0;
  }
  return record_count == text_case->record_count && strcmp(description.text, text_case->expected) == 0;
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
  while (right_count < text_case_count && is_right == 1) {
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
    if (change->state == (int)quiet->state && change->event == (int)quiet->kind && change->transition.action == (int)quiet->action) {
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
  struct state_machine_transition entries[CSV_STATE_COUNT * CSV_KIND_COUNT];
  const struct state_machine_room room = {.entries = entries, .entry_count = sizeof(entries) / sizeof(entries[0])};
  size_t change_count = state_machine_count_changes(&csv_machine);
  size_t wrong_count = 0;
  for (size_t i = 0; i < change_count; i++) {
    struct state_machine_change change;
    if (state_machine_make_change(&csv_machine, i, &room, &change) != 0) {
      return failures + unit_test_report("csv_machine", 0, "a change can't be made");
    }
    int is_noticed = (count_right_texts(&change.machine) < text_case_count);
    if (is_noticed == is_quiet(&change)) {
      printf("State %d, kind %d, action %d, next state %d: noticed %d.\n", change.state, change.event, change.transition.action, change.transition.next_state, is_noticed);
      wrong_count++;
    }
  }
  failures += unit_test_report("csv_machine", change_count > 0 && wrong_count == 0, "the texts notice each change of an entry that a caller can see");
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
  int is_as_expected = status == CSV_FAILURE && record == NULL && strcmp(error, "there is no reader") == 0;
  int failures = unit_test_report(SUBJECT, is_as_expected, "the reader is NULL");

  FILE *stream = unit_test_open_text("a\nb\n", 4);
  if (stream == NULL) {
    return failures + unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  status = csv_read_record(reader, NULL);
  error = csv_reader_error(reader);
  is_as_expected = status == CSV_FAILURE && strcmp(error, "there is nowhere to put the record") == 0;
  failures += unit_test_report(SUBJECT, is_as_expected, "record_out is NULL");
  status = csv_read_record(reader, &record);
  is_as_expected = status == CSV_FAILURE && record == NULL;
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
  int is_as_expected = first_status == CSV_RECORD && status == CSV_FAILURE && record == NULL;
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

/**
 * The table that the damaged-text test damages: a header, quoted cells, a
 * doubled quote, a comma and a line end inside quotes, an empty cell, and
 * lines that end with CR LF and with LF. It is 68 bytes, so every byte
 * gives about ten damaged copies.
 */
static const char damaged_table_text[] = "city,country,note\r\n\"Quito, EC\",\"Ecu\"\"ador\",\r\nLima,Peru,\"by\nthe sea\"\n";

/**
 * Records kept from a first reading, so that they can be written again
 * after the reader has moved on. The cells stand one after another in
 * cell_text, each with a zero byte, and cell_offsets[i] is where the i-th
 * cell starts.
 */
struct captured_table {

  /**
   * The number of records and of cells that the blocks hold.
   *
   * @var size_t capacity.
   */
  size_t capacity;

  /**
   * The number of records kept.
   *
   * @var size_t record_count.
   */
  size_t record_count;

  /**
   * The number of cells kept.
   *
   * @var size_t cell_count.
   */
  size_t cell_count;

  /**
   * The next free byte of cell_text.
   *
   * @var size_t text_position.
   */
  size_t text_position;

  /**
   * The number of bytes of cell_text.
   *
   * @var size_t text_capacity.
   */
  size_t text_capacity;

  /**
   * The number of cells of each record kept, in order.
   *
   * @var size_t *field_counts.
   */
  size_t *field_counts;

  /**
   * Where each cell starts in cell_text, in order.
   *
   * @var size_t *cell_offsets.
   */
  size_t *cell_offsets;

  /**
   * The length of each cell, in order.
   *
   * @var size_t *cell_lengths.
   */
  size_t *cell_lengths;

  /**
   * The cells, one after another, each with a zero byte.
   *
   * @var char *cell_text.
   */
  char *cell_text;
};

/**
 * Free a table of kept records. NULL does nothing.
 *
 * @param struct captured_table *captured
 *   The table.
 */
static void destroy_captured_table(struct captured_table *captured) {
  if (captured == NULL) {
    return;
  }
  // The blocks go first, then the table that holds their pointers.
  allocator_free(captured->field_counts);
  allocator_free(captured->cell_offsets);
  allocator_free(captured->cell_lengths);
  allocator_free(captured->cell_text);
  allocator_free(captured);
}

/**
 * Make room to keep the records of a copy of length bytes: one more entry
 * than the copy has bytes, for a copy that is only delimiters, and room
 * for every byte of the copy as cell text plus a zero byte for each cell.
 *
 * @param size_t copy_length
 *   The length of the copy that will be read.
 *
 * @return struct captured_table*
 *   The table, which destroy_captured_table() frees; NULL when there is
 *   no memory left.
 */
static struct captured_table *create_captured_table(size_t copy_length) {
  struct captured_table *captured = allocator_allocate(1, sizeof(struct captured_table));
  if (captured == NULL) {
    return NULL;
  }
  size_t entry_count = copy_length + 1;
  size_t text_size = copy_length * 2 + 2;
  captured->capacity = entry_count;
  captured->record_count = 0;
  captured->cell_count = 0;
  captured->text_position = 0;
  captured->text_capacity = text_size;
  captured->field_counts = NULL;
  captured->cell_offsets = NULL;
  captured->cell_lengths = NULL;
  captured->cell_text = NULL;
  captured->field_counts = allocator_allocate(entry_count, sizeof(size_t));
  if (captured->field_counts == NULL) {
    destroy_captured_table(captured);
    return NULL;
  }
  captured->cell_offsets = allocator_allocate(entry_count, sizeof(size_t));
  if (captured->cell_offsets == NULL) {
    destroy_captured_table(captured);
    return NULL;
  }
  captured->cell_lengths = allocator_allocate(entry_count, sizeof(size_t));
  if (captured->cell_lengths == NULL) {
    destroy_captured_table(captured);
    return NULL;
  }
  captured->cell_text = allocator_allocate(text_size, sizeof(char));
  if (captured->cell_text == NULL) {
    destroy_captured_table(captured);
    return NULL;
  }
  // Fill the text block with a mark, so a byte that capture_record() never
  // writes is seen as a wrong cell and not as leftover text.
  for (size_t i = 0; i < text_size; i++) {
    captured->cell_text[i] = '?';
  }
  return captured;
}

/**
 * Keep one record, with its cells and their lengths, before the reader
 * uses its memory for the next one.
 *
 * @param struct captured_table *captured
 *   The table.
 * @param const struct csv_record *record
 *   The record.
 *
 * @return int
 *   0 when the record was kept; 1 when it does not fit.
 */
static int capture_record(struct captured_table *captured, const struct csv_record *record) {
  if (captured->record_count >= captured->capacity) {
    return 1;
  }
  if (captured->cell_count + record->field_count > captured->capacity) {
    return 1;
  }
  captured->field_counts[captured->record_count] = record->field_count;
  captured->record_count++;
  for (size_t i = 0; i < record->field_count; i++) {
    size_t length = record->lengths[i];
    size_t end_position = captured->text_position + length + 1;
    if (end_position > captured->text_capacity) {
      return 1;
    }
    captured->cell_offsets[captured->cell_count] = captured->text_position;
    captured->cell_lengths[captured->cell_count] = length;
    memcpy(captured->cell_text + captured->text_position, record->fields[i], length);
    captured->text_position += length;
    captured->cell_text[captured->text_position] = '\0';
    captured->text_position++;
    captured->cell_count++;
  }
  return 0;
}

/**
 * Read a reader to its end, keeping every record it gives.
 *
 * @param struct csv_reader *reader
 *   The reader.
 * @param struct captured_table *captured
 *   The table to keep the records in.
 *
 * @return int
 *   0 when the reading ends, with the records kept; 1 when the reader
 *   refuses with a non-empty reason; 2 when it does neither.
 */
static int capture_all(struct csv_reader *reader, struct captured_table *captured) {
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  while (status == CSV_RECORD) {
    if (record == NULL) {
      return 2;
    }
    if (capture_record(captured, record) != 0) {
      return 2;
    }
    record = NULL;
    status = csv_read_record(reader, &record);
  }
  // The reading has ended: asking again gives the same answer, with no record.
  const struct csv_record earlier_record = {NULL, NULL, 0, 0, NULL};
  const struct csv_record *again_record = &earlier_record;
  enum csv_status again_status = csv_read_record(reader, &again_record);
  if (again_status != status || again_record != NULL) {
    return 2;
  }
  if (status == CSV_END) {
    return 0;
  }
  if (status != CSV_FAILURE) {
    return 2;
  }
  const char *error = csv_reader_error(reader);
  if (error[0] == '\0') {
    return 2;
  }
  return 1;
}

/**
 * Tell whether a record of a second reading is the record kept at
 * record_index, with the same cells and the same lengths.
 *
 * @param struct captured_table *captured
 *   The kept records.
 * @param const struct csv_record *record
 *   The record of the second reading.
 * @param size_t record_index
 *   Which kept record it should be.
 * @param size_t cell_index
 *   Where its first cell stands in the kept cells.
 *
 * @return int
 *   1 when the record is the kept one; otherwise 0.
 */
static int record_matches(struct captured_table *captured, const struct csv_record *record, size_t record_index, size_t cell_index) {
  if (record_index >= captured->record_count) {
    return 0;
  }
  if (record->field_count != captured->field_counts[record_index]) {
    return 0;
  }
  for (size_t i = 0; i < record->field_count; i++) {
    size_t stored_index = cell_index + i;
    size_t length = record->lengths[i];
    if (length != captured->cell_lengths[stored_index]) {
      return 0;
    }
    const char *stored_cell = captured->cell_text + captured->cell_offsets[stored_index];
    if (memcmp(stored_cell, record->fields[i], length) != 0) {
      return 0;
    }
  }
  return 1;
}

/**
 * Read a stream of rewritten records, and compare each one with the kept
 * records, in order.
 *
 * @param struct captured_table *captured
 *   The kept records.
 * @param FILE *stream
 *   The rewritten stream, at its start.
 *
 * @return int
 *   0 when every record is the kept one and the reading ends; otherwise 1.
 */
static int compare_second_reading(struct captured_table *captured, FILE *stream) {
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  if (reader == NULL) {
    return 1;
  }
  size_t record_index = 0;
  size_t cell_index = 0;
  int matches = 1;
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  while (status == CSV_RECORD && matches != 0) {
    if (record == NULL) {
      matches = 0;
    } else if (record_matches(captured, record, record_index, cell_index) == 0) {
      matches = 0;
    } else {
      cell_index += captured->field_counts[record_index];
      record_index++;
      record = NULL;
      status = csv_read_record(reader, &record);
    }
  }
  int is_complete = status == CSV_END && matches != 0 && record_index == captured->record_count;
  if (record != NULL) {
    is_complete = 0;
  }
  csv_reader_destroy(reader);
  return (is_complete != 0) ? 0 : 1;
}

/**
 * Write the kept records to a stream with the library's own writer.
 *
 * @param FILE *stream
 *   Where the records go.
 * @param struct captured_table *captured
 *   The kept records.
 *
 * @return int
 *   0 when every record was written; otherwise 1.
 */
static int rewrite_captured(FILE *stream, struct captured_table *captured) {
  size_t cell_index = 0;
  for (size_t record_index = 0; record_index < captured->record_count; record_index++) {
    size_t field_count = captured->field_counts[record_index];
    const char **fields = allocator_allocate(captured->capacity, sizeof(const char *));
    if (fields == NULL) {
      return 1;
    }
    // The writer reads only field_count of them, but none is left unset.
    for (size_t i = 0; i < captured->capacity; i++) {
      fields[i] = NULL;
    }
    for (size_t i = 0; i < field_count; i++) {
      fields[i] = captured->cell_text + captured->cell_offsets[cell_index];
      cell_index++;
    }
    int write_status = csv_write_record(stream, NULL, fields, field_count);
    allocator_free(fields);
    if (write_status != 0) {
      return 1;
    }
  }
  return 0;
}

/**
 * Check one damaged copy: the reading ends, a refusal has a reason, and
 * an accepted copy reads back the same after being written again.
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
  struct captured_table *captured = create_captured_table(length);
  if (captured == NULL) {
    return 1;
  }
  FILE *input_stream = unit_test_open_text(text, length);
  if (input_stream == NULL) {
    destroy_captured_table(captured);
    return 1;
  }
  struct csv_reader *reader = csv_reader_create(input_stream, NULL, SIZE_MAX);
  if (reader == NULL) {
    fclose(input_stream);
    destroy_captured_table(captured);
    return 1;
  }
  int capture_status = capture_all(reader, captured);
  csv_reader_destroy(reader);
  fclose(input_stream);
  if (capture_status == 2) {
    destroy_captured_table(captured);
    return 1;
  }
  if (capture_status == 1) {
    // A refusal with a reason is the right answer for this copy.
    destroy_captured_table(captured);
    return 0;
  }
  FILE *output_stream = unit_test_open_text("", 0);
  if (output_stream == NULL) {
    destroy_captured_table(captured);
    return 1;
  }
  int round_trip_status = rewrite_captured(output_stream, captured);
  if (round_trip_status == 0) {
    rewind(output_stream);
    round_trip_status = compare_second_reading(captured, output_stream);
  }
  fclose(output_stream);
  destroy_captured_table(captured);
  return round_trip_status;
}

/**
 * Give the reader every damaged copy of the table, and then the table as
 * it is.
 *
 * @return int
 *   The number of copies that were read wrong.
 */
static int check_damaged_texts(void) {
  size_t length = sizeof(damaged_table_text) - 1;
  return unit_test_damaged_texts("every damaged copy of a table", damaged_table_text, length, check_damaged_copy, NULL);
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
  printf("With every damaged copy:\n");
  failures += check_damaged_texts();
  if (failures > 0) {
    printf("%d checks of the reader failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
