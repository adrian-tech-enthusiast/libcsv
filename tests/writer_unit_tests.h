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
 * @file writer_unit_tests.h
 * @brief The function that runs the tests of the writer of a table.
 */

#ifndef WRITER_UNIT_TESTS_H
#define WRITER_UNIT_TESTS_H

#include <stddef.h>

/**
 * Test csv_writer_start() and the functions that take its writer: whole tables, rows with a cell
 * too few or too many, arguments that are refused, a disk that gets full at any byte, and calls for
 * a writer that isn't started or is finished.
 *
 * @return size_t
 *   The number of failed checks.
 */
size_t run_writer_unit_tests(void);

#endif // WRITER_UNIT_TESTS_H
