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
 * @file main.c
 * @brief Run every group of tests, and count the memory blocks.
 */

#include <stddef.h>
#include <allocator_counter_groups.h>
#include <test.h>
#include "allocation_unit_tests.h"
#include "error_unit_tests.h"
#include "parse_record_unit_tests.h"
#include "parser_unit_tests.h"
#include "random_unit_tests.h"
#include "read_table_unit_tests.h"
#include "reader_unit_tests.h"
#include "write_record_unit_tests.h"
#include "writer_unit_tests.h"

/**
 * The groups, in the order in which they run.
 */
static const struct unit_test_group groups[] = {
  {"writing a record", run_write_record_unit_tests, NULL},
  {"writing a table", run_writer_unit_tests, NULL},
  {"the parser", run_parser_unit_tests, NULL},
  {"the reader", run_reader_unit_tests, NULL},
  {"reading a table", run_read_table_unit_tests, NULL},
  {"parsing a record", run_parse_record_unit_tests, NULL},
  {"errors and statuses", run_error_unit_tests, NULL},
  {"random records and texts", run_random_unit_tests, NULL},
  {"missing memory", run_allocation_unit_tests, NULL},
};

/**
 * Run the tests.
 *
 * @return int
 *   EXIT_SUCCESS when every test passed, and no group left an open file or a block of memory;
 *   otherwise EXIT_FAILURE.
 */
int main(void) {
  return allocator_counter_run_groups(groups, sizeof(groups) / sizeof(groups[0]));
}
