/**
 * @file parser_unit_tests.h
 * @brief The function that runs the tests of the parser.
 */

#ifndef PARSER_UNIT_TESTS_H
#define PARSER_UNIT_TESTS_H

/**
 * Run the unit tests of the parser's table: that it is complete, and that a text may end in the
 * states that it names, and in no other one.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_parser_unit_tests(void);

#endif // PARSER_UNIT_TESTS_H
