# libcsv

| **Language** | **Coverage** |
|---|---|
| ![C11](.github/language.svg) | [![coverage](.github/coverage.svg)](https://github.com/adrian-tech-enthusiast/libcsv/actions/workflows/unit-tests.yml) |

A C library that reads and writes CSV files. You call one function per record and get its fields, or
the reason why the file is wrong. What you write, other programs read back as it was. The format is
the one of [RFC 4180](https://www.rfc-editor.org/rfc/rfc4180), the RFC for CSV.

## Features

- **One record at a time:** `csv_read_record()` gives the next record of a file, and
  `csv_parse_record()` reads one from a text. They do the job of PHP's `fgetcsv()` and
  `str_getcsv()`.
- **The format of RFC 4180:** delimiters, line breaks and doubled quotes inside quotes. Lines end
  with an LF or a CRLF, the last one also with nothing, and a UTF-8 byte-order mark at the start is
  dropped.
- **Nothing skipped in silence:** a quote that never closes, text after a closing quote, a zero
  byte, or a record over your limit ends the reading with a reason that names the line.
- **Large files:** a file is read in blocks, and the memory follows the longest record, not the
  file.
- **Quotes only where they are needed:** `csv_write_record()` writes one record, and quotes a field
  when it would read back as something else. It does the job of PHP's `fputcsv()`.
- **Your format:** a comma and a double quote by default, or a semicolon, a tab or any other ASCII
  character but a line break and a zero byte.
- **No half-checked records:** a missing field or a wrong format is refused before the first byte is
  written, and a write that fails gives an error.
- **A known header:** `csv_read_table()` checks the header name by name, gives your visitor
  only rows with exactly the header's number of fields, and names the line of each row that is
  refused, by the library or by you.
- **A last line that was cut off:** `csv_reader_has_open_line()` says when it has no line break, and
  `csv_read_table()` refuses such a file when you ask for that.
- **Your memory:** it comes from liballocator, so your program can replace `malloc()` in one place.

## Standards and papers

| Source | What the library takes from it | Where |
|---|---|---|
| [RFC 4180, Common Format and MIME Type for Comma-Separated Values (CSV) Files](https://www.rfc-editor.org/rfc/rfc4180) (IETF, 2005, informational), section 2 | the rules for line breaks, delimiters and quotes: 1, 2 and 4 to 7 | `csv_read_record()`, `csv_parse_record()`, `csv_write_record()` |

The RFC says about itself that it is no Internet standard: it writes down what most programs do.
This library differs from its section 2 in these points:

- **Line breaks (rule 1):** a line may also end with an LF alone, and `csv_write_record()` ends each
  one with an LF, not with a CRLF. A CR alone is refused, unless it ends the file.
- **A header (rule 3)** is a record like any other. Only `csv_read_table()` tells it apart: the
  first record must hold the names that the program gives.
- **The number of fields (rule 4)** can change from record to record, and each record says how many
  it has. An empty line is a record without fields, not one with an empty field. `csv_read_table()`
  refuses a row whose number of fields isn't that of the header.
- **A quote inside a field without quotes (rule 5)** is read as text. `csv_write_record()` never
  writes one: it quotes the field. A quote after a blank opens nothing either, so `a, "b,c"` has
  three fields: `a`, ` "b` and `c"`.
- **More than the RFC has:** another delimiter or quote, any byte but zero in a field, and a UTF-8
  byte-order mark at the start of a file, which is dropped. `csv_write_record()` quotes a field that
  starts with this mark, so that it stays.

## Requirements

You need a C compiler, such as `gcc` or `clang`. These libraries come first:

| Library | Version | What it does here |
|---|---|---|
| [liballocator](https://github.com/adrian-tech-enthusiast/liballocator#installation) | [3.2.0](https://github.com/adrian-tech-enthusiast/liballocator/releases/tag/v3.2.0) or later | gives the memory, and lets your program replace where it comes from |
| [libstr](https://github.com/adrian-tech-enthusiast/libstr#installation) | [5.6.0](https://github.com/adrian-tech-enthusiast/libstr/releases/tag/v5.6.0) or later | finds the byte-order mark, cuts a long name at a whole character, and tells whether each text is there |

The build also needs this one, which is only a header. `.github/build.sh` fetches it. A program
that uses libcsv doesn't need it:

| Library | Version | What it does here |
|---|---|---|
| [libnum](https://github.com/adrian-tech-enthusiast/libnum#installation) | [1.4.0](https://github.com/adrian-tech-enthusiast/libnum/releases/tag/v1.4.0) or later | gives the larger one of two sizes |

The parser's state machine comes from
[libstatemachine](https://github.com/adrian-tech-enthusiast/libstatemachine). It is compiled into
this library, so your program needs nothing more for it.

## Installation

The newest version is on the [releases
page](https://github.com/adrian-tech-enthusiast/libcsv/releases). After the two libraries above,
these commands install version 4.1.0:

1. Download the library and its header:

   ```bash
   VERSION=v4.1.0
   sudo curl -fL https://github.com/adrian-tech-enthusiast/libcsv/releases/download/$VERSION/libcsv.so -o /usr/local/lib/libcsv.so
   sudo curl -fL https://raw.githubusercontent.com/adrian-tech-enthusiast/libcsv/$VERSION/include/csv.h -o /usr/local/include/csv.h
   ```

2. Tell the system where it is. The second command prints the path when it is found:

   ```bash
   sudo ldconfig
   ldconfig -p | grep libcsv.so
   ```

To put the library into your program instead, take `libcsv.a` from the same release: the
section [Compiling](#compiling) has the command. To build the library yourself, clone the
repository, run `.github/build.sh`, and then `sudo .github/build.sh install`, which writes to
`/usr/local`, or to the folder in `PREFIX`.

## Usage

### Example: read a table

```c
#include <stdio.h>
#include <stdlib.h>
#include <csv.h>

int main(void) {
  // NULL is a comma and a double quote. A record may take 65,536 bytes.
  struct csv_reader *reader = csv_reader_create(stdin, NULL, 65536);
  if (reader == NULL) {
    fprintf(stderr, "Error: there is no memory left.\n");
    return EXIT_FAILURE;
  }
  const struct csv_record *record = NULL;
  enum csv_status status = csv_read_record(reader, &record);
  while (status == CSV_RECORD) {
    printf("Line %zu:", record->line_number);
    for (size_t i = 0; i < record->field_count; i++) {
      printf(" [%s]", record->fields[i]);
    }
    printf("\n");
    status = csv_read_record(reader, &record);
  }
  if (status == CSV_FAILURE) {
    const char *reason = csv_reader_error(reader);
    fprintf(stderr, "Error: %s.\n", reason);
  }
  csv_reader_destroy(reader);
  return (status == CSV_END) ? EXIT_SUCCESS : EXIT_FAILURE;
}
```

Give it this file with `./my_program < cities.csv`:

```csv
city,country,note
Quito,Ecuador,"high, and ""always spring"""
Lima,Peru,"by
the sea"
Cusco,"Peru
```

It prints the records before the mistake, and then the reason:

```text
Line 1: [city] [country] [note]
Line 2: [Quito] [Ecuador] [high, and "always spring"]
Line 3: [Lima] [Peru] [by
the sea]
Error: line 5: the quote that opens here never closes.
```

- **A record is valid until the next call.** The reader uses its memory again, so copy what you
  keep.
- **An empty line is a record with no fields.** Rows may have different lengths: how many fields a
  row must have is your program's rule.
- **The limit** counts the bytes of a record in the file, its quotes and delimiters too. In memory,
  a record can take much more, because each field has a pointer and a length. Pass 0 for no limit.
- **A last line without a line break** is a record too, and `csv_reader_has_open_line()` says so,
  because the file can be cut off there: `12.5` can be the beginning of `12.57`.
- **From a pipe that stays open,** a record comes only when a whole block of the file is there, or
  its end. A program that waits for an answer through one can wait for ever.

When the header is known, `csv_read_table()` does the checking for you. This example writes a
small table, then reads it back row by row:

```c
#include <stdio.h>
#include <stdlib.h>
#include <csv.h>

/**
 * Print one row, but refuse one without a city.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param void *context
 *   The context, unused.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives the reason of a refusal.
 *
 * @return int
 *   0 when the row is printed; 1 when it is refused.
 */
static int print_row(const struct csv_record *row, void *context, char reason[CSV_REASON_SIZE]) {
  (void)context;
  if (row->lengths[0] == 0) {
    // The library writes the line in front of it.
    (void)snprintf(reason, CSV_REASON_SIZE, "the city has no name");
    return 1;
  }
  printf("Line %zu:", row->line_number);
  for (size_t i = 0; i < row->field_count; i++) {
    printf(" [%s]", row->fields[i]);
  }
  printf("\n");
  return 0;
}

int main(void) {
  FILE *stream = tmpfile();
  if (stream == NULL) {
    fprintf(stderr, "Error: there is no temporary file.\n");
    return EXIT_FAILURE;
  }
  const char *header[] = {"city", "country"};
  const char *row[] = {"Quito", "Ecuador"};

  // NULL is a comma and a double quote.
  int status = csv_write_record(stream, NULL, header, 2);
  status += csv_write_record(stream, NULL, row, 2);

  // Back to the start. What is still in the buffer is written here, and that can fail too.
  if (status != 0 || fseek(stream, 0, SEEK_SET) != 0) {
    fclose(stream);
    fprintf(stderr, "Error: the table can't be written.\n");
    return EXIT_FAILURE;
  }
  const struct csv_table table = {.columns = header, .column_count = 2, .visit_row = print_row};
  char reason[CSV_REASON_SIZE];
  int read_status = csv_read_table(stream, &table, reason);
  fclose(stream);
  if (read_status != 0) {
    fprintf(stderr, "Error: %s.\n", reason);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
```

It prints:

```text
Line 2: [Quito] [Ecuador]
```

A row that does not match the header, or a header that is not the one given, ends the reading with a
reason in `reason`, such as `line 3: it has 2 fields, and the header has 3` or
`line 1: the header field 2 is "land", and "country" is expected`. The table can have a limit for
its records too, in its `max_record_size`. Without one, a quote that is missing makes the rest of
the file one field in memory.

A file that your own program wrote ends with a line break. When it doesn't, it was cut off, and
`12.5` in its last field can be the beginning of `12.57`. With `.needs_last_line_break = 1` in the
table, such a file is refused: `line 7: the file ends without a line break, so it can be cut off`.

To read one record that is in memory already:

```c
const char *text = "3.5,\"4,5\"";
size_t length = strlen(text);
char text_reason[CSV_REASON_SIZE];
struct csv_record *point = csv_parse_record(text, length, NULL, text_reason);
if (point == NULL) {
  fprintf(stderr, "Error: %s.\n", text_reason);
} else {
  printf("%s and %s\n", point->fields[0], point->fields[1]);
}
csv_record_destroy(point);
```

It gives NULL when the text is wrong, holds more than one record, or there is no memory left. The
reason says which of them it was, and names the line of a mistake in the text.

### Example: write a table

```c
#include <stdio.h>
#include <stdlib.h>
#include <csv.h>

int main(void) {
  const char *header[] = {"city", "country", "note"};
  const char *row[] = {"Quito", "Ecuador", "high, and \"always spring\""};

  // NULL is a comma and a double quote.
  int status = csv_write_record(stdout, NULL, header, 3);
  status += csv_write_record(stdout, NULL, row, 3);
  if (status != 0) {
    fprintf(stderr, "Error: the table can't be written.\n");
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
```

It prints:

```csv
city,country,note
Quito,Ecuador,"high, and ""always spring"""
```

For another format, give the two characters:

```c
struct csv_format format = {.delimiter = ';', .quote = '"'};
const char *prices[] = {"1,50", "2,75"};
int prices_status = csv_write_record(stdout, &format, prices, 2);
```

The library doesn't open or close files. A stream that has an error already is refused, for reading
and for writing, until your program calls `clearerr()`. When you close one that you wrote, check
what `fclose()` returns: on a full disk, the error may show only there. After a write that failed,
the file may end with a part of a record, so repair its end before you call `clearerr()`.

### Compiling

Save an example as `my_program.c`, and link it with the library:

```bash
gcc -o my_program my_program.c -lcsv
```

With the static libraries, the program needs none of them when it runs. Each one stands before
those that it calls:

```bash
gcc -o my_program my_program.c libcsv.a libstr.a liballocator.a
```

## API

Each function is described in [`include/csv.h`](include/csv.h):

| Function | What it does |
|---|---|
| `csv_reader_create()`, `csv_reader_destroy()` | make a reader over an open file, and free it |
| `csv_read_record()` | gives the next record of the file |
| `csv_reader_has_open_line()` | tells whether the last line has no line break |
| `csv_reader_error()` | says why the file was refused, and on which line |
| `csv_parse_record()`, `csv_record_destroy()` | read one record from a text, and free it |
| `csv_write_record()` | writes one record, and ends its line |
| `csv_read_table()` | reads a table whose header is known, row by row |

## How it is built

Each file of `src/` is one part, and each one calls only those above it. The first five are for the
library itself:

| File | What it does |
|---|---|
| `rules.c` | has the rules of CSV as one table: what each kind of byte does in each state |
| `format.c` | checks the delimiter and the quote |
| `refusal.c` | says why a text is refused, and on which line |
| `record.c` | has the memory of a record, which grows with it. A program calls only `csv_record_destroy()` of it |
| `parser.c` | takes the bytes of a text one after another, and tells when a record is complete |
| `parse_record.c` | reads the one record of a text |
| `reader.c` | reads a file in blocks, and gives its records one after another |
| `read_table.c` | reads a table whose header is known, and gives each row to your function |
| `write_record.c` | writes one record, with quotes around the fields that need them |

So `csv_read_table()` in `read_table.c` creates a reader, and checks each record that comes back.
`reader.c` reads the file in blocks, and hands the bytes to `parser.c`. That looks up in `rules.c`
what each byte does, and lets `record.c` keep it. When the rules have no place for a byte,
`refusal.c` writes why, and the reading ends. `csv_parse_record()` goes the same way without a
reader. `csv_write_record()` needs only `format.c`.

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

## Contributing

Bug reports and pull requests are welcome.

1. Fork the repository, and create a branch for your change.
2. Make the change with a test for it, and run `.github/build.sh`, which builds the library and runs
   the tests.
3. Open a pull request that says what you changed and why.

## License

This library is licensed under the GNU General Public License v3.0. See [LICENSE](LICENSE).

## Contact

Mr. Adrián Morelos, <adrian.tech.enthusiast@gmail.com>
