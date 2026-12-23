#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <test.h>
#include "../src/record.h"
#include "record_unit_tests.h"

/**
 * The largest text whose room can still be doubled.
 */
#define LARGEST_TEXT_CAPACITY (SIZE_MAX / 2)

/**
 * The largest number of cells whose room can still be doubled.
 */
#define LARGEST_FIELD_CAPACITY (SIZE_MAX / sizeof(char *) / 2)

/**
 * Add a byte to a full text, with no memory left.
 *
 * @param struct allocator_counter *counter
 *   The counter that is set as the allocator.
 * @param size_t text_capacity
 *   The room of the text, all of it used.
 *
 * @return int
 *   The number of allocations it asked for; -1 when it didn't fail.
 */
static int count_text_allocations(struct allocator_counter *counter, size_t text_capacity) {
  struct csv_record_builder builder;
  csv_record_builder_init(&builder);
  builder.text_capacity = text_capacity;
  builder.text_length = text_capacity;
  // The blocks don't exist, so nothing may be allocated or written.
  size_t earlier_call_count = allocator_counter_calls(counter);
  allocator_counter_fail_from(counter, 1);
  int status = csv_record_builder_add_byte(&builder, 'a');
  allocator_counter_fail_none(counter);
  size_t call_count = allocator_counter_calls(counter) - earlier_call_count;
  return (status == 1) ? (int)call_count : -1;
}

/**
 * End a cell when the room for the cells is full, with no memory left.
 *
 * @param struct allocator_counter *counter
 *   The counter that is set as the allocator.
 * @param size_t field_capacity
 *   The room for the cells, all of it used.
 *
 * @return int
 *   The number of allocations it asked for; -1 when it didn't fail.
 */
static int count_field_allocations(struct allocator_counter *counter, size_t field_capacity) {
  struct csv_record_builder builder;
  csv_record_builder_init(&builder);
  builder.field_capacity = field_capacity;
  builder.record.field_count = field_capacity;
  size_t earlier_call_count = allocator_counter_calls(counter);
  allocator_counter_fail_from(counter, 1);
  int status = csv_record_builder_end_cell(&builder);
  allocator_counter_fail_none(counter);
  size_t call_count = allocator_counter_calls(counter) - earlier_call_count;
  return (status == 1) ? (int)call_count : -1;
}

/** {@inheritdoc} */
int run_record_unit_tests(struct allocator_counter *counter) {
  int call_count = count_text_allocations(counter, LARGEST_TEXT_CAPACITY);
  int failures = unit_test_report("csv_record_builder_add_byte()", (call_count == 1), "twice the room still has a size");
  // One more than the largest wraps around to 0 bytes, which is refused anyway; two
  // more would ask for 2.
  call_count = count_text_allocations(counter, LARGEST_TEXT_CAPACITY + 2);
  failures += unit_test_report("csv_record_builder_add_byte()", (call_count == 0), "twice the room has no size");
  call_count = count_field_allocations(counter, LARGEST_FIELD_CAPACITY);
  failures += unit_test_report("csv_record_builder_end_cell()", (call_count == 1), "twice the cells still have a size");
  call_count = count_field_allocations(counter, LARGEST_FIELD_CAPACITY + 1);
  failures += unit_test_report("csv_record_builder_end_cell()", (call_count == 0), "twice the cells have no size");
  if (failures > 0) {
    printf("%d checks of a record that grows failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
