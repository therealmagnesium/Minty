#pragma once
#include "Core/String.h"

typedef enum : u8
{
    LogLevel_Info = 0,
    LogLevel_Warn,
    LogLevel_Error,
    LogLevel_Fatal, /* logs, flushes, then calls abort() */
} log_level_t;

/* Messages below this level are dropped. Default: LogLevel_Info (everything). */
void log_set_level(log_level_t min_level);

/* Colors are auto-detected on first use: on when stderr is a terminal and NO_COLOR
 * is unset. Call this to force them on or off. */
void log_set_color(bool is_enabled);

#if defined(__GNUC__) || defined(__clang__)
#define log_printf_format(format_index, args_index) __attribute__((format(printf, format_index, args_index)))
#else
#define log_printf_format(format_index, args_index)
#endif

/* The two entry points. Prefer the log_* macros below, which pick one for you. */
void log_write_s(log_level_t level, const char* file, int line, string_t message);
void log_write_f(log_level_t level, const char* file, int line, const char* format, ...)
    log_printf_format(4, 5);

/*
 * log_info(string_t)         -> written as-is, no formatting, no copy
 * log_info("fmt %d", 5)      -> printf-style (checked by the compiler)
 *
 * To log a string_t inside a printf-style message use "%.*s" with string_arg():
 *     log_error("Failed to load '%.*s'", string_arg(path));
 *
 * Wrap a compound-literal string_t in parentheses if you write one by hand.
 */
#define log_first_arg(first, ...) first
#define log_write(level, ...)                                                             \
    _Generic(log_first_arg(__VA_ARGS__, 0), string_t: log_write_s, default: log_write_f)( \
        (level), __FILE__, __LINE__, __VA_ARGS__)

#define log_info(...) log_write(LogLevel_Info, __VA_ARGS__)
#define log_warn(...) log_write(LogLevel_Warn, __VA_ARGS__)
#define log_error(...) log_write(LogLevel_Error, __VA_ARGS__)
#define log_fatal(...) log_write(LogLevel_Fatal, __VA_ARGS__)
