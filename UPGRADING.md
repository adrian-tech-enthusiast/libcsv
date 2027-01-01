# Upgrading libcsv

What a program has to change for each new major version of libcsv, with the newest first.

## From version 4 to version 5

A file gives the same records, fields and line numbers as before, and a record the same bytes. Each
answer has a type of its own now: `enum csv_status` for a call that can fail in more than one way,
`enum csv_record_status` for a reader, and `bool` for a yes or no. Version 5 is linked with
liballocator 4 and libstr 6. A program that calls one of them itself finds what changes there on the
page `UPGRADING.md` of each.

**A refusal comes as a `struct csv_error`** with its kind, its line, its reason and the system's
number, in place of one text. `csv_error_text()` gives the text of version 4:

```diff
-enum csv_status status = csv_read_record(reader, &record);
+struct csv_error error;
+enum csv_record_status status = csv_read_record(reader, &record, &error);
-if (status == CSV_FAILURE) {
-  const char *reason = csv_reader_error(reader);
-  fprintf(stderr, "Error: %s.\n", reason);
+if (status == CSV_RECORD_FAILED) {
+  char text[CSV_ERROR_TEXT_SIZE];
+  csv_error_text(&error, text);
+  fprintf(stderr, "Error: %s.\n", text);
 }
```

The compiler finds each of these places:

| Version 4 | Version 5 |
|---|---|
| `csv_read_record(reader, &record)`, whose status is an `enum csv_status` with `CSV_FAILURE` | `csv_read_record(reader, &record, &error)`, whose status is an `enum csv_record_status` with `CSV_RECORD_FAILED`. The error may be `NULL` |
| `csv_reader_create(stream, format, limit)` | `csv_reader_create(stream, format, limit, &error)`, whose last argument may be `NULL` |
| `csv_reader_error(reader)` | gone. The error of `csv_read_record()` has it |
| `csv_parse_record(text, length, format, reason)`, which gives the record | `csv_parse_record(text, length, format, &record, &error)`, which gives a status |
| `csv_read_table(stream, &table, reason)` | `csv_read_table(stream, &table, &error)` |
| `int visit_row(row, context, reason)` | `enum csv_status visit_row(row, error, context)`. It gives `CSV_OK`, or `csv_refuse_row(error, "the city has no name")` |
| `csv_write_record(stream, format, fields, field_count)` | `csv_write_record(stream, format, fields, field_count, &system_error)`, whose last argument may be `NULL` |
| `csv_reader_destroy(reader)`, `csv_record_destroy(record)` | `csv_reader_destroy(&reader)`, `csv_record_destroy(&record)`, which set your pointer to `NULL` |

The compiler finds none of these:

- **A limit of 0 is refused.** `csv_reader_create()` gives `NULL` for it, and its error says why.
  Who wants no limit writes `CSV_NO_LIMIT`.
- **A table that names no limit has one:** `csv_read_table()` refuses a record above 1 MiB with
  `CSV_TOO_LARGE`. Write `.max_record_size = CSV_NO_LIMIT` for a table that can have larger ones, or
  a limit of your own.
- **A sum of statuses says nothing.** `status += csv_write_record(...)` compiles as long as `status`
  is an `int`. Compare each answer with `CSV_OK`.
- **The reason has no line.** `error.reason` is `it holds a zero byte`, and `error.line` the number.
  Who wants both in one text calls `csv_error_text()`. A reason of your own has 255 bytes for itself
  now: version 4 cut it earlier, because its line stood in the same room.
- **`csv_read_table()` has a status for each kind of refusal.** Version 4 gave 1 for each of them,
  so `status == 1` is only a wrong call now. Ask for `status != CSV_OK`.
- **A header that isn't the table's one has a status of its own.** Who compared the beginning of the
  reason with `line 1: the header ` asks for `CSV_WRONG_HEADER` now. An empty file has no header, so
  it gives `CSV_WRONG_FORM`.
- **`csv_reader_has_open_line()` gives a `bool`,** and so is `needs_last_line_break` one.
- **A call of `csv_read_record()` without a place for the record** is refused, and the reader goes
  on with the next call. Version 4 ended the reading for good.
- **A stream that was set to wide characters is refused,** for reading and for writing. Version 4
  read it like an empty file.

Nobody has to change this, but most programs that write a table get shorter by it: a
`struct csv_writer` writes the header and then each cell, also one with a count or a `double`, and
`csv_writer_finish()` says once whether all went well. It refuses a row with a cell too few or too
many, which `csv_write_record()` can't know.

It can help too that each subject has a header of its own, such as `csv_reader.h`, and that `csv.h`
includes them all. `csv_check_format()` tells whether a delimiter and a
quote can be used.

## From version 3 to version 4

`csv_read_table()` writes the line in front of the reason that your `visit_row` gives. The compiler
finds nothing here, so look at each `visit_row`:

| Your reason in version 3 | What `csv_read_table()` gives in version 4 |
|---|---|
| `the city has no name` | `line 2: the city has no name` |
| `line 2: the city has no name` | `line 2: line 2: the city has no name`, so leave the line out |

A reason has room for 255 bytes with its line. A longer one is cut, and ends with a whole character
of UTF-8. The room of the caller is written once, at the end: your function gets a room of its own.

## From version 2 to version 3

`csv_table_visitor` is `csv_visit_row_function` now, the type of the function that gets each row. A
program that only hands its function over in `visit_row` compiles as before. The compiler finds each
place that names the type.

## From version 1 to version 2

A file gives the same records, fields and line numbers as before, and a record the same bytes. Two
functions have other arguments, and the compiler finds each place:

| Version 1 | Version 2 |
|---|---|
| `csv_read_table(stream, columns, column_count, visitor, context, reason)` | `csv_read_table(stream, &table, reason)`: the four in the middle are the members `columns`, `column_count`, `visit_row` and `context` of a `struct csv_table`. Its `format` and its `max_record_size` can be left out |
| `csv_parse_record(text, length, format)` | `csv_parse_record(text, length, format, reason)`: it says why it refuses a text, in a `char reason[CSV_REASON_SIZE]` of yours |
| `CSV_TABLE_REASON_SIZE` | `CSV_REASON_SIZE`, with the same size |

Here the compiler finds nothing, but the library does something else:

- **`csv_write_record()` refuses a stream with an error.** After a write that failed, version 1 put
  the next record right behind the half one, and returned 0. A program that repairs the end of its
  file itself calls `clearerr()` before it writes on.
- **A reader refuses a stream with an error** before the first record. Version 1 gave all records,
  and then said that the file can't be read.
- **The last byte of a reason becomes 0** after each call of your function for a row. A reason of
  256 bytes without an end was read beyond its room before.
