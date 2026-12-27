/**
 * @file test_memory.h
 * @brief The counter that all memory of the test program goes through.
 */

#ifndef TEST_MEMORY_H
#define TEST_MEMORY_H

#include <stddef.h>
#include <allocator_counter.h>

/**
 * Give the counter.
 *
 * @return struct allocator_counter*
 *   The counter, which lives as long as the program.
 */
struct allocator_counter *test_memory_counter(void);

/**
 * Put the counter before all memory. It has to be the first call of the program.
 *
 * @return int
 *   0 on success; otherwise 1.
 */
int test_memory_start(void);

/**
 * Count the blocks in use, for unit_test_run_groups().
 *
 * @param const void *context
 *   The counter.
 *
 * @return size_t
 *   The number of blocks.
 */
size_t test_memory_blocks(const void *context);

#endif // TEST_MEMORY_H
