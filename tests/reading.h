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
 * @file reading.h
 * @brief A whole text that was read: its records, and how the reading ended.
 */

#ifndef READING_H
#define READING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include "../include/csv.h"
#include "text_cases.h"

/**
 * More records than a text of these tests holds. A reader that never ends stops here.
 */
#define MAX_RECORD_COUNT 100

/**
 * What a reader gave until it ended.
 */
struct reading {

  /**
   * The records.
   *
   * @var struct description description.
   */
  struct description description;

  /**
   * How many there were.
   *
   * @var size_t record_count.
   */
  size_t record_count;

  /**
   * The last answer: CSV_END or CSV_RECORD_FAILED, or CSV_RECORD when it never ended.
   *
   * @var enum csv_record_status status.
   */
  enum csv_record_status status;

  /**
   * What the last answer left as the error.
   *
   * @var struct csv_error error.
   */
  struct csv_error error;

  /**
   * What the last answer left as the record. It has to be NULL.
   *
   * @var const struct csv_record *record.
   */
  const struct csv_record *record;

  /**
   * CSV_OK when each record was written into the copy; otherwise the last refusal.
   *
   * @var enum csv_status copy_status.
   */
  enum csv_status copy_status;
};

/**
 * Tell whether two errors are the same in each field.
 *
 * @param const struct csv_error *first
 *   An error.
 * @param const struct csv_error *second
 *   Another one.
 *
 * @return bool
 *   True when they are.
 */
bool is_same_error(const struct csv_error *first, const struct csv_error *second);

/**
 * Read all the records of a reader.
 *
 * @param struct csv_reader *reader
 *   The reader.
 * @param FILE *copy
 *   Receives each record again, or NULL.
 * @param struct reading *reading
 *   Receives what the reader gave.
 */
void read_to_end(struct csv_reader *reader, FILE *copy, struct reading *reading);

/**
 * Tell whether a reading has ended as it should: without a record, with a reason only
 * for a failure, and with the same answer and the same error when the reader is asked again.
 *
 * @param struct csv_reader *reader
 *   The reader, after read_to_end().
 * @param const struct reading *reading
 *   What it gave.
 *
 * @return bool
 *   True when it has.
 */
bool is_ended(struct csv_reader *reader, const struct reading *reading);

#endif // READING_H
