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
 * @file files.h
 * @brief The temporary files that several tests read and write.
 */

#ifndef FILES_H
#define FILES_H

#include <stdio.h>

/**
 * Open a file that holds a text of these tests.
 *
 * @param const char *text
 *   The text, at most MAX_TEXT_LENGTH bytes. A @ stands for a zero byte.
 *
 * @return FILE*
 *   The file, at its start, which the caller closes; NULL when it can't be made, or the text is
 *   too long.
 */
FILE* open_text(const char *text);

/**
 * Open a stream that gives a text, and has an error from before.
 *
 * @param const char *text
 *   The text, at most MAX_TEXT_LENGTH bytes. A @ stands for a zero byte.
 *
 * @return FILE*
 *   The stream, which the caller closes; NULL when it can't be made or has no error, or the
 *   text is too long.
 */
FILE* open_text_with_error(const char *text);

/**
 * Close two files.
 *
 * @param FILE *first
 *   A file. NULL does nothing.
 * @param FILE *second
 *   Another one. NULL does nothing.
 *
 * @return int
 *   0 when both are closed without an error; otherwise another number.
 */
int close_files(FILE *first, FILE *second);

#endif // FILES_H
