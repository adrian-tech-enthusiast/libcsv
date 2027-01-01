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
 * @file files.c
 * @brief The temporary files that several tests read and write.
 */

#include <stdio.h>
#include <test_files.h>
#include "files.h"
#include "text_cases.h"

/** {@inheritdoc} */
FILE* open_text(const char *text) {
  char bytes[MAX_TEXT_LENGTH];
  size_t length = copy_case_text(text, bytes, sizeof(bytes));
  if (length > sizeof(bytes)) {
    return NULL;
  }
  return unit_test_open_bytes(bytes, length);
}

/** {@inheritdoc} */
FILE* open_text_with_error(const char *text) {
  char bytes[MAX_TEXT_LENGTH];
  size_t length = copy_case_text(text, bytes, sizeof(bytes));
  if (length > sizeof(bytes)) {
    return NULL;
  }
  FILE *stream = unit_test_open_pipe_bytes(bytes, length);
  if (stream == NULL) {
    return NULL;
  }

  // The stream can only be read, so this write fails, and the text stays as it is.
  (void)fputc('x', stream);
  if (ferror(stream) == 0) {
    fclose(stream);
    return NULL;
  }
  return stream;
}

/** {@inheritdoc} */
int close_files(FILE *first, FILE *second) {
  int status = 0;
  if (first != NULL) {
    status += fclose(first);
  }
  if (second != NULL) {
    status += fclose(second);
  }
  return status;
}
