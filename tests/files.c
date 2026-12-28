/**
 * @file files.c
 * @brief The temporary files that several tests read and write.
 */

#include <stdio.h>
#include <test.h>
#include "files.h"
#include "text_cases.h"

/** {@inheritdoc} */
FILE* open_text(const char *text) {
  char bytes[MAX_TEXT_LENGTH];
  size_t length = copy_case_text(text, bytes, sizeof(bytes));
  if (length > sizeof(bytes)) {
    return NULL;
  }
  return unit_test_open_text(bytes, length);
}

/** {@inheritdoc} */
FILE* open_text_with_error(const char *text) {
  char bytes[MAX_TEXT_LENGTH];
  size_t length = copy_case_text(text, bytes, sizeof(bytes));
  if (length > sizeof(bytes)) {
    return NULL;
  }
  FILE *stream = unit_test_open_pipe(bytes, length);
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
