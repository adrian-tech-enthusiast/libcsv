#include <stdlib.h>
#include "format.h"
#include "reader.h"

/**
 * The number of bytes to read at a time: a few pages of memory, so that a large
 * file takes few calls and a small one little memory.
 */
#define BLOCK_SIZE 16384

/**
 * Read more of the file, once the parser has taken the whole block.
 *
 * @param struct csv_reader *reader
 *   The reader.
 * @param size_t size
 *   The number of bytes to ask for.
 */
static void read_block(struct csv_reader *reader, size_t size) {
  reader->block_length = fread(reader->block, 1, size, reader->stream);
  reader->block_position = 0;
  reader->is_exhausted = (reader->block_length < size);
}

/**
 * Read the first bytes of the file, and drop the byte-order mark.
 *
 * @param struct csv_reader *reader
 *   The reader.
 */
static void read_first_block(struct csv_reader *reader) {
  // No more than the mark is read, so that it is never cut in two.
  read_block(reader, CSV_BYTE_ORDER_MARK_LENGTH);
  reader->block_position = csv_format_mark_length(reader->block, reader->block_length);
}

/**
 * Tell the parser that no bytes are left.
 *
 * @param struct csv_reader *reader
 *   The reader.
 *
 * @return enum csv_parser_result
 *   What the parser makes of the end; CSV_PARSER_REFUSED when the bytes ended
 *   because the file can't be read.
 */
static enum csv_parser_result finish_file(struct csv_reader *reader) {
  if (ferror(reader->stream) != 0) {
    return csv_parser_refuse(&reader->parser, CSV_REFUSAL_READ_ERROR, reader->parser.line_number);
  }
  return csv_parser_finish(&reader->parser);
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
  csv_parser_start_record(&reader->parser);
  if (reader->is_started == 0) {
    read_first_block(reader);
    reader->is_started = 1;
  }
  enum csv_parser_result result = CSV_PARSER_MORE;
  while (result == CSV_PARSER_MORE) {
    size_t unused_length = reader->block_length - reader->block_position;
    if (unused_length > 0) {
      size_t used_length = 0;
      result = csv_parser_take(&reader->parser, reader->block + reader->block_position, unused_length, &used_length);
      reader->block_position += used_length;
    } else if (reader->is_exhausted == 0) {
      read_block(reader, reader->block_size);
    } else {
      result = finish_file(reader);
    }
  }
  return result;
}

/**
 * Say why a text is refused.
 *
 * @param enum csv_refusal refusal
 *   The refusal; not CSV_REFUSAL_TOO_LARGE, whose text has a number.
 *
 * @return const char*
 *   The reason, without the line.
 */
static const char *describe_refusal(enum csv_refusal refusal) {
  switch (refusal) {
    case CSV_REFUSAL_ZERO_BYTE:
      return "it holds a zero byte";
    case CSV_REFUSAL_OPEN_QUOTE:
      return "the quote that opens here never closes";
    case CSV_REFUSAL_TEXT_AFTER_QUOTE:
      return "there is text after a closing quote";
    case CSV_REFUSAL_LONE_CR:
      return "a CR has no LF after it";
    case CSV_REFUSAL_NO_MEMORY:
      return "there is no memory left for the record";
    case CSV_REFUSAL_READ_ERROR:
      return "the file can't be read";
    default:
      return "it is refused";
  }
}

/**
 * Write the reason of the parser's refusal into the reader.
 *
 * @param struct csv_reader *reader
 *   The reader.
 */
static void write_error(struct csv_reader *reader) {
  const struct csv_parser *parser = &reader->parser;
  if (parser->refusal == CSV_REFUSAL_TOO_LARGE) {
    // At most 97 bytes, with two numbers of 20 digits: that always fits.
    (void)snprintf(reader->error, sizeof(reader->error), "line %zu: the record that starts here is larger than %zu bytes", parser->refusal_line_number, parser->max_record_size);
    return;
  }
  const char *reason = describe_refusal(parser->refusal);
  // At most 66 bytes, with the longest reason.
  (void)snprintf(reader->error, sizeof(reader->error), "line %zu: %s", parser->refusal_line_number, reason);
}

/** {@inheritdoc} */
struct csv_reader *csv_reader_create_with_block(FILE *stream, const struct csv_format *format, size_t max_record_size, size_t block_size) {
  struct csv_format checked_format;
  if ((stream == NULL) || (csv_format_check(format, &checked_format) != 0)) {
    return NULL;
  }
  if ((max_record_size == 0) || (block_size == 0)) {
    return NULL;
  }
  struct csv_reader *reader = malloc(sizeof(struct csv_reader));
  if (reader == NULL) {
    return NULL;
  }
  // The first block holds as many bytes as the byte-order mark has.
  size_t capacity = (block_size < CSV_BYTE_ORDER_MARK_LENGTH) ? CSV_BYTE_ORDER_MARK_LENGTH : block_size;
  reader->block = malloc(capacity);
  if (reader->block == NULL) {
    free(reader);
    return NULL;
  }
  reader->stream = stream;
  reader->block_size = block_size;
  reader->block_length = 0;
  reader->block_position = 0;
  reader->is_started = 0;
  reader->is_exhausted = 0;
  reader->status = CSV_RECORD;
  reader->error[0] = '\0';
  csv_parser_init(&reader->parser, &checked_format, max_record_size);
  return reader;
}

/** {@inheritdoc} */
struct csv_reader *csv_reader_create(FILE *stream, const struct csv_format *format, size_t max_record_size) {
  return csv_reader_create_with_block(stream, format, max_record_size, BLOCK_SIZE);
}

/** {@inheritdoc} */
enum csv_status csv_read_record(struct csv_reader *reader, const struct csv_record **record_out) {
  if (record_out != NULL) {
    *record_out = NULL;
  }
  if (reader == NULL) {
    return CSV_FAILURE;
  }
  // The end and a failure stay.
  if (reader->status != CSV_RECORD) {
    return reader->status;
  }
  if (record_out == NULL) {
    // The text is fixed, and fits.
    (void)snprintf(reader->error, sizeof(reader->error), "there is nowhere to put the record");
    reader->status = CSV_FAILURE;
    return CSV_FAILURE;
  }
  enum csv_parser_result result = parse_record(reader);
  if (result == CSV_PARSER_RECORD) {
    *record_out = &reader->parser.builder.record;
    return CSV_RECORD;
  }
  if (result == CSV_PARSER_END) {
    reader->status = CSV_END;
    return CSV_END;
  }
  write_error(reader);
  reader->status = CSV_FAILURE;
  return CSV_FAILURE;
}

/** {@inheritdoc} */
const char *csv_reader_error(const struct csv_reader *reader) {
  if (reader == NULL) {
    return "there is no reader";
  }
  return reader->error;
}

/** {@inheritdoc} */
void csv_reader_destroy(struct csv_reader *reader) {
  if (reader == NULL) {
    return;
  }
  csv_parser_clear(&reader->parser);
  free(reader->block);
  free(reader);
}
