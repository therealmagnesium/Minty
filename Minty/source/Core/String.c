#include "Core/String.h"

#include <string.h>

string_t string_copy(arena_t* arena, string_t string)
{
    return string_concat(arena, string, (string_t){ 0 });
}

string_t string_concat(arena_t* arena, string_t x, string_t y)
{
    if (y.size > UINT64_MAX - x.size) return (string_t){ 0 };

    u64 size = x.size + y.size;
    char* data = array_push(arena, char, size);
    if (!data) return (string_t){ 0 };

    if (x.size) memcpy(data, x.data, x.size);
    if (y.size) memcpy(data + x.size, y.data, y.size);
    return (string_t){ data, size };
}

string_t string_slice(string_t string, u64 start, u64 end)
{
    if (end > string.size)
        end = string.size;

    if (start > end)
        start = end;

    return (string_t){
        .data = string.data != nullptr ? string.data + start : nullptr,
        .size = end - start
    };
}

const char* string_to_cstr(arena_t* arena, string_t string)
{
    char* data = array_push(arena, char, string.size + 1);
    if (data == nullptr)
        return nullptr;

    if (string.size)
        memcpy(data, string.data, string.size);

    return data; // data[size] is already '\0' because arena_push zeroes
}

bool string_is_equal(string_t x, string_t y)
{
    return x.size == y.size &&
           (x.size == 0 || memcmp(x.data, y.data, x.size) == 0);
}
