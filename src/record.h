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

#include <stddef.h>
#include <allocator_list.h>
#include "../include/csv_record.h"
#include "../include/csv_status_codes.h"

/**
 * A record that grows. The next record uses its three blocks again.
 *
 * The fields lie one after another in the text, each with a zero byte after it. The text can move
 * while it grows, so the record is set only by csv_internal_record_builder_finish().
 */
struct csv_record_builder {

  /**
   * The record, which shows what the three lists hold. It stands first, so that the address of a
   * record that a caller owns is the one of its builder.
   *
   * @var struct csv_record record.
   */
  struct csv_record record;

  /**
   * The bytes of all fields, a list of char.
   *
   * @var struct allocator_list text.
   */
  struct allocator_list text;

  /**
   * Where each field stands, a list of const char *. They are NULL until the record is finished.
   *
   * @var struct allocator_list fields.
   */
  struct allocator_list fields;

  /**
   * The length of each field, a list of size_t.
   *
   * @var struct allocator_list lengths.
   */
  struct allocator_list lengths;

  /**
   * Where the open field starts in the text.
   *
   * @var size_t field_start.
   */
  size_t field_start;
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
 *   The builder, whose record is empty.
 * @param size_t text_length
 *   The length of the text.
 *
 * @return enum csv_status
 *   CSV_OK or CSV_NO_MEMORY.
 */
enum csv_status csv_internal_record_builder_reserve(struct csv_record_builder *builder, size_t text_length);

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
 * @return enum csv_status
 *   CSV_OK or CSV_NO_MEMORY.
 */
enum csv_status csv_internal_record_builder_add_byte(struct csv_record_builder *builder, char byte);

/**
 * Add several bytes to the open field.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 * @param const char *bytes
 *   The bytes, length of them.
 * @param size_t length
 *   The number of bytes, at least 1.
 *
 * @return enum csv_status
 *   CSV_OK or CSV_NO_MEMORY. Then none of them was added.
 */
enum csv_status csv_internal_record_builder_add_bytes(struct csv_record_builder *builder, const char *bytes, size_t length);

/**
 * End the open field. The next byte starts another one.
 *
 * @param struct csv_record_builder *builder
 *   The builder.
 *
 * @return enum csv_status
 *   CSV_OK or CSV_NO_MEMORY.
 */
enum csv_status csv_internal_record_builder_end_field(struct csv_record_builder *builder);

/**
 * Show the fields in the record, once the last one has ended.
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
