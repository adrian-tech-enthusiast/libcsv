#ifndef MALLOC_WRAPPER_H
#define MALLOC_WRAPPER_H

/**
 * Fail one of the next allocations, and count them from here.
 *
 * The build sends every call of malloc() and realloc() in the library and its
 * tests to the wrappers in malloc_wrapper.c.
 *
 * @param int call_number
 *   Which call of the two functions together fails, from 1; 0 for none.
 */
void malloc_wrapper_fail_call(int call_number);

/**
 * Give the number of allocations since malloc_wrapper_fail_call().
 *
 * @return int
 *   The number of calls, the failed one included.
 */
int malloc_wrapper_call_count(void);

#endif // MALLOC_WRAPPER_H
