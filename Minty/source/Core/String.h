#pragma once
#include "Core/Arena.h"

/* Not necessarily null-terminated: always respect size. */
typedef struct
{
    char* data;
    u64 size;
} string_t;

/* Wraps a string literal without allocating. Do not write through it. */
#define string_make(lit) ((string_t){ (char*)(lit), sizeof(lit) - 1 })

/* For printf("%.*s", string_arg(s)); */
#define string_arg(s) (int)(s).size, ((s).data ? (s).data : "")

/* On allocation failure these return an empty String {NULL, 0}. */
string_t string_copy(arena_t* arena, string_t string);
string_t string_concat(arena_t* arena, string_t x, string_t y);

/* A view into s: no allocation, same lifetime as s. */
string_t string_slice(string_t string, u64 start, u64 end);

const char* string_to_cstr(arena_t* arena, string_t string);
bool string_is_equal(string_t x, string_t y);
