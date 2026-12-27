/**
 * @file write_record_unit_tests.h
 * @brief The function that runs the tests of csv_write_record().
 */

#ifndef WRITE_RECORD_UNIT_TESTS_H
#define WRITE_RECORD_UNIT_TESTS_H

/**
 * Run the unit tests of csv_write_record(): the bytes of each kind of record,
 * each refusal, and a write that fails at each byte.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_write_record_unit_tests(void);

#endif // WRITE_RECORD_UNIT_TESTS_H
