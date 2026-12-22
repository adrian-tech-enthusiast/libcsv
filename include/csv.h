/**
 * @file csv.h
 * @brief Write the records of CSV files.
 */
#ifndef CSV_H
#define CSV_H

#include <stddef.h>
#include <stdio.h>

/**
 * The two characters that give a CSV text its shape.
 *
 * They must differ, and neither may be a CR, an LF, a zero byte or a byte
 * above 127. Every function takes NULL for a comma and a double quote.
 */
struct csv_format {

  /**
   * What stands between two cells, such as ',', ';' or '\t'.
   *
   * @var char delimiter.
   */
  char delimiter;

  /**
   * What stands around a cell that holds a delimiter, a quote or a line break.
   *
   * @var char quote.
   */
  char quote;
};

/**
 * Write one record, and end its line with an LF.
 *
 * A cell is quoted only when it holds the delimiter, a quote, a CR or an LF, or
 * starts with the UTF-8 byte-order mark; a quote inside it is doubled. One
 * empty cell alone is written as two quotes, and no cells as an empty line.
 *
 * @param FILE *stream
 *   Where the record goes. The caller opens and closes it. When the disk is
 *   full, the error may show only in fclose().
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 * @param const char *const *fields
 *   The cells, field_count of them.
 * @param size_t field_count
 *   The number of cells.
 *
 * @return int
 *   0 on success. 1 when an argument or a cell is NULL, or the format is
 *   refused, with nothing written; 1 when a write fails.
 */
int csv_write_record(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count);

#endif // CSV_H
