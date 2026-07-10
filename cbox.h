#pragma once

#ifndef CBOX_H_
#define CBOX_H_

#include <stddef.h>

//------------------------------------------------------------------------------------
// String Declaration
//------------------------------------------------------------------------------------

typedef struct {
    char *buf;
    size_t len;
} CB_String;

#define cb_str(s) cb_str_s(s)

CB_String cb_str_s(const char *s);

//------------------------------------------------------------------------------------
// Array Data Structure Declaration
//------------------------------------------------------------------------------------

typedef struct {
    size_t size;
    size_t capacity;
} CB_ArrayHeader;

// extract hidden header
#define CB__ARRAY_HEADER(arr) ((CB_ArrayHeader *)((char *)(arr) - sizeof(CB_ArrayHeader)))

#define cb_array_append(arr, value) CB__ARRAY_APPEND(arr, value)
#define CB__ARRAY_APPEND(arr, value) do { \
    (arr) = cb_array_grow_internal((arr), sizeof(*(arr))); \
    (arr)[CB__ARRAY_HEADER(arr)->size++] = (value); \
} while (0) \

#define cb_array_append_many(arr, ...) CB__ARRAY_APPEND_MANY(arr, __VA_ARGS__)
#define CB__ARRAY_APPEND_MANY(arr, ...) do { \
    typeof(*(arr)) _temp[] = { __VA_ARGS__ }; \
    size_t _count = sizeof(_temp) / sizeof(_temp[0]); \
    for (size_t _i = 0; _i < _count; ++_i) { \
        cb_array_append((arr), _temp[_i]); \
    } \
} while (0) \

#define cb_array_size(arr) CB__ARRAY_SIZE(arr)
#define CB__ARRAY_SIZE(arr) ((arr) ? CB__ARRAY_HEADER(arr)->size : 0)

#define cb_array_free(arr) CB__ARRAY_FREE(arr)
#define CB__ARRAY_FREE(arr) do { if (arr) free(CB__ARRAY_HEADER(arr)); } while (0)

// Private Declaration
//--------------------------------------------------------------------------------------
void *cb_array_grow_internal(void *array, size_t elem_size);

#ifdef CBOX_IMPLEMENTATION

#include <string.h>
#include <stdlib.h>

//------------------------------------------------------------------------------------
// String Implementation
//------------------------------------------------------------------------------------

CB_String cb_str_s(const char *s) {
    CB_String str;
    str.buf = (char *)s, str.len = (s == NULL) ? 0 : strlen(s);
    return str;
}

//------------------------------------------------------------------------------------
// Array Data Structure Implementation
//------------------------------------------------------------------------------------

void *cb_array_grow_internal(void *array, size_t elem_size) {
    if (array == NULL) {
        size_t initial_cap = 128;
        // or?: cb_arrayh_t *array_header = calloc(1, sizeof(cb_arrayh_t) + initial_cap * elem_size);
        CB_ArrayHeader *header = calloc(1, sizeof(CB_ArrayHeader) + initial_cap * elem_size);
        if (header == NULL) return NULL;
        header->size = 0;
        header->capacity = initial_cap;
        return (void *)(header + 1);
    }

    CB_ArrayHeader *header = CB__ARRAY_HEADER(array);
    if (header->size >= header->capacity) {
        size_t new_cap = header->capacity << 1;

        CB_ArrayHeader *temp = realloc(header, sizeof(CB_ArrayHeader) + new_cap * elem_size);
        if (temp == NULL) return NULL;
        header = temp;
        header->capacity = new_cap;
    }
    return (void *)(header + 1);
}

#endif // CBOX_IMPLEMENTATION

#endif // CBOX_H_
