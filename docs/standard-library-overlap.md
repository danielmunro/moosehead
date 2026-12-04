# Standard library overlap

A targeted review identified several helpers that overlap with C or POSIX library functions. This is not an exhaustive audit; preserving existing behavior matters more than replacing custom code for its own sake. The supported build environment is the Ubuntu-based Docker image, so cross-platform portability is not a requirement.

## String comparisons

The case-insensitive helpers in `src/string_util.c` are candidates for using library functions internally while retaining their existing interfaces:

- `str_prefix` overlaps with `strncasecmp` and a length check.
- `str_infix` overlaps with `strcasestr`, available in the Docker image with `_GNU_SOURCE` defined before including headers.
- `str_suffix` can use a length check and `strcasecmp`.

The matching helpers return true for a match. `str_prefix` also logs and returns a mismatch for null inputs. Check case-folding and locale behavior as well as these conventions before changing implementations. Tests should cover the intended behavior, including empty strings and relevant null inputs.

## Similar helpers with different responsibilities

- `str_dup` in `src/db.c` resembles `strdup`, but uses the garbage collector and may return a shared string. Its allocation and ownership behavior must be preserved.
- `is_number` in `src/input.c` overlaps with validation using `strtol`, but checks syntax rather than converting a value or checking its range. It currently accepts a bare `+` or `-`; investigate whether callers expect that behavior before changing it.
- `string_to_lower` in `src/string_util.c` applies character conversion across a string. Standard C has no equivalent whole-string lowercase function, so a loop remains appropriate.
