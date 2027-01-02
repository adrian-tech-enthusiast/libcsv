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
  byte, or a record over your limit ends the reading with an error: its kind, its line and its
  reason.
- **Large files:** a file is read in blocks, and the memory follows the longest record, not the
  file.
- **Tables without shifted cells:** `csv_writer_start()` writes the header, and then takes the rows
  cell by cell: a text, a count or a `double` that reads back with the same bits. A row with a cell
  too few or too many stops it at once, and one question at the end says how everything went.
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
- **Several threads** can use it at the same time, each with a reader, a record and a stream of its
  own: the library keeps nothing between two calls.

## Standards and papers

| Source | What the library takes from it | Where |
|---|---|---|
| [RFC 4180, Common Format and MIME Type for Comma-Separated Values (CSV) Files](https://www.rfc-editor.org/rfc/rfc4180) (IETF, 2005, informational), section 2 | the rules for line breaks, delimiters and quotes: 1, 2 and 4 to 7 | `csv_read_record()`, `csv_parse_record()`, `csv_write_record()`, `csv_writer_start()` |

The RFC says about itself that it is no Internet standard: it writes down what most programs do.
This library differs from its section 2 in these points:

- **Line breaks (rule 1):** a line may also end with an LF alone, and the library ends each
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
| [liballocator](https://github.com/adrian-tech-enthusiast/liballocator#installation) | [4.2.2](https://github.com/adrian-tech-enthusiast/liballocator/releases/tag/v4.2.2) or later | gives the memory, and lets your program replace where it comes from |
| [libstr](https://github.com/adrian-tech-enthusiast/libstr#installation) | [6.5.1](https://github.com/adrian-tech-enthusiast/libstr/releases/tag/v6.5.1) or later | cuts a long text at a whole character, and tells whether each text is there |

The build also needs these two, which are only headers. `.github/build.sh` fetches them. A program
that uses libcsv doesn't need them:

| Library | Version | What it does here |
|---|---|---|
| [libnum](https://github.com/adrian-tech-enthusiast/libnum#installation) | [2.2.0](https://github.com/adrian-tech-enthusiast/libnum/releases/tag/v2.2.0) or later | gives the larger one of two sizes |
| [libutf8](https://github.com/adrian-tech-enthusiast/libutf8#installation) | [1.1.0](https://github.com/adrian-tech-enthusiast/libutf8/releases/tag/v1.1.0) or later | finds the byte-order mark, and takes the control characters out of a name |

The parser's state machine comes from
[libstatemachine](https://github.com/adrian-tech-enthusiast/libstatemachine). It is compiled into
this library, so your program needs nothing more for it.

Only the tests need [libtest](https://github.com/adrian-tech-enthusiast/libtest) and
[libprng](https://github.com/adrian-tech-enthusiast/libprng), and `.github/build.sh` fetches them.

## Installation

The newest version is on the [releases
page](https://github.com/adrian-tech-enthusiast/libcsv/releases). After the two libraries above,
these commands install version 5.1.1:

1. Download the library and its headers:

   ```bash
   VERSION=v5.1.1
   sudo curl -fL https://github.com/adrian-tech-enthusiast/libcsv/releases/download/$VERSION/libcsv.so.5 -o /usr/local/lib/libcsv.so.5
   sudo ln -sf libcsv.so.5 /usr/local/lib/libcsv.so
   for header in csv csv_format csv_reader csv_record csv_status_codes csv_table csv_writer; do
     sudo curl -fL https://raw.githubusercontent.com/adrian-tech-enthusiast/libcsv/$VERSION/include/$header.h -o /usr/local/include/$header.h
   done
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
  struct csv_error error;
  struct csv_reader *reader = csv_reader_create(stdin, NULL, 65536, &error);
  if (reader == NULL) {
    fprintf(stderr, "Error: %s.\n", error.reason);
    return EXIT_FAILURE;
  }
  const struct csv_record *record = NULL;
  enum csv_record_status status = csv_read_record(reader, &record, &error);
  while (status == CSV_RECORD) {
    printf("Line %zu:", record->line_number);
    for (size_t i = 0; i < record->field_count; i++) {
      printf(" [%s]", record->fields[i]);
    }
    printf("\n");
    status = csv_read_record(reader, &record, &error);
  }
  if (status == CSV_RECORD_FAILED) {
    char text[CSV_ERROR_TEXT_SIZE];
    csv_error_text(&error, text);
    fprintf(stderr, "Error: %s.\n", text);
  }
  csv_reader_destroy(&reader);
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
- **The error has its parts:** `error.status` is the kind, `error.line` the line, `error.reason` the
  sentence without the line, and `error.system_error` the system's number for a read that failed.
  `csv_error_text()` makes one sentence of them.
- **An empty line is a record with no fields.** Rows may have different lengths: how many fields a
  row must have is your program's rule.
- **The limit** counts the bytes of a record in the file, its quotes and delimiters too. In memory,
  a record can take much more, because each field has a pointer and a length. `CSV_NO_LIMIT` takes
  every record, and 0 is refused.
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
 * @param struct csv_error *error
 *   Receives the reason of a refusal. The library knows the line.
 * @param void *context
 *   The context, unused.
 *
 * @return enum csv_status
 *   CSV_OK when the row is printed; CSV_CALLBACK_FAILED when it is refused.
 */
static enum csv_status print_row(const struct csv_record *row, struct csv_error *error, void *context) {
  (void)context;
  if (row->lengths[0] == 0) {
    return csv_refuse_row(error, "the city has no name");
  }
  printf("Line %zu:", row->line_number);
  for (size_t i = 0; i < row->field_count; i++) {
    printf(" [%s]", row->fields[i]);
  }
  printf("\n");
  return CSV_OK;
}

int main(void) {
  FILE *stream = tmpfile();
  if (stream == NULL) {
    fprintf(stderr, "Error: there is no temporary file.\n");
    return EXIT_FAILURE;
  }
  const char *header[] = {"city", "country"};
  const char *row[] = {"Quito", "Ecuador"};

  // NULL is a comma and a double quote. After a write that failed, the next one is refused too.
  enum csv_status status = csv_write_record(stream, NULL, header, 2, NULL);
  if (status == CSV_OK) {
    status = csv_write_record(stream, NULL, row, 2, NULL);
  }

  // Back to the start. What is still in the buffer is written here, and that can fail too.
  if (status != CSV_OK || fseek(stream, 0, SEEK_SET) != 0) {
    fclose(stream);
    fprintf(stderr, "Error: the table can't be written.\n");
    return EXIT_FAILURE;
  }
  const struct csv_table table = {.columns = header, .column_count = 2, .visit_row = print_row};
  struct csv_error error;
  status = csv_read_table(stream, &table, &error);
  fclose(stream);
  if (status != CSV_OK) {
    char text[CSV_ERROR_TEXT_SIZE];
    csv_error_text(&error, text);
    fprintf(stderr, "Error: %s.\n", text);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
```

It prints:

```text
Line 2: [Quito] [Ecuador]
```

A row that doesn't fit the header ends the reading with `CSV_WRONG_FORM`, and its error gives a
sentence such as `line 3: it has 2 fields, and the header has 3`. A header that isn't the one given
ends it with `CSV_WRONG_HEADER`: the file is a table of another kind or version, and the sentence is
`line 1: the header field 2 is "land", and "country" is expected`. A row that your function refuses
ends it with `CSV_CALLBACK_FAILED`.

A table that names no limit refuses a record above 1 MiB, because a quote that is missing makes the
rest of the file one field in memory. Its `max_record_size` takes another limit, or `CSV_NO_LIMIT`.

A file that your own program wrote ends with a line break. When it doesn't, it was cut off, and
`12.5` in its last field can be the beginning of `12.57`. With `.needs_last_line_break = true` in
the table, such a file is refused with `CSV_OPEN_LINE`:
`line 7: the file ends without a line break, so it can be cut off`.

To read one record that is in memory already:

```c
const char *text = "3.5,\"4,5\"";
size_t length = strlen(text);
struct csv_record *point = NULL;
struct csv_error point_error;
enum csv_status point_status = csv_parse_record(text, length, NULL, &point, &point_error);
if (point_status == CSV_OK) {
  printf("%s and %s\n", point->fields[0], point->fields[1]);
} else {
  fprintf(stderr, "Error: %s.\n", point_error.reason);
}
csv_record_destroy(&point);
```

It gives `CSV_WRONG_FORM` when the text is wrong or holds more than one record, and `CSV_NO_MEMORY`
when there is not enough memory. `csv_record_destroy()` sets your pointer to `NULL`, so nobody uses
the record by mistake.

### Example: write a table

```c
#include <stdio.h>
#include <stdlib.h>
#include <csv.h>

int main(void) {
  const char *columns[] = {"city", "height", "rain", "note"};

  // NULL is a comma and a double quote. The writer knows now that a row has four cells.
  struct csv_writer writer = csv_writer_start(stdout, NULL, columns, 4);
  csv_writer_add_text(&writer, "Quito");
  csv_writer_add_size(&writer, 2850);
  csv_writer_add_double(&writer, 82.5);
  csv_writer_add_text(&writer, "high, and \"always spring\"");
  csv_writer_end_row(&writer);

  // One question is enough: after a mistake, the writer takes nothing more.
  int system_error = 0;
  enum csv_status status = csv_writer_finish(&writer, &system_error);
  if (status != CSV_OK) {
    const char *sentence = csv_status_text(status);
    fprintf(stderr, "Error: %s The system's number is %d.\n", sentence, system_error);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
```

It prints:

```csv
city,height,rain,note
Quito,2850,82.5,"high, and ""always spring"""
```

- **A row ends with `csv_writer_end_row()`.** When it has a cell too few or too many, or its end was
  forgotten, the writer stops there, so no later cell stands under a wrong name.
- **`csv_writer_add_double()`** writes up to 17 digits, so that the number reads back with the same
  bits: 0.1 is `0.10000000000000001`. For the shorter `0.1`, give the text of
  `str_write_short_double()` of libstr to `csv_writer_add_text()`.
- **Nothing has to be freed.** After `csv_writer_finish()`, the writer takes no more cells.

A file whose records have different lengths is written with `csv_write_record()`, one record a call.
For another format, give the two characters, to this function or to `csv_writer_start()`:

```c
struct csv_format format = {.delimiter = ';', .quote = '"'};
const char *prices[] = {"1,50", "2,75"};
enum csv_status prices_status = csv_write_record(stdout, &format, prices, 2, NULL);
```

A program that takes the two characters from its user asks `csv_check_format()` first, and can say
that they are wrong before it opens a file.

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

`csv.h` includes the other headers, and each of them can stand alone. Each function is described
where it stands:

| Header | Function | What it does |
|---|---|---|
| [`csv_reader.h`](include/csv_reader.h) | `csv_reader_create()`, `csv_reader_destroy()` | make a reader over an open file, and free it |
| | `csv_read_record()` | gives the next record of the file |
| | `csv_reader_has_open_line()` | tells whether the last line has no line break |
| [`csv_record.h`](include/csv_record.h) | `csv_parse_record()`, `csv_record_destroy()` | read one record from a text, and free it |
| [`csv_table.h`](include/csv_table.h) | `csv_read_table()` | reads a table whose header is known, row by row |
| | `csv_refuse_row()` | refuses a row with a sentence, in your function for the rows |
| [`csv_writer.h`](include/csv_writer.h) | `csv_writer_start()`, `csv_writer_finish()` | write the header of a table, and tell at the end how all went |
| | `csv_writer_add_text()`, `csv_writer_add_size()`, `csv_writer_add_double()` | add a cell to the row |
| | `csv_writer_end_row()` | ends a row, and refuses one with a cell too few |
| | `csv_write_record()` | writes one record alone, and ends its line |
| [`csv_format.h`](include/csv_format.h) | `csv_check_format()` | tells whether a delimiter and a quote can be used |
| [`csv_status_codes.h`](include/csv_status_codes.h) | `csv_error_text()` | makes one sentence of an error and its line |
| | `csv_status_text()` | gives the sentence for a status |

## How it is built

Each file of `src/` is one part, and each one calls only those above it:

| File | What it does |
|---|---|
| `status_codes.c` | has the sentence of each status |
| `error.c` | fills the error of a call, and makes one sentence of it |
| `rules.c` | has the rules of CSV as one table: what each kind of byte does in each state |
| `format.c` | checks the delimiter and the quote |
| `record.c` | has the memory of a record, which grows with it, and frees it |
| `parser.c` | takes the bytes of a text one after another, and tells when a record is complete |
| `parse_record.c` | reads the one record of a text |
| `reader.c` | reads a file in blocks, and gives its records one after another |
| `read_table.c` | reads a table whose header is known, and gives each row to your function |
| `write_field.c` | writes one field, with quotes when it needs them |
| `write_record.c` | writes one record |
| `writer.c` | writes a table cell by cell, and refuses a row with a cell too few or too many |

So `csv_read_table()` in `read_table.c` creates a reader, and checks each record that comes back.
`reader.c` reads the file in blocks, and hands the bytes to `parser.c`. That looks up in `rules.c`
what each byte does, and lets `record.c` keep it. When the rules have no place for a byte,
`parser.c` says why in its error, and the reading ends. `csv_parse_record()` goes the same way
without a reader. `csv_write_record()` and the writer need only `format.c` and `write_field.c`.

## Upgrading

[UPGRADING.md](UPGRADING.md) says what a program has to change for each new major version.

## Contributing

Bug reports and pull requests are welcome.

1. Fork the repository, and create a branch for your change.
2. Make the change with a test for it, and run `.github/build.sh`, which builds the library and runs
   the tests.
3. Open a pull request that says what you changed and why.

What you send in comes under Apache-2.0 too, as section 5 of the license says.

## License

[Apache License 2.0](LICENSE), from version 4.2.0 on. You may use, change and pass on the library,
also in a program that is closed or sold. The license, the copyright lines and [NOTICE](NOTICE) have
to stay with it, and a file that you change has to say so. The versions before stay under the GNU
General Public License v3.0.

To credit the library, name it with its author and its address:

> libcsv by Adrián Morelos,
> https://github.com/adrian-tech-enthusiast/libcsv

[CITATION.cff](CITATION.cff) has the same for a program that writes a list of references.

## Contact

Mr. Adrián Morelos, <adrian.tech.enthusiast@gmail.com>
