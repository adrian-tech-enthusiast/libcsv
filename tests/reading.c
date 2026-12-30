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
 * @file reading.c
 * @brief A whole text that was read: its records, and how the reading ended.
 */

#include <stdio.h>
#include "reading.h"

/**
 * A record that is no answer. A reader has to take it away when it has none to give.
 */
static const struct csv_record earlier_record = {NULL, NULL, 0, 0, NULL};

/**
 * Take a record that a reader gave, before the next one takes its memory.
 *
 * @param struct reading *reading
 *   The reading, whose record isn't NULL.
 * @param FILE *copy
 *   Receives the record again, or NULL.
 */
static void take_record(struct reading *reading, FILE *copy) {
  describe_record(&reading->description, reading->record);
  reading->record_count++;
  if (copy != NULL) {
    reading->copy_status += csv_write_record(copy, NULL, reading->record->fields, reading->record->field_count);
  }
}

/** {@inheritdoc} */
void read_to_end(struct csv_reader *reader, FILE *copy, struct reading *reading) {
  start_description(&reading->description);
  reading->record_count = 0;
  reading->record = &earlier_record;
  reading->copy_status = 0;
  reading->status = csv_read_record(reader, &reading->record);
  while (reading->status == CSV_RECORD && reading->record_count < MAX_RECORD_COUNT) {
    take_record(reading, copy);
    reading->status = csv_read_record(reader, &reading->record);
  }
}

/** {@inheritdoc} */
int is_ended(struct csv_reader *reader, const struct reading *reading) {
  if (reading->status == CSV_RECORD || reading->record != NULL) {
    return 0;
  }
  const struct csv_record *record = &earlier_record;
  enum csv_status status = csv_read_record(reader, &record);
  if (status != reading->status || record != NULL) {
    return 0;
  }

  // Nowhere to put a record is no mistake any more, because there is none.
  status = csv_read_record(reader, NULL);
  const char *error = csv_reader_error(reader);
  int has_reason = (error[0] != '\0');
  int is_failure = (reading->status == CSV_FAILURE);
  return status == reading->status && has_reason == is_failure;
}
