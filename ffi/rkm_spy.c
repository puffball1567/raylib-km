// Call record of the convention tests (rkm_spy_log.h). Compiled only with
// the raylib_spy build tag, which defines RKM_SPY.

#ifdef RKM_SPY

#include <stdio.h>
#include <string.h>

#include "rkm_spy_log.h"

#define RKM_SPY_LINE_SIZE 4096
#define RKM_SPY_LOG_SIZE (1 << 16)

static char line[RKM_SPY_LINE_SIZE];
static size_t line_length;
static bool separate;
static char log_text[RKM_SPY_LOG_SIZE];
static size_t log_length;
static char taken[RKM_SPY_LOG_SIZE];

static void append(const char *text) {
    size_t length = strlen(text);
    if (line_length + length >= RKM_SPY_LINE_SIZE) {
        length = RKM_SPY_LINE_SIZE - 1 - line_length;
    }
    memcpy(line + line_length, text, length);
    line_length += length;
    line[line_length] = '\0';
}

static void item(const char *text) {
    if (separate) {
        append(", ");
    }
    append(text);
    separate = true;
}

void rkm_spy_begin(const char *name) {
    line_length = 0;
    line[0] = '\0';
    append(name);
    append("(");
    separate = false;
}

void rkm_spy_end(void) {
    append(")\n");
    // Drops the oldest lines when the record is full.
    while (log_length + line_length >= RKM_SPY_LOG_SIZE && log_length > 0) {
        const char *next = memchr(log_text, '\n', log_length);
        size_t drop = next != NULL ? (size_t)(next - log_text) + 1 : log_length;
        memmove(log_text, log_text + drop, log_length - drop);
        log_length -= drop;
    }
    if (line_length < RKM_SPY_LOG_SIZE) {
        memcpy(log_text + log_length, line, line_length);
        log_length += line_length;
    }
}

void rkm_spy_open(char bracket) {
    char text[2] = { bracket, '\0' };
    item(text);
    separate = false;
}

void rkm_spy_close(char bracket) {
    char text[2] = { bracket, '\0' };
    append(text);
    separate = true;
}

void rkm_spy_int(long long value) {
    char text[32];
    snprintf(text, sizeof text, "%lld", value);
    item(text);
}

void rkm_spy_uint(unsigned long long value) {
    char text[32];
    snprintf(text, sizeof text, "%llu", value);
    item(text);
}

void rkm_spy_float(float value) {
    char text[48];
    snprintf(text, sizeof text, "%.9g", (double)value);
    item(text);
}

void rkm_spy_double(double value) {
    char text[48];
    snprintf(text, sizeof text, "%.17g", value);
    item(text);
}

void rkm_spy_bool(bool value) {
    item(value ? "true" : "false");
}

void rkm_spy_string(const char *value) {
    if (value == NULL) {
        item("NULL");
        return;
    }
    item("\"");
    append(value);
    append("\"");
}

void rkm_spy_chars(const char *value, int size) {
    char text[RKM_SPY_LINE_SIZE];
    int length = 0;
    while (length < size && length < (int)sizeof text - 1 && value[length] != '\0') {
        text[length] = value[length];
        length++;
    }
    text[length] = '\0';
    rkm_spy_string(text);
}

void rkm_spy_pointer(const void *value) {
    item(value != NULL ? "ptr" : "NULL");
}

void rkm_spy_present(bool present) {
    item(present ? "ptr" : "NULL");
}

const char *rkm_spy_take(void) {
    memcpy(taken, log_text, log_length);
    taken[log_length] = '\0';
    log_length = 0;
    return taken;
}

#endif
