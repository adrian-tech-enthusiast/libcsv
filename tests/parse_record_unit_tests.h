#ifndef PARSE_RECORD_UNIT_TESTS_H
#define PARSE_RECORD_UNIT_TESTS_H

/**
 * Run the unit tests of csv_parse_record(): the texts that hold one record, the
 * ones that are refused, and each allocation failed in turn.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_parse_record_unit_tests(void);

#endif // PARSE_RECORD_UNIT_TESTS_H
