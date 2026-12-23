#ifndef RECORD_UNIT_TESTS_H
#define RECORD_UNIT_TESTS_H

#include <allocator_counter.h>

/**
 * Run the unit tests of a record that grows, at the sizes that no file here can
 * reach: where twice as much is more than a size_t holds.
 *
 * @param struct allocator_counter *counter
 *   The counter that is set as the allocator.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_record_unit_tests(struct allocator_counter *counter);

#endif // RECORD_UNIT_TESTS_H
