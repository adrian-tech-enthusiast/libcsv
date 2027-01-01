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

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "reading.h"

/**
 * A record that is no answer. A reader has to take it away when it has none to give.
 */
static const struct csv_record earlier_record = {NULL, NULL, 0, 0};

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
    enum csv_status status = csv_write_record(copy, NULL, reading->record->fields, reading->record->field_count, NULL);
    reading->copy_status = (status == CSV_OK) ? reading->copy_status : status;
  }
}

/** {@inheritdoc} */
bool is_same_error(const struct csv_error *first, const struct csv_error *second) {
  if (first->status != second->status || first->line != second->line || first->system_error != second->system_error) {
    return false;
  }
  return strcmp(first->reason, second->reason) == 0;
}

/** {@inheritdoc} */
void read_to_end(struct csv_reader *reader, FILE *copy, struct reading *reading) {
  start_description(&reading->description);
  reading->record_count = 0;
  reading->record = &earlier_record;
  reading->copy_status = CSV_OK;
  reading->status = csv_read_record(reader, &reading->record, &reading->error);
  while (reading->status == CSV_RECORD && reading->record_count < MAX_RECORD_COUNT) {
    take_record(reading, copy);
    reading->status = csv_read_record(reader, &reading->record, &reading->error);
  }
}

/** {@inheritdoc} */
bool is_ended(struct csv_reader *reader, const struct reading *reading) {
  bool has_reason = (reading->error.reason[0] != '\0');
  bool is_failure = (reading->status == CSV_RECORD_FAILED);
  if (reading->status == CSV_RECORD || reading->record != NULL || has_reason != is_failure) {
    return false;
  }

  // A call without a place for the record is refused, and changes nothing in the reader.
  struct csv_error error;
  enum csv_record_status status = csv_read_record(reader, NULL, &error);
  if (status != CSV_RECORD_FAILED || error.status != CSV_BAD_ARGUMENT) {
    return false;
  }
  const struct csv_record *record = &earlier_record;
  status = csv_read_record(reader, &record, &error);
  return status == reading->status && record == NULL && is_same_error(&error, &reading->error);
}
