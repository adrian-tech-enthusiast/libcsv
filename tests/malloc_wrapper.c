#include <stddef.h>
#include "malloc_wrapper.h"

/**
 * The C library's malloc(): the linker gives it this name when it sends the
 * calls of malloc() to __wrap_malloc().
 *
 * @param size_t size
 *   The number of bytes.
 *
 * @return void*
 *   The block, or NULL.
 */
void *__real_malloc(size_t size);

/**
 * Take a call of malloc(): count it, and fail it when it is the one that the
 * test chose.
 *
 * @param size_t size
 *   The number of bytes.
 *
 * @return void*
 *   The block, or NULL.
 */
void *__wrap_malloc(size_t size);

/**
 * The C library's realloc(): the linker gives it this name when it sends the
 * calls of realloc() to __wrap_realloc().
 *
 * @param void *block
 *   The block to grow, or NULL.
 * @param size_t size
 *   The number of bytes.
 *
 * @return void*
 *   The larger block, or NULL.
 */
void *__real_realloc(void *block, size_t size);

/**
 * Take a call of realloc(), as __wrap_malloc() does.
 *
 * @param void *block
 *   The block to grow, or NULL. It stays as it is when the call fails.
 * @param size_t size
 *   The number of bytes.
 *
 * @return void*
 *   The larger block, or NULL.
 */
void *__wrap_realloc(void *block, size_t size);

/**
 * The number of calls since malloc_wrapper_fail_call().
 */
static int call_count = 0;

/**
 * The call that fails, from 1; 0 for none.
 */
static int failing_call_number = 0;

/** {@inheritdoc} */
void malloc_wrapper_fail_call(int call_number) {
  call_count = 0;
  failing_call_number = call_number;
}

/** {@inheritdoc} */
int malloc_wrapper_call_count(void) {
  return call_count;
}

/** {@inheritdoc} */
void *__wrap_malloc(size_t size) {
  call_count++;
  if (call_count == failing_call_number) {
    return NULL;
  }
  return __real_malloc(size);
}

/** {@inheritdoc} */
void *__wrap_realloc(void *block, size_t size) {
  call_count++;
  if (call_count == failing_call_number) {
    return NULL;
  }
  return __real_realloc(block, size);
}
