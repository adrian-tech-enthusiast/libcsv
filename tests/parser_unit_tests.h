/**
 * @file parser_unit_tests.h
 * @brief The function that runs the tests of the parser.
 */

#ifndef PARSER_UNIT_TESTS_H
#define PARSER_UNIT_TESTS_H

/**
 * Run the unit tests of the reasons for a refusal, also of those that no file and
 * no text here can give.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_parser_unit_tests(void);

#endif // PARSER_UNIT_TESTS_H
