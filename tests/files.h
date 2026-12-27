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
 *   The file, at its start, which the caller closes; NULL when it can't be made.
 */
FILE *open_text(const char *text);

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
