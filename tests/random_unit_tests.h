/**
 * @file random_unit_tests.h
 * @brief The function that runs the tests with random records and texts.
 */

#ifndef RANDOM_UNIT_TESTS_H
#define RANDOM_UNIT_TESTS_H

/**
 * Run the tests that need many records: random ones written and read back, and
 * random texts that are read in both ways. Every run makes the same ones.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_random_unit_tests(void);

#endif // RANDOM_UNIT_TESTS_H
