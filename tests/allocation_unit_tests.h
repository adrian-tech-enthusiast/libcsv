/**
 * @file allocation_unit_tests.h
 * @brief The function that runs the tests of missing memory.
 */

#ifndef ALLOCATION_UNIT_TESTS_H
#define ALLOCATION_UNIT_TESTS_H

/**
 * Test what the library does when there is no memory: each allocation of each job
 * fails in turn, first only that one, and then all from that one on. Every
 * failure must be reported, and no block may be left. The counter of test_memory.h
 * makes them fail.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_allocation_unit_tests(void);

#endif // ALLOCATION_UNIT_TESTS_H
