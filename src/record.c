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
 * @file record.c
 * @brief The memory of a record: three lists that grow with it.
 */

#include <string.h>
#include <allocator.h>
#include <allocator_list.h>
#include "record.h"

/**
 * The most room that a text gets before it is read. A longer one grows from there, so that a
 * very long text that is wrong at its beginning is refused for that, and not because so much
 * memory is missing.
 */
#define FIRST_TEXT_SIZE 4096

/** {@inheritdoc} */
void csv_internal_record_builder_init(struct csv_record_builder *builder) {
  allocator_list_start(&builder->text, sizeof(char));
  allocator_list_start(&builder->fields, sizeof(const char *));
  allocator_list_start(&builder->lengths, sizeof(size_t));
  csv_internal_record_builder_start(builder, 0);
}

/** {@inheritdoc} */
void csv_internal_record_builder_start(struct csv_record_builder *builder, size_t line_number) {
  allocator_list_clear(&builder->text);
  allocator_list_clear(&builder->fields);
  allocator_list_clear(&builder->lengths);
  builder->record = (struct csv_record){.line_number = line_number};
  builder->field_start = 0;
}

/** {@inheritdoc} */
enum csv_status csv_internal_record_builder_reserve(struct csv_record_builder *builder, size_t text_length) {
  // A field needs its bytes and a zero byte. That one has the place of the delimiter or the
  // line break after the field, and only the last field can be without one. Quotes make a
  // record shorter than its text: those around a field aren't kept, and two inside are one.
  size_t size = (text_length < FIRST_TEXT_SIZE) ? text_length + 1 : FIRST_TEXT_SIZE;
  const char *place = allocator_list_add_many(&builder->text, size);
  if (place == NULL) {
    return CSV_NO_MEMORY;
  }

  // The list keeps the room that it made for these bytes.
  allocator_list_clear(&builder->text);
  return CSV_OK;
}

/** {@inheritdoc} */
enum csv_status csv_internal_record_builder_add_byte(struct csv_record_builder *builder, char byte) {
  char *place = allocator_list_add(&builder->text);
  if (place == NULL) {
    return CSV_NO_MEMORY;
  }
  *place = byte;
  return CSV_OK;
}

/** {@inheritdoc} */
enum csv_status csv_internal_record_builder_add_bytes(struct csv_record_builder *builder, const char *bytes, size_t length) {
  char *place = allocator_list_add_many(&builder->text, length);
  if (place == NULL) {
    return CSV_NO_MEMORY;
  }
  memcpy(place, bytes, length);
  return CSV_OK;
}

/** {@inheritdoc} */
enum csv_status csv_internal_record_builder_end_field(struct csv_record_builder *builder) {
  const char **field = allocator_list_add(&builder->fields);
  if (field == NULL) {
    return CSV_NO_MEMORY;
  }
  *field = NULL;
  size_t *length = allocator_list_add(&builder->lengths);
  if (length == NULL) {
    return CSV_NO_MEMORY;
  }

  // The zero byte isn't part of the field's length.
  *length = builder->text.count - builder->field_start;
  enum csv_status status = csv_internal_record_builder_add_byte(builder, '\0');
  builder->field_start = builder->text.count;
  return status;
}

/** {@inheritdoc} */
void csv_internal_record_builder_finish(struct csv_record_builder *builder) {
  const char *field = builder->text.items;
  const char **fields = builder->fields.items;
  const size_t *lengths = builder->lengths.items;
  for (size_t i = 0; i < builder->lengths.count; i++) {
    fields[i] = field;

    // The next field starts after this one's zero byte.
    field += lengths[i] + 1;
  }
  builder->record.fields = fields;
  builder->record.lengths = lengths;
  builder->record.field_count = builder->lengths.count;
}

/** {@inheritdoc} */
void csv_internal_record_builder_clear(struct csv_record_builder *builder) {
  allocator_list_free(&builder->text);
  allocator_list_free(&builder->fields);
  allocator_list_free(&builder->lengths);
  csv_internal_record_builder_start(builder, 0);
}

/** {@inheritdoc} */
void csv_record_destroy(struct csv_record **record) {
  if (record == NULL || *record == NULL) {
    return;
  }

  // csv_parse_record() gives the address of a builder, whose first field is the record.
  struct csv_record_builder *builder = (struct csv_record_builder *)*record;
  csv_internal_record_builder_clear(builder);
  allocator_free(builder);
  *record = NULL;
}
