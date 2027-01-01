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
 * @file text_cases.c
 * @brief The texts that several tests read, and how a record is described.
 */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <num_size.h>
#include "text_cases.h"

/**
 * The format of many spreadsheets where a comma is the decimal separator.
 */
static const struct csv_format semicolon_format = {.delimiter = ';', .quote = '"'};

/**
 * Fields between tabs, with another quote.
 */
static const struct csv_format tab_format = {.delimiter = '\t', .quote = '\''};

/** {@inheritdoc} */
const struct text_case text_cases[] = {
  {"LF", NULL, "a,b\nc,d\n", 2, "1[a][b] 2[c][d]", ""},
  {"CRLF", NULL, "a,b\r\nc,d\r\n", 2, "1[a][b] 2[c][d]", ""},
  {"LF and CRLF in one file", NULL, "a\r\nb\nc\r\n", 3, "1[a] 2[b] 3[c]", ""},
  {"no line break at the end", NULL, "a,b\nc,d", 2, "1[a][b] 2[c][d]", ""},
  {"a CR as the last byte", NULL, "a\nb\r", 2, "1[a] 2[b]", ""},
  {"an empty file", NULL, "", 0, "", ""},
  {"an empty line alone", NULL, "\n", 1, "1", ""},
  {"a CR alone", NULL, "\r", 1, "1", ""},
  {"empty lines before a row", NULL, "\n\r\n\na", 4, "1 2 3 4[a]", ""},
  {"an empty line at the end", NULL, "a\n\n", 2, "1[a] 2", ""},

  {"one empty field", NULL, "\"\"\n", 1, "1[]", ""},
  {"one empty field, no line break", NULL, "\"\"", 1, "1[]", ""},
  {"a delimiter alone", NULL, ",", 1, "1[][]", ""},
  {"a delimiter at the end of a line", NULL, "a,\nb,\r\nc,", 3, "1[a][] 2[b][] 3[c][]", ""},
  {"a delimiter before a CR at the end", NULL, "a,\r", 1, "1[a][]", ""},
  {"three empty fields", NULL, ",,\n", 1, "1[][][]", ""},
  {"empty fields in quotes", NULL, "\"\",\"\"\n", 1, "1[][]", ""},

  {"a quoted field after an empty one", NULL, ",\"a\"\n", 1, "1[][a]", ""},
  {"a quoted field after two empty ones", NULL, ",,\"a\"\n", 1, "1[][][a]", ""},

  {"a delimiter in quotes", NULL, "\"a,b\",c\n", 1, "1[a,b][c]", ""},
  {"doubled quotes", NULL, "\"say \"\"hi\"\"\",c\n", 1, "1[say \"hi\"][c]", ""},
  {"a doubled quote alone", NULL, "\"\"\"\"\n", 1, "1[\"]", ""},
  {"a CRLF in quotes is one line", NULL, "\"a\r\nb\",c\nd\n", 2, "1[a\r\nb][c] 3[d]", ""},
  {"a CR in quotes is no line", NULL, "\"a\rb\"\nc\n", 2, "1[a\rb] 2[c]", ""},
  {"two LFs in quotes", NULL, "\"a\n\nb\"\nc\n", 2, "1[a\n\nb] 4[c]", ""},
  {"quoted fields before a CRLF and the end", NULL, "\"a\"\r\n\"b\"", 2, "1[a] 2[b]", ""},
  {"a quoted field before a CR at the end", NULL, "\"a\"\r", 1, "1[a]", ""},
  {"quotes in a field without quotes", NULL, "5\" disk,b\"\"\n", 1, "1[5\" disk][b\"\"]", ""},
  {"a quote after a space", NULL, " \"a\",b\n", 1, "1[ \"a\"][b]", ""},
  {"a delimiter in quotes after a space", NULL, "a, \"b,c\"\n", 1, "1[a][ \"b][c\"]", ""},

  {"spaces, which are kept", NULL, " a , b c ,\t\n", 1, "1[ a ][ b c ][\t]", ""},
  {"letters above 127", NULL, "caf\xC3\xA9,\"\xE2\x82\xAC\"\n", 1, "1[caf\xC3\xA9][\xE2\x82\xAC]", ""},
  {"rows of different lengths", NULL, "a\nb,c\n\nd,e,f\n", 4, "1[a] 2[b][c] 3 4[d][e][f]", ""},
  {"a semicolon as the delimiter", &semicolon_format, "1,5;\"a;b\"\n", 1, "1[1,5][a;b]", ""},
  {"a tab and another quote", &tab_format, "'a\tb'\t'it''s'\t\"c\"\n", 1, "1[a\tb][it's][\"c\"]", ""},

  {"a byte-order mark alone", NULL, "\xEF\xBB\xBF", 0, "", ""},
  {"a byte-order mark before a field", NULL, "\xEF\xBB\xBFid,b\n", 1, "1[id][b]", ""},
  {"a byte-order mark before a quote", NULL, "\xEF\xBB\xBF\"a,b\"\n", 1, "1[a,b]", ""},
  {"a byte-order mark before an empty line", NULL, "\xEF\xBB\xBF\nb", 2, "1 2[b]", ""},
  {"only the first byte-order mark is dropped", NULL, "\xEF\xBB\xBF\xEF\xBB\xBFid", 1, "1[\xEF\xBB\xBFid]", ""},
  {"a byte-order mark on a later line", NULL, "i\n\xEF\xBB\xBFj", 2, "1[i] 2[\xEF\xBB\xBFj]", ""},
  {"two bytes of a byte-order mark", NULL, "\xEF\xBB", 1, "1[\xEF\xBB]", ""},
  {"two bytes of a byte-order mark and a letter", NULL, "\xEF\xBBx,b", 1, "1[\xEF\xBBx][b]", ""},

  {"a zero byte at the start", NULL, "@", 0, "", "line 1: it holds a zero byte"},
  {"a zero byte in a field", NULL, "a\nb@c\nd\n", 1, "1[a]", "line 2: it holds a zero byte"},
  {"a zero byte after a delimiter", NULL, "a,@", 0, "", "line 1: it holds a zero byte"},
  {"a zero byte in quotes", NULL, "\"a\n@\"\n", 0, "", "line 2: it holds a zero byte"},
  {"a zero byte after a closing quote", NULL, "\"a\"@", 0, "", "line 1: it holds a zero byte"},
  {"a zero byte after a CR", NULL, "a\r@", 0, "", "line 1: it holds a zero byte"},

  {"an open quote, three lines before the end", NULL, "a\n\"b\nc\nd\n", 1, "1[a]", "line 2: the quote that opens here never closes"},
  {"an open quote in a later field", NULL, "\"a\nb\",\"c\nd", 0, "", "line 2: the quote that opens here never closes"},
  {"an opening quote as the last byte", NULL, "a,\"", 0, "", "line 1: the quote that opens here never closes"},
  {"a doubled quote as the last bytes", NULL, "\"a\"\"", 0, "", "line 1: the quote that opens here never closes"},
  {"an open quote, and a doubled one a line later", NULL, "\"a\n\"\"b", 0, "", "line 1: the quote that opens here never closes"},

  {"text after a closing quote", NULL, "a\n\"b\"c\nd\n", 1, "1[a]", "line 2: there is text after a closing quote"},
  {"a space after a closing quote", NULL, "\"a\n\" ,b\n", 0, "", "line 2: there is text after a closing quote"},
  {"a CR before a letter", NULL, "a\nb\rc\nd\n", 1, "1[a]", "line 2: a CR has no LF after it"},
  {"a CR before a letter, on the second line of a record", NULL, "\"a\nb\"\rc\n", 0, "", "line 2: a CR has no LF after it"},
  {"two CRs before an LF", NULL, "a\r\r\n", 0, "", "line 1: a CR has no LF after it"},
  {"a CR before a delimiter", NULL, "a\r,\n", 0, "", "line 1: a CR has no LF after it"},
  {"a CR before a quote", NULL, "a\r\"\n", 0, "", "line 1: a CR has no LF after it"},
};

/** {@inheritdoc} */
const size_t text_case_count = sizeof(text_cases) / sizeof(text_cases[0]);

/** {@inheritdoc} */
const char damaged_table[] = "city,country,note\r\n\"Quito, EC\",\"Ecu\"\"ador\",\r\nLima,Peru,\"by\nthe sea\"\n";

/** {@inheritdoc} */
const size_t damaged_table_length = sizeof(damaged_table) - 1;

/**
 * Add bytes to a description. What doesn't fit is left out, and the comparison
 * then fails.
 *
 * @param struct description *description
 *   The description.
 * @param const char *bytes
 *   The bytes.
 * @param size_t length
 *   The number of bytes.
 */
static void append(struct description *description, const char *bytes, size_t length) {
  size_t room = sizeof(description->text) - description->length - 1;
  size_t copied_length = num_smaller_size(length, room);
  memcpy(description->text + description->length, bytes, copied_length);
  description->length += copied_length;
  description->text[description->length] = '\0';
}

/** {@inheritdoc} */
size_t copy_case_text(const char *text, char *copy, size_t size) {
  size_t length = strlen(text);
  size_t copied_length = num_smaller_size(length, size);
  for (size_t i = 0; i < copied_length; i++) {
    copy[i] = (text[i] == '@') ? '\0' : text[i];
  }
  return length;
}

/** {@inheritdoc} */
void start_description(struct description *description) {
  description->text[0] = '\0';
  description->length = 0;
}

/** {@inheritdoc} */
void describe_record(struct description *description, const struct csv_record *record) {
  char line[32];
  const char *separator = (description->length > 0) ? " " : "";
  int line_length = snprintf(line, sizeof(line), "%s%zu", separator, record->line_number);
  append(description, line, (size_t)line_length);
  for (size_t i = 0; i < record->field_count; i++) {
    const char *field = record->fields[i];
    size_t length = record->lengths[i];
    append(description, "[", 1);
    append(description, field, length);
    if (field[length] != '\0') {
      append(description, "!", 1);
    }
    append(description, "]", 1);
  }
}

/** {@inheritdoc} */
bool is_same_description(const struct description *first, const struct description *second) {
  bool is_full = (first->length + 1 >= sizeof(first->text));
  return !is_full && strcmp(first->text, second->text) == 0;
}
