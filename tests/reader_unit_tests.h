/*
  +----------------------------------------------------------------------+
  | Copyright 2026 Adrián Morelos                                        |
  +----------------------------------------------------------------------+
  | This source file is subject to the Apache License 2.0 that is        |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at                                        |
  | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
  |                                                                      |
  | SPDX-License-Identifier: Apache-2.0                                  |
  +----------------------------------------------------------------------+
  | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
  +----------------------------------------------------------------------+
*/

/**
 * @file reader_unit_tests.h
 * @brief The function that runs the tests of the reader.
 */

#ifndef READER_UNIT_TESTS_H
#define READER_UNIT_TESTS_H

/**
 * Run the unit tests of the reader: what each text gives, read in blocks of
 * several sizes from a file and from a pipe, the limit, the calls that are
 * refused, and a file that can't be read.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_reader_unit_tests(void);

#endif // READER_UNIT_TESTS_H
