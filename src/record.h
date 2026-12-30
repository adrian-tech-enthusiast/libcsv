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
 * @file record.h
 * @brief A record while it is read: it grows one byte and one field at a time.
 */

#ifndef RECORD_H
#define RECORD_H

#include "../include/csv.h"

/**
 * A record that grows. The next record uses its three blocks again.
 *
 * The fields lie one after another in the text, each with a zero byte after it.
 * The text can move while it grows, so the record's pointers are set only by
 * csv_internal_record_builder_finish().
 */
struct csv_record_builder {

  /**
   * The record. The builder owns its three blocks.
   *
   * @var struct csv_record record.
   */
  struct csv_record record;

  /**
   * The number of bytes used in the text.
   *
   * @var size_t text_length.
   */
  size_t text_length;

  /**
   * The number of bytes the text has room for.
   *
   * @var size_t text_capacity.
   */
  size_t text_capacity;

  /**
   * Where the open field starts in the text.
   *
   * @var size_t field_start.
   */
  size_t field_start;

  /**
   * The number of entries that the record's fields have room for.
   *
   * @var size_t field_capacity.
   */
  size_t field_capacity;

  /**
   * The number of entries that the record's lengths have room for.
   *
   * @var size_t length_capacity.
   */
  size_t length_capacity;
};

/**
 * Prepare a builder that has no blocks yet.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 */
void csv_internal_record_builder_init(struct csv_record_builder *builder);

/**
 * Take the room for the record of a text whose length is known, so that it doesn't grow in
 * small steps while the text is read. Only a text of 4096 bytes or more still grows.
 *
 * @param struct csv_record_builder *builder
 *   The builder, which has no blocks yet.
 * @param size_t text_length
 *   The length of the text.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
int csv_internal_record_builder_reserve(struct csv_record_builder *builder, size_t text_length);

/**
 * Start a new record, and forget the last one.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 * @param size_t line_number
 *   The line that the record starts on.
 */
void csv_internal_record_builder_start(struct csv_record_builder *builder, size_t line_number);

/**
 * Add a byte to the open field.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 * @param char byte
 *   The byte.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
int csv_internal_record_builder_add_byte(struct csv_record_builder *builder, char byte);

/**
 * End the open field. The next byte starts another one.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
int csv_internal_record_builder_end_field(struct csv_record_builder *builder);

/**
 * Point each entry of the record's fields at its text, once the last field has ended.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 */
void csv_internal_record_builder_finish(struct csv_record_builder *builder);

/**
 * Free the blocks of a builder, but not the builder.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 */
void csv_internal_record_builder_clear(struct csv_record_builder *builder);

#endif // RECORD_H
