// Call record of the convention tests (build tag raylib_spy).
//
// The wrappers in the generated rkm_spy.h append one line per raylib call:
// the function name and its arguments, for example
// "SetWindowPosition(3, 4)". Integers and floats are written in decimal
// (floats with %.9g, doubles with %.17g), strings in double quotes, structs
// in braces, arrays in brackets, and pointers as "ptr" or "NULL". The
// record holds the most recent calls up to a fixed size; older lines are
// dropped.

#ifndef RKM_SPY_LOG_H
#define RKM_SPY_LOG_H

#include <stdbool.h>

void rkm_spy_begin(const char *name);
void rkm_spy_end(void);
void rkm_spy_open(char bracket);
void rkm_spy_close(char bracket);
void rkm_spy_int(long long value);
void rkm_spy_uint(unsigned long long value);
void rkm_spy_float(float value);
void rkm_spy_double(double value);
void rkm_spy_bool(bool value);
void rkm_spy_string(const char *value);
void rkm_spy_chars(const char *value, int size);
void rkm_spy_pointer(const void *value);
void rkm_spy_present(bool present);

// Returns the record and clears it. The text stays valid until the next
// recorded call.
const char *rkm_spy_take(void);

#endif
