#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../include/csv.h"
#include "reader.h"

/**
 * Write an argument refusal into the reason, when there is a buffer
 * for it, and refuse.
 *
 * @param char *reason
 *   The reason buffer, or NULL.
 * @param const char *message
 *   The reason to write.
 *
 * @return int
 *   1 always.
 */
static int refuse_argument(char *reason, const char *message) {
  if (reason != NULL) {
    (void)snprintf(reason, CSV_TABLE_REASON_SIZE, "%s", message);
  }
  return 1;
}

/**
 * Check the arguments of csv_read_table() before anything is read.
 *
 * @param FILE *stream
 *   The stream.
 * @param const char *const *columns
 *   The names of the header.
 * @param size_t column_count
 *   The number of names.
 * @param csv_table_visitor visitor
 *   The visitor.
 * @param void *context
 *   The context, which may be anything.
 * @param char *reason
 *   The reason buffer, or NULL.
 *
 * @return int
 *   0 when every argument is usable; 1 when one is refused, with the
 *   reason written when there is a buffer.
 */
static int validate_arguments(FILE *stream, const char *const *columns, size_t column_count, csv_table_visitor visitor, void *context, char *reason) {
  (void)context;
  if (stream == NULL) {
    return refuse_argument(reason, "the stream is NULL");
  }
  if (columns == NULL) {
    return refuse_argument(reason, "the list of columns is NULL");
  }
  if (column_count == 0) {
    return refuse_argument(reason, "the table has no columns");
  }
  if (visitor == NULL) {
    return refuse_argument(reason, "the visitor is NULL");
  }
  if (reason == NULL) {
    return 1;
  }
  for (size_t i = 0; i < column_count; i++) {
    if (columns[i] == NULL) {
      return refuse_argument(reason, "a column name is NULL");
    }
  }
  return 0;
}

/**
 * Tell whether the header holds the given names in the given order.
 *
 * @param const struct csv_record *record
 *   The header.
 * @param const char *const *columns
 *   The names expected, column_count of them.
 * @param size_t column_count
 *   The number of names.
 * @param char *reason
 *   Receives the reason when the header is wrong.
 *
 * @return int
 *   0 when the header is as expected; 1 when it is not.
 */
static int check_header(const struct csv_record *record, const char *const *columns, size_t column_count, char *reason) {
  if (record->field_count != column_count) {
    (void)snprintf(reason, CSV_TABLE_REASON_SIZE, "line %zu: the header has %zu cells, and %zu are expected", record->line_number, record->field_count, column_count);
    return 1;
  }
  for (size_t i = 0; i < column_count; i++) {
    if (strcmp(record->fields[i], columns[i]) != 0) {
      (void)snprintf(reason, CSV_TABLE_REASON_SIZE, "line %zu: the header cell %zu is not the expected name", record->line_number, i + 1);
      return 1;
    }
  }
  return 0;
}

/**
 * Tell whether a row has exactly as many cells as the header.
 *
 * @param const struct csv_record *record
 *   The row.
 * @param size_t column_count
 *   The number of cells in the header.
 * @param char *reason
 *   Receives the reason when the row is wrong.
 *
 * @return int
 *   0 when the row has that many cells; 1 when it does not.
 */
static int check_row_count(const struct csv_record *record, size_t column_count, char *reason) {
  if (record->field_count != column_count) {
    (void)snprintf(reason, CSV_TABLE_REASON_SIZE, "line %zu: it has %zu cells, and the header has %zu", record->line_number, record->field_count, column_count);
    return 1;
  }
  return 0;
}

/**
 * Copy the reader's reason, unchanged, into the reason buffer.
 *
 * @param struct csv_reader *reader
 *   The reader.
 * @param char *reason
 *   Receives the reason. CSV_TABLE_REASON_SIZE is more than the
 *   reader's own buffer, so nothing is cut off.
 */
static void copy_reader_error(struct csv_reader *reader, char *reason) {
  const char *error = csv_reader_error(reader);
  (void)snprintf(reason, CSV_TABLE_REASON_SIZE, "%s", error);
}

/**
 * Read and check the header, the first record of the file.
 *
 * @param struct csv_reader *reader
 *   The reader.
 * @param const char *const *columns
 *   The names expected, column_count of them.
 * @param size_t column_count
 *   The number of names.
 * @param char *reason
 *   Receives the reason when there is no header, or it is wrong.
 *
 * @return int
 *   0 when the header is as expected; 1 when it is not.
 */
static int read_header(struct csv_reader *reader, const char *const *columns, size_t column_count, char *reason) {
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  if (status == CSV_END) {
    (void)snprintf(reason, CSV_TABLE_REASON_SIZE, "line 1: the file has no header");
    return 1;
  }
  if (status == CSV_FAILURE) {
    copy_reader_error(reader, reason);
    return 1;
  }
  return check_header(record, columns, column_count, reason);
}

/**
 * Read each row after the header, and give it to the visitor.
 *
 * @param struct csv_reader *reader
 *   The reader.
 * @param size_t column_count
 *   The number of cells in the header.
 * @param csv_table_visitor visitor
 *   The function to handle each row.
 * @param void *context
 *   Passed to the visitor unchanged.
 * @param char *reason
 *   Receives the reason of a refusal; holds the empty text on success.
 *
 * @return int
 *   0 when the file ends after rows of the right shape; 1 when a row
 *   is wrong, the reader refuses, or the visitor refuses.
 */
static int read_rows(struct csv_reader *reader, size_t column_count, csv_table_visitor visitor, void *context, char *reason) {
  for (;;) {
    const struct csv_record *record = NULL;
    enum csv_status status = csv_read_record(reader, &record);
    if (status == CSV_END) {
      reason[0] = '\0';
      return 0;
    }
    if (status == CSV_FAILURE) {
      copy_reader_error(reader, reason);
      return 1;
    }
    // The row's shape is checked before the visitor sees it.
    if (check_row_count(record, column_count, reason) != 0) {
      return 1;
    }
    // A stale reason from an earlier row is not the visitor's.
    reason[0] = '\0';
    int visitor_status = visitor(record, context, reason);
    if (visitor_status != 0) {
      if (reason[0] == '\0') {
        (void)snprintf(reason, CSV_TABLE_REASON_SIZE, "line %zu: the visitor refused the row", record->line_number);
      }
      return 1;
    }
  }
}

/** {@inheritdoc} */
int csv_read_table(FILE *stream, const char *const *columns, size_t column_count, csv_table_visitor visitor, void *context, char *reason) {
  // The arguments are checked before anything is read.
  if (validate_arguments(stream, columns, column_count, visitor, context, reason) != 0) {
    return 1;
  }
  // NULL is a comma and a double quote, and SIZE_MAX is no limit.
  struct csv_reader *reader = csv_reader_create(stream, NULL, SIZE_MAX);
  if (reader == NULL) {
    (void)snprintf(reason, CSV_TABLE_REASON_SIZE, "there is no memory left");
    return 1;
  }
  if (read_header(reader, columns, column_count, reason) != 0) {
    csv_reader_destroy(reader);
    return 1;
  }
  int rows_status = read_rows(reader, column_count, visitor, context, reason);
  csv_reader_destroy(reader);
  return rows_status;
}
