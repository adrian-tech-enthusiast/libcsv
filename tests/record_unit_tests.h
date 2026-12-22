#ifndef RECORD_UNIT_TESTS_H
#define RECORD_UNIT_TESTS_H

/**
 * Run the unit tests of a record that grows, at the sizes that no file here can
 * reach: where twice as much is more than a size_t holds.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_record_unit_tests(void);

#endif // RECORD_UNIT_TESTS_H
