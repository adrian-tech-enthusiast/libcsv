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
 * @file error.c
 * @brief The error of a call: why something is refused, and on which line.
 */

#include <stdint.h>
#include <stdio.h>
#include <str.h>
#include "error.h"

_Static_assert(SIZE_MAX <= UINT64_MAX, "libcsv needs a size_t of at most 64 bits: each sentence has room for numbers of 20 digits");

/** {@inheritdoc} */
void csv_internal_clear_error(struct csv_error *error) {
  if (error == NULL) {
    return;
  }
  error->status = CSV_OK;
  error->line = 0;
  error->system_error = 0;
  error->reason[0] = '\0';
}

/** {@inheritdoc} */
void csv_internal_set_error(struct csv_error *error, enum csv_status status, size_t line, const char *reason) {
  if (error == NULL) {
    return;
  }
  error->status = status;
  error->line = line;
  error->system_error = 0;
  str_copy_text_into(reason, error->reason, sizeof(error->reason));
}

/** {@inheritdoc} */
void csv_internal_copy_error(struct csv_error *error, const struct csv_error *own_error) {
  if (error != NULL) {
    *error = *own_error;
  }
}

/** {@inheritdoc} */
void csv_error_text(const struct csv_error *error, char text_out[static CSV_ERROR_TEXT_SIZE]) {
  const char *reason = (error == NULL) ? "" : error->reason;
  size_t line = (error == NULL) ? 0 : error->line;

  if (line == 0) {
    (void)snprintf(text_out, CSV_ERROR_TEXT_SIZE, "%s", reason); // It fits: the room is larger than a reason.
    return;
  }
  (void)snprintf(text_out, CSV_ERROR_TEXT_SIZE, "line %zu: %s", line, reason); // It fits, with a line of 20 digits.
}
