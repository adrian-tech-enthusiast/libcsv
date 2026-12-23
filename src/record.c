#include <stdint.h>
#include <stdlib.h>
#include "record.h"

/**
 * The room for the text of the first record: more than most lines need.
 */
#define FIRST_TEXT_CAPACITY 256

/**
 * The room for the cells of the first record: more than most tables have.
 */
#define FIRST_FIELD_CAPACITY 16

/**
 * Give the room that a full block gets: twice as much.
 *
 * @param size_t capacity
 *   The number of elements it has room for.
 * @param size_t element_size
 *   The size of one element.
 *
 * @return size_t
 *   Twice the capacity; 0 when a block of that size can't exist.
 */
static size_t double_capacity(size_t capacity, size_t element_size) {
  size_t largest_capacity = SIZE_MAX / element_size;
  if (capacity > (largest_capacity / 2)) {
    return 0;
  }
  return capacity * 2;
}

/**
 * Make room for more text.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
static int grow_text(struct csv_record_builder *builder) {
  size_t capacity = FIRST_TEXT_CAPACITY;
  if (builder->text_capacity > 0) {
    capacity = double_capacity(builder->text_capacity, sizeof(char));
  }
  if (capacity == 0) {
    return 1;
  }
  char *text = realloc(builder->record.text, capacity);
  if (text == NULL) {
    return 1;
  }
  builder->record.text = text;
  builder->text_capacity = capacity;
  return 0;
}

/**
 * Make room for more cells.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
static int grow_fields(struct csv_record_builder *builder) {
  // The one check of the capacity is for both blocks below.
  _Static_assert(sizeof(size_t) <= sizeof(char *), "the lengths need more room than the check allows for");
  size_t capacity = FIRST_FIELD_CAPACITY;
  if (builder->field_capacity > 0) {
    capacity = double_capacity(builder->field_capacity, sizeof(char *));
  }
  if (capacity == 0) {
    return 1;
  }
  const char **fields = realloc(builder->record.fields, capacity * sizeof(char *));
  if (fields == NULL) {
    return 1;
  }
  builder->record.fields = fields;
  // When this one fails, the fields only have more room than they use.
  size_t *lengths = realloc(builder->record.lengths, capacity * sizeof(size_t));
  if (lengths == NULL) {
    return 1;
  }
  builder->record.lengths = lengths;
  builder->field_capacity = capacity;
  return 0;
}

/** {@inheritdoc} */
void csv_record_builder_init(struct csv_record_builder *builder) {
  builder->record.fields = NULL;
  builder->record.lengths = NULL;
  builder->record.text = NULL;
  builder->text_capacity = 0;
  builder->field_capacity = 0;
  csv_record_builder_start(builder, 0);
}

/** {@inheritdoc} */
void csv_record_builder_start(struct csv_record_builder *builder, size_t line_number) {
  builder->record.field_count = 0;
  builder->record.line_number = line_number;
  builder->text_length = 0;
  builder->cell_start = 0;
}

/** {@inheritdoc} */
int csv_record_builder_add_byte(struct csv_record_builder *builder, char byte) {
  if ((builder->text_length == builder->text_capacity) && (grow_text(builder) != 0)) {
    return 1;
  }
  builder->record.text[builder->text_length] = byte;
  builder->text_length++;
  return 0;
}

/** {@inheritdoc} */
int csv_record_builder_end_cell(struct csv_record_builder *builder) {
  size_t field_index = builder->record.field_count;
  if ((field_index == builder->field_capacity) && (grow_fields(builder) != 0)) {
    return 1;
  }
  // The zero byte isn't part of the cell's length.
  size_t length = builder->text_length - builder->cell_start;
  if (csv_record_builder_add_byte(builder, '\0') != 0) {
    return 1;
  }
  builder->record.lengths[field_index] = length;
  builder->record.field_count++;
  builder->cell_start = builder->text_length;
  return 0;
}

/** {@inheritdoc} */
void csv_record_builder_finish(struct csv_record_builder *builder) {
  struct csv_record *record = &builder->record;
  size_t cell_start = 0;
  for (size_t i = 0; i < record->field_count; i++) {
    record->fields[i] = record->text + cell_start;
    // The next cell starts after this one's zero byte.
    cell_start += record->lengths[i] + 1;
  }
}

/** {@inheritdoc} */
void csv_record_builder_clear(struct csv_record_builder *builder) {
  free(builder->record.fields);
  free(builder->record.lengths);
  free(builder->record.text);
  csv_record_builder_init(builder);
}

/** {@inheritdoc} */
void csv_record_destroy(struct csv_record *record) {
  if (record == NULL) {
    return;
  }
  free(record->fields);
  free(record->lengths);
  free(record->text);
  free(record);
}
