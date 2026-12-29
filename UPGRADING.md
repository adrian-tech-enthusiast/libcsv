# Upgrading libcsv

What a program has to change for each new major version of libcsv, with the newest first.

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
