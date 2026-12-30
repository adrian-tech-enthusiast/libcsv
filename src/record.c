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
 * @brief The memory of a record: three blocks that grow with it.
 */

#include <allocator.h>
#include "record.h"

/**
 * The most room that a text gets before it is read. A longer one grows from there, so that a
 * very long text that is wrong at its beginning is refused for that, and not because so much
 * memory is missing.
 */
#define FIRST_TEXT_SIZE 4096

/**
 * Make sure that one more byte of text has room.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
static int make_room_for_byte(struct csv_record_builder *builder) {
  // allocator_make_room() asks this too. Asked here, most bytes need no call of it.
  if (builder->text_length < builder->text_capacity) {
    return 0;
  }
  char *text = allocator_make_room(builder->record.text, builder->text_length, &builder->text_capacity, sizeof(char));
  if (text == NULL) {
    return 1;
  }
  builder->record.text = text;
  return 0;
}

/**
 * Make sure that one more field has room.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
static int make_room_for_field(struct csv_record_builder *builder) {
  // length_capacity is never above field_capacity, because the lengths get their room last.
  if (builder->record.field_count < builder->length_capacity) {
    return 0;
  }
  struct csv_record *record = &builder->record;
  const char **fields = allocator_make_room(record->fields, record->field_count, &builder->field_capacity, sizeof(char *));
  if (fields == NULL) {
    return 1;
  }
  record->fields = fields;
  size_t *lengths = allocator_make_room(record->lengths, record->field_count, &builder->length_capacity, sizeof(size_t));
  if (lengths == NULL) {
    return 1;
  }
  record->lengths = lengths;
  return 0;
}

/**
 * Free the three blocks of a record, but not the record.
 *
 * @param const struct csv_record *record
 *   The record.
 */
static void free_blocks(const struct csv_record *record) {
  allocator_free(record->fields);
  allocator_free(record->lengths);
  allocator_free(record->text);
}

/** {@inheritdoc} */
void csv_internal_record_builder_init(struct csv_record_builder *builder) {
  builder->record.fields = NULL;
  builder->record.lengths = NULL;
  builder->record.text = NULL;
  builder->text_capacity = 0;
  builder->field_capacity = 0;
  builder->length_capacity = 0;
  csv_internal_record_builder_start(builder, 0);
}

/** {@inheritdoc} */
int csv_internal_record_builder_reserve(struct csv_record_builder *builder, size_t text_length) {
  // A field needs its bytes and a zero byte. That one has the place of the delimiter or the
  // line break after the field, and only the last field can be without one. Quotes make a
  // record shorter than its text: those around a field aren't kept, and two inside are one.
  size_t capacity = (text_length < FIRST_TEXT_SIZE) ? text_length + 1 : FIRST_TEXT_SIZE;
  builder->record.text = allocator_allocate(capacity, sizeof(char));
  if (builder->record.text == NULL) {
    return 1;
  }
  builder->text_capacity = capacity;
  return 0;
}

/** {@inheritdoc} */
void csv_internal_record_builder_start(struct csv_record_builder *builder, size_t line_number) {
  builder->record.field_count = 0;
  builder->record.line_number = line_number;
  builder->text_length = 0;
  builder->field_start = 0;
}

/** {@inheritdoc} */
int csv_internal_record_builder_add_byte(struct csv_record_builder *builder, char byte) {
  if (make_room_for_byte(builder) != 0) {
    return 1;
  }
  builder->record.text[builder->text_length] = byte;
  builder->text_length++;
  return 0;
}

/** {@inheritdoc} */
int csv_internal_record_builder_end_field(struct csv_record_builder *builder) {
  if (make_room_for_field(builder) != 0) {
    return 1;
  }

  // The zero byte isn't part of the field's length.
  size_t length = builder->text_length - builder->field_start;
  if (csv_internal_record_builder_add_byte(builder, '\0') != 0) {
    return 1;
  }
  builder->record.lengths[builder->record.field_count] = length;
  builder->record.field_count++;
  builder->field_start = builder->text_length;
  return 0;
}

/** {@inheritdoc} */
void csv_internal_record_builder_finish(struct csv_record_builder *builder) {
  struct csv_record *record = &builder->record;
  size_t field_start = 0;
  for (size_t i = 0; i < record->field_count; i++) {
    record->fields[i] = record->text + field_start;

    // The next field starts after this one's zero byte.
    field_start += record->lengths[i] + 1;
  }
}

/** {@inheritdoc} */
void csv_internal_record_builder_clear(struct csv_record_builder *builder) {
  free_blocks(&builder->record);
  csv_internal_record_builder_init(builder);
}

/** {@inheritdoc} */
void csv_record_destroy(struct csv_record *record) {
  if (record == NULL) {
    return;
  }
  free_blocks(record);
  allocator_free(record);
}
