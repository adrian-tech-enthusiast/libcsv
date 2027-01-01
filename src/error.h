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
 * @file error.h
 * @brief Fill the struct csv_error of a caller.
 */

#ifndef ERROR_H
#define ERROR_H

#include <stddef.h>
#include "../include/csv_status_codes.h"

/**
 * Say that a call worked: CSV_OK, no line, no number of the system and no reason.
 *
 * @param struct csv_error *error
 *   The error. With NULL, nothing is written.
 */
void csv_internal_clear_error(struct csv_error *error);

/**
 * Say why something is refused, and where. The number of the system becomes 0.
 *
 * @param struct csv_error *error
 *   The error. With NULL, nothing is written.
 * @param enum csv_status status
 *   The kind of the refusal.
 * @param size_t line
 *   The line that it is about, or 0.
 * @param const char *reason
 *   The reason, without the line. One that is too long for the room is cut behind a whole
 *   character of UTF-8.
 */
void csv_internal_set_error(struct csv_error *error, enum csv_status status, size_t line, const char *reason);

/**
 * Hand the error of an object over to the caller.
 *
 * @param struct csv_error *error
 *   The caller's error. With NULL, nothing is written.
 * @param const struct csv_error *own_error
 *   The error of the object.
 */
void csv_internal_copy_error(struct csv_error *error, const struct csv_error *own_error);

#endif // ERROR_H
