/**
 * @file files.c
 * @brief The temporary files that several tests read and write.
 */

#include <test.h>
#include "files.h"
#include "text_cases.h"

/** {@inheritdoc} */
FILE *open_text(const char *text) {
  char bytes[MAX_TEXT_LENGTH];
  size_t length = copy_case_text(text, bytes);
  return unit_test_open_text(bytes, length);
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
