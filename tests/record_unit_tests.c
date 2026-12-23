#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/record.h"
#include "malloc_wrapper.h"
#include "record_unit_tests.h"
#include "report.h"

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
 * @param size_t text_capacity
 *   The room of the text, all of it used.
 *
 * @return int
 *   The number of allocations it asked for; -1 when it didn't fail.
 */
static int count_text_allocations(size_t text_capacity) {
  struct csv_record_builder builder;
  csv_record_builder_init(&builder);
  builder.text_capacity = text_capacity;
  builder.text_length = text_capacity;
  // The blocks don't exist, so nothing may be allocated or written.
  malloc_wrapper_fail_call(1);
  int status = csv_record_builder_add_byte(&builder, 'a');
  int call_count = malloc_wrapper_call_count();
  malloc_wrapper_fail_call(0);
  return (status == 1) ? call_count : -1;
}

/**
 * End a cell when the room for the cells is full, with no memory left.
 *
 * @param size_t field_capacity
 *   The room for the cells, all of it used.
 *
 * @return int
 *   The number of allocations it asked for; -1 when it didn't fail.
 */
static int count_field_allocations(size_t field_capacity) {
  struct csv_record_builder builder;
  csv_record_builder_init(&builder);
  builder.field_capacity = field_capacity;
  builder.record.field_count = field_capacity;
  malloc_wrapper_fail_call(1);
  int status = csv_record_builder_end_cell(&builder);
  int call_count = malloc_wrapper_call_count();
  malloc_wrapper_fail_call(0);
  return (status == 1) ? call_count : -1;
}

/** {@inheritdoc} */
int run_record_unit_tests(void) {
  int call_count = count_text_allocations(LARGEST_TEXT_CAPACITY);
  int failures = report_check("csv_record_builder_add_byte()", (call_count == 1), "twice the room still has a size");
  call_count = count_text_allocations(LARGEST_TEXT_CAPACITY + 1);
  failures += report_check("csv_record_builder_add_byte()", (call_count == 0), "twice the room has no size");
  call_count = count_field_allocations(LARGEST_FIELD_CAPACITY);
  failures += report_check("csv_record_builder_end_cell()", (call_count == 1), "twice the cells still have a size");
  call_count = count_field_allocations(LARGEST_FIELD_CAPACITY + 1);
  failures += report_check("csv_record_builder_end_cell()", (call_count == 0), "twice the cells have no size");
  if (failures > 0) {
    printf("%d checks of a record that grows failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
