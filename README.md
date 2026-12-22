# libcsv

A C library that writes CSV files that other programs read back as they were: a cell with a comma,
a quote or a line break is quoted, and every other cell is written as it is.

## Features

- **Quotes only where they are needed:** `csv_write_record()` writes one record, and quotes a cell
  when it would read back as something else. It does the job of PHP's `fputcsv()`.
- **Your format:** a comma and a double quote by default, or a semicolon, a tab or any other ASCII
  character.
- **No half-checked records:** a missing cell or a wrong format is refused before the first byte is
  written, and a write that fails gives an error.
- **No dependencies:** plain C11 and its standard library.

## Requirements

You need a C compiler, such as `gcc` or `clang`.

## Installation

There is no release yet. To build the library yourself, clone the repository and run
`.github/build.sh install`, which writes to `/usr/local`, or to the folder in `PREFIX`:

```bash
git clone https://github.com/adrian-tech-enthusiast/libcsv.git
cd libcsv
sudo .github/build.sh install
sudo ldconfig
```

## Usage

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

```
city,country,note
Quito,Ecuador,"high, and ""always spring"""
```

For another format, give the two characters:

```c
struct csv_format format = {.delimiter = ';', .quote = '"'};
const char *prices[] = {"1,50", "2,75"};
int prices_status = csv_write_record(stdout, &format, prices, 2);
```

The library doesn't open or close files. When you close one that you wrote, check what `fclose()`
returns: on a full disk, the error may show only there.

### Compiling

Save the example as `my_program.c`, and link it with the library:

```bash
gcc -o my_program my_program.c -lcsv
```

## API

Each function is described in [`include/csv.h`](include/csv.h):

| Function | What it does |
|---|---|
| `csv_write_record()` | writes one record, and ends its line |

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
