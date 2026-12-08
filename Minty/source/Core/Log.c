/* Premake's C23 mode is strict ISO C, which hides isatty/flockfile/localtime_r on Linux. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "Core/Log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#define log_is_tty(stream) _isatty(_fileno(stream))
#define log_lock(stream) _lock_file(stream)
#define log_unlock(stream) _unlock_file(stream)
#else
#include <unistd.h>
#define log_is_tty(stream) isatty(fileno(stream))
#define log_lock(stream) flockfile(stream)
#define log_unlock(stream) funlockfile(stream)
#endif

/* Formatted messages are built in a fixed stack buffer on purpose: the logger must keep
 * working when an arena is full. Longer messages are cut and end in "...". */
constexpr u64 k_LogBufferSize = 1024;

#define ANSI_RESET "\x1b[0m"
#define ANSI_DIM "\x1b[90m"

typedef struct
{
    const char* tag;
    const char* tag_color;
    const char* message_color; /* nullptr = terminal default */
} log_style_t;

static const log_style_t k_LogStyles[] = {
    [LogLevel_Info] = { "INFO", "\x1b[1;32m", nullptr },
    [LogLevel_Warn] = { "WARN", "\x1b[1;33m", "\x1b[33m" },
    [LogLevel_Error] = { "ERROR", "\x1b[1;31m", "\x1b[31m" },
    [LogLevel_Fatal] = { "FATAL", "\x1b[1;97;41m", "\x1b[1;31m" },
};

static struct
{
    log_level_t min_level;
    bool use_color;
    bool initialised;
} s_log = { .min_level = LogLevel_Info };

static void log_apply_color(bool enabled)
{
#ifdef _WIN32
    if (enabled)
    {
        /* Windows consoles only understand ANSI escapes once this mode is switched on. */
        HANDLE handle = GetStdHandle(STD_ERROR_HANDLE);
        DWORD mode = 0;
        if (handle == INVALID_HANDLE_VALUE || !GetConsoleMode(handle, &mode) ||
            !SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
            enabled = false;
    }
#endif
    s_log.use_color = enabled;
    s_log.initialised = true;
}

static void log_ensure_initialised(void)
{
    if (s_log.initialised)
        return;

    const char* no_color = getenv("NO_COLOR");
    const char* term = getenv("TERM");
    const bool disabled = (no_color != nullptr && no_color[0] != '\0') ||
                          (term != nullptr && strcmp(term, "dumb") == 0);

    log_apply_color(!disabled && log_is_tty(stderr));
}

void log_set_level(log_level_t min_level) { s_log.min_level = min_level; }
void log_set_color(bool enabled) { log_apply_color(enabled); }

static const char* log_basename(const char* path)
{
    const char* name = path;
    for (const char* c = path; *c != '\0'; c++)
        if (*c == '/' || *c == '\\')
            name = c + 1;
    return name;
}

static void log_emit(log_level_t level, const char* file, int line, const char* message, u64 size)
{
    if (level > LogLevel_Fatal)
        level = LogLevel_Fatal;

    log_ensure_initialised();
    if (level < s_log.min_level)
        return;

    const log_style_t* const style = &k_LogStyles[level];
    const bool color = s_log.use_color;

    const time_t now = time(nullptr);
    struct tm local = {};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif

    FILE* const out = stderr;
    log_lock(out); /* keeps this line in one piece when several threads log */

    if (color) fputs(ANSI_DIM, out);
    fprintf(out, "%02d:%02d:%02d ", local.tm_hour, local.tm_min, local.tm_sec);
    if (color) fputs(style->tag_color, out);
    fputs(style->tag, out);
    if (color) fputs(ANSI_RESET, out);
    fputc(' ', out);

    if (color && style->message_color != nullptr) fputs(style->message_color, out);
    if (size > 0) fwrite(message, 1, size, out);
    if (color) fputs(ANSI_RESET, out);

    if (color) fputs(ANSI_DIM, out);
    fprintf(out, " (%s:%d)", log_basename(file), line);
    if (color) fputs(ANSI_RESET, out);
    fputc('\n', out);

    log_unlock(out);

    if (level == LogLevel_Fatal)
    {
        fflush(out);
        abort();
    }
}

void log_write_s(log_level_t level, const char* file, int line, string_t message)
{
    log_emit(level, file, line, message.data, message.size);
}

void log_write_f(log_level_t level, const char* file, int line, const char* format, ...)
{
    char buffer[k_LogBufferSize];

    va_list args;
    va_start(args, format);
    const int written = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    if (written < 0)
    {
        log_emit(level, file, line, "(log formatting failed)", sizeof("(log formatting failed)") - 1);
        return;
    }

    u64 size = (u64)written;
    if (size >= sizeof(buffer))
    {
        size = sizeof(buffer) - 1;
        memcpy(buffer + size - 3, "...", 3);
    }

    log_emit(level, file, line, buffer, size);
}
