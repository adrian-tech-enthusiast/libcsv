/**
 * @file reader.h
 * @brief The reader of a file, for the library and its tests.
 */

#ifndef READER_H
#define READER_H

#include <stdio.h>
#include "parser.h"

/**
 * A reader: it gives a file to its parser, one block after another.
 */
struct csv_reader {

  /**
   * The file. It is the caller's, and is never closed here.
   *
   * @var FILE *stream.
   */
  FILE *stream;

  /**
   * The bytes that were read last.
   *
   * @var char *block.
   */
  char *block;

  /**
   * The number of bytes that are read at a time, after the first block.
   *
   * @var size_t block_size.
   */
  size_t block_size;

  /**
   * The number of bytes in the block.
   *
   * @var size_t block_length.
   */
  size_t block_length;

  /**
   * The number of bytes of the block that the parser has taken.
   *
   * @var size_t block_position.
   */
  size_t block_position;

  /**
   * 1 once the first block was read; otherwise 0.
   *
   * @var int is_started.
   */
  int is_started;

  /**
   * 1 once the file gave fewer bytes than it was asked for: it has ended, or it
   * can't be read. Otherwise 0.
   *
   * @var int is_exhausted.
   */
  int is_exhausted;

  /**
   * The parser, with the record.
   *
   * @var struct csv_parser parser.
   */
  struct csv_parser parser;

  /**
   * 1 once the end of the file ended a record, and no line break did; otherwise 0.
   *
   * @var int has_open_line.
   */
  int has_open_line;

  /**
   * The last answer. CSV_END and CSV_FAILURE stay.
   *
   * @var enum csv_status status.
   */
  enum csv_status status;

  /**
   * The reason of the refusal; empty without one.
   *
   * @var char error[CSV_REASON_SIZE].
   */
  char error[CSV_REASON_SIZE];
};

/**
 * Tell whether the line of the last record has no line break behind it, because the file ends
 * there.
 *
 * @param const struct csv_reader *reader
 *   The reader. Its last call gave a record.
 *
 * @return int
 *   1 when the line break is missing, otherwise 0.
 */
int csv_internal_reader_has_open_line(const struct csv_reader *reader);

/**
 * Create a reader that reads blocks of a given size.
 *
 * csv_reader_create() chooses the size itself. A test can choose a small one, so
 * that a block ends anywhere in a record.
 *
 * @param FILE *stream
 *   The file, at its start.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 * @param size_t max_record_size
 *   The most bytes a record may take, at least 1.
 * @param size_t block_size
 *   The number of bytes to read at a time, at least 1. The first block has room
 *   for the byte-order mark, whatever the size.
 *
 * @return struct csv_reader*
 *   The reader, which csv_reader_destroy() frees; NULL when an argument is
 *   refused or there is no memory left.
 */
struct csv_reader* csv_internal_reader_create_with_block(FILE *stream, const struct csv_format *format, size_t max_record_size, size_t block_size);

#endif // READER_H
