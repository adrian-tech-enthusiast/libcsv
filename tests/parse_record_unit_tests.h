/**
 * @file parse_record_unit_tests.h
 * @brief The function that runs the tests of csv_parse_record().
 */

#ifndef PARSE_RECORD_UNIT_TESTS_H
#define PARSE_RECORD_UNIT_TESTS_H

/**
 * Run the unit tests of csv_parse_record(): the texts that hold one record, and
 * the ones that are refused.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_parse_record_unit_tests(void);

#endif // PARSE_RECORD_UNIT_TESTS_H
