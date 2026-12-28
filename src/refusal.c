/**
 * @file refusal.c
 * @brief Say why a text is refused, and on which line. Every reason of the library fits into
 *   CSV_REASON_SIZE. Only one that a program wrote can be too long.
 */

#include <stdio.h>
#include <strutils.h>
#include "refusal.h"

/** {@inheritdoc} */
const char* csv_internal_refusal_describe(enum csv_refusal_kind kind) {
  switch (kind) {
    case CSV_REFUSAL_NONE:
      return "it isn't refused";
    case CSV_REFUSAL_ZERO_BYTE:
      return "it holds a zero byte";
    case CSV_REFUSAL_OPEN_QUOTE:
      return "the quote that opens here never closes";
    case CSV_REFUSAL_TEXT_AFTER_QUOTE:
      return "there is text after a closing quote";
    case CSV_REFUSAL_LONE_CR:
      return "a CR has no LF after it";
    case CSV_REFUSAL_TOO_LARGE:
      return "the record is too large";
    case CSV_REFUSAL_NO_MEMORY:
      return "there is no memory left for the record";
    case CSV_REFUSAL_SECOND_RECORD:
      return "there is text after the record";
    case CSV_REFUSAL_READ_ERROR:
      return "the file can't be read";
    default:
      return "it is refused";
  }
}

/** {@inheritdoc} */
void csv_internal_refusal_write(const struct csv_refusal *refusal, char reason[CSV_REASON_SIZE]) {
  if (refusal->kind == CSV_REFUSAL_TOO_LARGE) {
    // It fits, with two numbers of 20 digits.
    (void)snprintf(reason, CSV_REASON_SIZE, "line %zu: the record that starts here is larger than %zu bytes", refusal->line_number, refusal->max_record_size);
    return;
  }
  const char *description = csv_internal_refusal_describe(refusal->kind);
  csv_internal_write_line_reason(refusal->line_number, description, reason);
}

/** {@inheritdoc} */
void csv_internal_write_line_reason(size_t line_number, const char *text, char reason[CSV_REASON_SIZE]) {
  int length = snprintf(reason, CSV_REASON_SIZE, "line %zu: %s", line_number, text);
  (void)st_end_cut_text(reason, CSV_REASON_SIZE, length); // A reason that was cut still says enough.
}

/** {@inheritdoc} */
void csv_internal_copy_reason(const char *text, char reason[CSV_REASON_SIZE]) {
  // It fits: the text was in such a room before, or is a short one of the library.
  (void)snprintf(reason, CSV_REASON_SIZE, "%s", text);
}
