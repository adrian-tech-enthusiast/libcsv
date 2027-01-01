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
 * @file reader.h
 * @brief The reader of a file, for the library and its tests.
 */

#ifndef READER_H
#define READER_H

#include <stdbool.h>
#include <stdio.h>
#include "../include/csv_reader.h"
#include "parser.h"

/**
 * The number of bytes that a reader of a program reads at a time: a few pages of memory, so
 * that a large file takes few calls and a small one little memory.
 */
#define CSV_READER_BLOCK_SIZE 16384

/**
 * A reader: it gives a file to its parser, one block after another.
 */
struct csv_reader {

  /**
   * The file. It is the caller's, and is never closed here.
   *
   * @var FILE *stream.
   */
  FILE *stream;

  /**
   * The bytes that were read last.
   *
   * @var char *block.
   */
  char *block;

  /**
   * The number of bytes that are read at a time, after the first block.
   *
   * @var size_t block_size.
   */
  size_t block_size;

  /**
   * The number of bytes in the block.
   *
   * @var size_t block_length.
   */
  size_t block_length;

  /**
   * The number of bytes of the block that the parser has taken.
   *
   * @var size_t block_position.
   */
  size_t block_position;

  /**
   * True once the first block was read.
   *
   * @var bool is_started.
   */
  bool is_started;

  /**
   * True once the file gave fewer bytes than it was asked for: it has ended, or it can't be read.
   *
   * @var bool is_exhausted.
   */
  bool is_exhausted;

  /**
   * What errno had after the last read. It says something only when the stream has an error.
   *
   * @var int system_error.
   */
  int system_error;

  /**
   * The parser, with the record. Its error is the one of the reader too.
   *
   * @var struct csv_parser parser.
   */
  struct csv_parser parser;

  /**
   * True once the end of the file ended a record, and no line break did. No record comes behind
   * that one, so it stays.
   *
   * @var bool has_open_line.
   */
  bool has_open_line;

  /**
   * The last answer. CSV_END and CSV_RECORD_FAILED stay. CSV_RECORD means that the reader can go
   * on, so it is the first value too, before any record.
   *
   * @var enum csv_record_status status.
   */
  enum csv_record_status status;
};

/**
 * Create a reader, or say why there is none.
 *
 * @param FILE *stream
 *   The file, not NULL. The reader begins where the stream stands at the first
 *   csv_read_record().
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 * @param size_t max_record_size
 *   The most bytes a record may take. 0 is no limit.
 * @param size_t block_size
 *   The number of bytes to read at a time, at least 1: CSV_READER_BLOCK_SIZE, or a small
 *   number in a test, so that a block ends anywhere in a record. The first block has room
 *   for the byte-order mark, whatever the size.
 * @param struct csv_error *error
 *   Receives the reason when the format is refused or there is no memory left; otherwise it
 *   stays as it is. It may be NULL.
 *
 * @return struct csv_reader*
 *   The reader, which csv_reader_destroy() frees; NULL after a refusal.
 */
struct csv_reader* csv_internal_reader_create(FILE *stream, const struct csv_format *format, size_t max_record_size, size_t block_size, struct csv_error *error);

#endif // READER_H
