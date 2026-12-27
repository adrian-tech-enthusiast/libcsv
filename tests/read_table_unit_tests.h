/**
 * @file read_table_unit_tests.h
 * @brief The function that runs the tests of csv_read_table().
 */

#ifndef READ_TABLE_UNIT_TESTS_H
#define READ_TABLE_UNIT_TESTS_H

/**
 * Run the unit tests of csv_read_table(): the header and each row, the
 * refusals with their reasons, the visitors, and the arguments that are
 * refused.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_read_table_unit_tests(void);

#endif // READ_TABLE_UNIT_TESTS_H
