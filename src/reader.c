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
 * @file reader.c
 * @brief Give an open file to the parser, block after block, and keep the last answer.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <wchar.h>
#include <allocator.h>
#include <num_size.h>
#include <utf8.h>
#include "error.h"
#include "format.h"
#include "parser.h"
#include "reader.h"

/**
 * The number of bytes in the UTF-8 byte-order mark: what utf8_measure_byte_order_mark() gives for
 * a text that begins with one. libutf8 has no name for it.
 */
#define BYTE_ORDER_MARK_LENGTH 3

/**
 * Read more of the file, once the parser has taken the whole block.
 *
 * @param struct csv_reader *reader
 *   The reader.
 * @param size_t size
 *   The number of bytes to ask for.
 */
static void read_block(struct csv_reader *reader, size_t size) {
  errno = 0;
  reader->block_length = fread(reader->block, 1, size, reader->stream);
  reader->system_error = errno;
  reader->block_position = 0;
  reader->is_exhausted = (reader->block_length < size);
}

/**
 * Read the first bytes of the file, and drop the byte-order mark. A stream with an error
 * from before is at its end at once.
 *
 * @param struct csv_reader *reader
 *   The reader, which has read nothing yet.
 */
static void read_first_block(struct csv_reader *reader) {
  reader->is_started = true;
  if (ferror(reader->stream) != 0) {
    // Behind the last record, nobody could tell this error from a new one.
    reader->is_exhausted = true;
    return;
  }

  // No more than the mark is read, so that it is never cut in two.
  read_block(reader, BYTE_ORDER_MARK_LENGTH);
  reader->block_position = utf8_measure_byte_order_mark(reader->block, reader->block_length);
}

/**
 * Tell the parser that no bytes are left. A read that failed isn't tried again, because
 * what comes after the hole doesn't belong to the record before it.
 *
 * @param struct csv_reader *reader
 *   The reader.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_RECORD for a last line without a line break, CSV_PARSER_END when no record
 *   was started, or CSV_PARSER_REFUSED, also when the bytes ended because the file can't be
 *   read.
 */
static enum csv_parser_result finish_file(struct csv_reader *reader) {
  struct csv_parser *parser = &reader->parser;
  if (ferror(reader->stream) != 0) {
    enum csv_parser_result refused = csv_internal_parser_refuse(parser, CSV_READ_FAILED, parser->line_number, "the file can't be read");
    parser->error.system_error = reader->system_error;
    return refused;
  }
  enum csv_parser_result result = csv_internal_parser_finish(parser);
  if (result == CSV_PARSER_RECORD) {
    // It stays true: the next call finds the end, and the last line is as open as before.
    reader->has_open_line = true;
  }
  return result;
}

/**
 * Give the parser the bytes of the block that it hasn't taken yet.
 *
 * @param struct csv_reader *reader
 *   The reader.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_RECORD, CSV_PARSER_REFUSED, or CSV_PARSER_MORE when every byte was
 *   taken.
 */
static enum csv_parser_result take_block(struct csv_reader *reader) {
  const char *bytes = reader->block + reader->block_position;
  size_t length = reader->block_length - reader->block_position;
  size_t used_length = 0;
  enum csv_parser_result result = csv_internal_parser_take(&reader->parser, bytes, length, &used_length);
  reader->block_position += used_length;
  return result;
}

/**
 * Go on with a record: give the parser what is read, or read more, or finish.
 *
 * @param struct csv_reader *reader
 *   The reader.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_MORE as long as the record isn't complete; otherwise CSV_PARSER_RECORD,
 *   CSV_PARSER_END or CSV_PARSER_REFUSED.
 */
static enum csv_parser_result continue_record(struct csv_reader *reader) {
  if (reader->block_position < reader->block_length) {
    return take_block(reader);
  }
  if (reader->is_exhausted) {
    return finish_file(reader);
  }
  read_block(reader, reader->block_size);
  return CSV_PARSER_MORE;
}

/**
 * Give the file to the parser until a record is complete.
 *
 * @param struct csv_reader *reader
 *   The reader.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_RECORD, CSV_PARSER_END or CSV_PARSER_REFUSED.
 */
static enum csv_parser_result parse_record(struct csv_reader *reader) {
  csv_internal_parser_start_record(&reader->parser);
  if (!reader->is_started) {
    // libfile has file_is_wide_stream() for this, but libcsv needs nothing else of libfile.
    if (fwide(reader->stream, 0) > 0) {
      // Such a stream gives no byte, so it would read like an empty file.
      return csv_internal_parser_refuse(&reader->parser, CSV_BAD_ARGUMENT, 0, "the stream was set to wide characters");
    }
    read_first_block(reader);
  }
  enum csv_parser_result result = CSV_PARSER_MORE;
  while (result == CSV_PARSER_MORE) {
    result = continue_record(reader);
  }
  return result;
}

/**
 * Read the next record into the parser.
 *
 * @param struct csv_reader *reader
 *   The reader.
 *
 * @return enum csv_record_status
 *   CSV_RECORD, CSV_END, or CSV_RECORD_FAILED with the reason in the parser.
 */
static enum csv_record_status read_next_record(struct csv_reader *reader) {
  enum csv_parser_result result = parse_record(reader);
  if (result == CSV_PARSER_RECORD) {
    return CSV_RECORD;
  }
  return (result == CSV_PARSER_END) ? CSV_END : CSV_RECORD_FAILED;
}

/**
 * Allocate a reader and its block.
 *
 * @param size_t block_size
 *   The number of bytes to read at a time.
 *
 * @return struct csv_reader*
 *   The reader, with only its block set; NULL when there is no memory left.
 */
static struct csv_reader* allocate_reader(size_t block_size) {
  struct csv_reader *reader = allocator_allocate(1, sizeof(*reader));
  if (reader == NULL) {
    return NULL;
  }

  // The first block holds as many bytes as the byte-order mark has.
  size_t capacity = num_larger_size(block_size, BYTE_ORDER_MARK_LENGTH);
  reader->block = allocator_allocate_char(capacity);
  if (reader->block == NULL) {
    allocator_free(reader);
    return NULL;
  }
  reader->block_size = block_size;
  return reader;
}

/**
 * Put a reader at the start of its file. Nothing is read yet.
 *
 * @param struct csv_reader *reader
 *   The reader, with its block.
 * @param FILE *stream
 *   The file.
 */
static void start_reader(struct csv_reader *reader, FILE *stream) {
  reader->stream = stream;
  reader->block_length = 0;
  reader->block_position = 0;
  reader->is_started = false;
  reader->is_exhausted = false;
  reader->system_error = 0;
  reader->has_open_line = false;
  reader->status = CSV_RECORD;
}

/** {@inheritdoc} */
struct csv_reader* csv_internal_reader_create(FILE *stream, const struct csv_format *format, size_t max_record_size, size_t block_size, struct csv_error *error) {
  if (csv_check_format(format) != CSV_OK) {
    csv_internal_set_error(error, CSV_BAD_ARGUMENT, 0, CSV_FORMAT_REASON);
    return NULL;
  }
  struct csv_reader *reader = allocate_reader(block_size);
  if (reader == NULL) {
    csv_internal_set_error(error, CSV_NO_MEMORY, 0, "there is no memory left");
    return NULL;
  }
  start_reader(reader, stream);
  struct csv_format used_format = csv_internal_choose_format(format);
  csv_internal_parser_init(&reader->parser, &used_format, max_record_size);
  csv_internal_clear_error(error);
  return reader;
}

/** {@inheritdoc} */
struct csv_reader* csv_reader_create(FILE *stream, const struct csv_format *format, size_t max_record_size, struct csv_error *error) {
  if (stream == NULL || max_record_size == 0) {
    const char *reason = (stream == NULL) ? "the stream is NULL" : "the limit is 0, and CSV_NO_LIMIT takes every record";
    csv_internal_set_error(error, CSV_BAD_ARGUMENT, 0, reason);
    return NULL;
  }
  return csv_internal_reader_create(stream, format, max_record_size, CSV_READER_BLOCK_SIZE, error);
}

/** {@inheritdoc} */
enum csv_record_status csv_read_record(struct csv_reader *reader, const struct csv_record **record_out, struct csv_error *error) {
  if (record_out != NULL) {
    *record_out = NULL;
  }
  if (reader == NULL || record_out == NULL) {
    csv_internal_set_error(error, CSV_BAD_ARGUMENT, 0, (reader == NULL) ? "there is no reader" : "there is nowhere to put the record");
    return CSV_RECORD_FAILED;
  }

  // The end and a failure stay.
  if (reader->status == CSV_RECORD) {
    reader->status = read_next_record(reader);
  }
  if (reader->status == CSV_RECORD_FAILED) {
    csv_internal_copy_error(error, &reader->parser.error);
    return CSV_RECORD_FAILED;
  }
  csv_internal_clear_error(error);
  if (reader->status == CSV_RECORD) {
    *record_out = &reader->parser.builder.record;
  }
  return reader->status;
}

/** {@inheritdoc} */
bool csv_reader_has_open_line(const struct csv_reader *reader) {
  return reader != NULL && reader->has_open_line;
}

/** {@inheritdoc} */
void csv_reader_destroy(struct csv_reader **reader) {
  if (reader == NULL || *reader == NULL) {
    return;
  }
  csv_internal_parser_clear(&(*reader)->parser);
  allocator_free((*reader)->block);
  allocator_free(*reader);
  *reader = NULL;
}
