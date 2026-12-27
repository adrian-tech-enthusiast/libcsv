/**
 * @file record.c
 * @brief The memory of a record: three blocks that grow with it.
 */
#include <allocator.h>
#include "record.h"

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
  // A call of the allocator for each byte would take 1.6 times as long.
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
 * Make sure that one more cell has room.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
static int make_room_for_cell(struct csv_record_builder *builder) {
  // The lengths get their room last, so both arrays have it.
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
void csv_internal_record_builder_start(struct csv_record_builder *builder, size_t line_number) {
  builder->record.field_count = 0;
  builder->record.line_number = line_number;
  builder->text_length = 0;
  builder->cell_start = 0;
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
int csv_internal_record_builder_end_cell(struct csv_record_builder *builder) {
  if (make_room_for_cell(builder) != 0) {
    return 1;
  }
  // The zero byte isn't part of the cell's length.
  size_t length = builder->text_length - builder->cell_start;
  if (csv_internal_record_builder_add_byte(builder, '\0') != 0) {
    return 1;
  }
  builder->record.lengths[builder->record.field_count] = length;
  builder->record.field_count++;
  builder->cell_start = builder->text_length;
  return 0;
}

/** {@inheritdoc} */
void csv_internal_record_builder_finish(struct csv_record_builder *builder) {
  struct csv_record *record = &builder->record;
  size_t cell_start = 0;
  for (size_t i = 0; i < record->field_count; i++) {
    record->fields[i] = record->text + cell_start;
    // The next cell starts after this one's zero byte.
    cell_start += record->lengths[i] + 1;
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
