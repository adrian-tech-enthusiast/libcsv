/**
 * @file read_table.c
 * @brief Read a table whose header is known, and give its rows to a visitor.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../include/csv.h"

/**
 * The reading of one table: what the caller of csv_read_table() gave, and the reader.
 */
struct table_reading {

  /**
   * The names of the header.
   *
   * @var const char *const *columns.
   */
  const char *const *columns;

  /**
   * The number of names, and of cells in each row.
   *
   * @var size_t column_count.
   */
  size_t column_count;

  /**
   * The function to handle each row.
   *
   * @var csv_table_visitor visitor.
   */
  csv_table_visitor visitor;

  /**
   * What the visitor gets with each row.
   *
   * @var void *context.
   */
  void *context;

  /**
   * Room of CSV_TABLE_REASON_SIZE bytes for the reason of a refusal.
   *
   * @var char *reason.
   */
  char *reason;

  /**
   * The reader of the file.
   *
   * @var struct csv_reader *reader.
   */
  struct csv_reader *reader;
};

/**
 * Tell whether each column has a name.
 *
 * @param const char *const *columns
 *   The names, column_count of them.
 * @param size_t column_count
 *   The number of names.
 *
 * @return int
 *   1 when none of them is NULL; otherwise 0.
 */
static int columns_are_named(const char *const *columns, size_t column_count) {
  for (size_t i = 0; i < column_count; i++) {
    if (columns[i] == NULL) {
      return 0;
    }
  }
  return 1;
}

/**
 * Look for an argument that csv_read_table() can't work with.
 *
 * @param FILE *stream
 *   The file.
 * @param const struct table_reading *reading
 *   The other arguments.
 *
 * @return const char*
 *   What is wrong with the first one; NULL when all are fine.
 */
static const char *find_wrong_argument(FILE *stream, const struct table_reading *reading) {
  if (stream == NULL) {
    return "the stream is NULL";
  }
  if (reading->columns == NULL) {
    return "the list of columns is NULL";
  }
  if (reading->column_count == 0) {
    return "the table has no columns";
  }
  if (reading->visitor == NULL) {
    return "the visitor is NULL";
  }
  if (!columns_are_named(reading->columns, reading->column_count)) {
    return "a column name is NULL";
  }
  return NULL;
}

/**
 * Refuse the table with a finished reason.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason.
 * @param const char *reason
 *   The reason.
 *
 * @return int
 *   1 always.
 */
static int refuse_table(const struct table_reading *reading, const char *reason) {
  (void)snprintf(reading->reason, CSV_TABLE_REASON_SIZE, "%s", reason);
  return 1;
}

/**
 * Refuse the table with the reason that its reader gives.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason.
 *
 * @return int
 *   1 always.
 */
static int refuse_as_reader(const struct table_reading *reading) {
  const char *reason = csv_reader_error(reading->reader);
  return refuse_table(reading, reason);
}

/**
 * Check that the header holds the expected names in their order.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason when the header is wrong.
 * @param const struct csv_record *header
 *   The header.
 *
 * @return int
 *   0 when the header is as expected; otherwise 1.
 */
static int check_header(const struct table_reading *reading, const struct csv_record *header) {
  if (header->field_count != reading->column_count) {
    (void)snprintf(reading->reason, CSV_TABLE_REASON_SIZE, "line %zu: the header has %zu cells, and %zu are expected", header->line_number, header->field_count, reading->column_count);
    return 1;
  }
  for (size_t i = 0; i < reading->column_count; i++) {
    if (strcmp(header->fields[i], reading->columns[i]) != 0) {
      (void)snprintf(reading->reason, CSV_TABLE_REASON_SIZE, "line %zu: the header cell %zu is not the expected name", header->line_number, i + 1);
      return 1;
    }
  }
  return 0;
}

/**
 * Check that a row has as many cells as the header.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason when the row is wrong.
 * @param const struct csv_record *row
 *   The row.
 *
 * @return int
 *   0 when the row has that many cells; otherwise 1.
 */
static int check_row(const struct table_reading *reading, const struct csv_record *row) {
  if (row->field_count != reading->column_count) {
    (void)snprintf(reading->reason, CSV_TABLE_REASON_SIZE, "line %zu: it has %zu cells, and the header has %zu", row->line_number, row->field_count, reading->column_count);
    return 1;
  }
  return 0;
}

/**
 * Give a row to the visitor.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason when the visitor refuses the row.
 * @param const struct csv_record *row
 *   The row, already checked.
 *
 * @return int
 *   0 when the visitor accepts the row; otherwise 1.
 */
static int visit_row(const struct table_reading *reading, const struct csv_record *row) {
  // What an earlier row left there isn't the reason of this one.
  reading->reason[0] = '\0';
  int visitor_status = reading->visitor(row, reading->context, reading->reason);
  if (visitor_status == 0) {
    return 0;
  }
  if (reading->reason[0] == '\0') {
    (void)snprintf(reading->reason, CSV_TABLE_REASON_SIZE, "line %zu: the visitor refused the row", row->line_number);
  }
  return 1;
}

/**
 * Read the header, the first record of the file.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason when there is no header, or a wrong one.
 *
 * @return int
 *   0 when the header is as expected; otherwise 1.
 */
static int read_header(const struct table_reading *reading) {
  const struct csv_record *header = NULL;
  enum csv_status status = csv_read_record(reading->reader, &header);
  if (status == CSV_END) {
    return refuse_table(reading, "line 1: the file has no header");
  }
  if (status == CSV_FAILURE) {
    return refuse_as_reader(reading);
  }
  return check_header(reading, header);
}

/**
 * Read each row after the header, and give it to the visitor.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason of a refusal, or the empty text.
 *
 * @return int
 *   0 when the file ends after rows of the right shape; 1 when a row is wrong, or the
 *   reader or the visitor refuses.
 */
static int read_rows(const struct table_reading *reading) {
  const struct csv_record *row = NULL;
  enum csv_status status = csv_read_record(reading->reader, &row);
  while (status == CSV_RECORD) {
    if (check_row(reading, row) != 0 || visit_row(reading, row) != 0) {
      return 1;
    }
    status = csv_read_record(reading->reader, &row);
  }
  if (status == CSV_FAILURE) {
    return refuse_as_reader(reading);
  }
  reading->reason[0] = '\0';
  return 0;
}

/**
 * Read the header and the rows.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason of a refusal, or the empty text.
 *
 * @return int
 *   0 on success; 1 when the table is refused.
 */
static int read_records(const struct table_reading *reading) {
  if (read_header(reading) != 0) {
    return 1;
  }
  return read_rows(reading);
}

/** {@inheritdoc} */
int csv_read_table(FILE *stream, const char *const *columns, size_t column_count, csv_table_visitor visitor, void *context, char *reason) {
  if (reason == NULL) {
    return 1;
  }
  struct table_reading reading = {.columns = columns, .column_count = column_count, .visitor = visitor, .context = context, .reason = reason};
  const char *wrong_argument = find_wrong_argument(stream, &reading);
  if (wrong_argument != NULL) {
    return refuse_table(&reading, wrong_argument);
  }
  // NULL is a comma and a double quote, and SIZE_MAX is no limit.
  reading.reader = csv_reader_create(stream, NULL, SIZE_MAX);
  if (reading.reader == NULL) {
    return refuse_table(&reading, "there is no memory left");
  }
  int status = read_records(&reading);
  csv_reader_destroy(reading.reader);
  return status;
}
