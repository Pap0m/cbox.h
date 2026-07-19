#pragma once

#ifndef CBOX_H_
#define CBOX_H_

#include <stddef.h>

//====================================================================================
// CBOX PUBLIC API
//====================================================================================

//------------------------------------------------------------------------------------
// String
//------------------------------------------------------------------------------------

typedef struct {
    char *buf;
    size_t len;
} CB_String;

// Wraps a standard C string into a sized CB_String
#define cb_str(s) cb__str_s(s)
CB_String cb__str_s(const char *s);

//------------------------------------------------------------------------------------
// Dynamic Array
//------------------------------------------------------------------------------------
// The array API relies on a hidden header placed in memory just before the actual
// array pointer. The user only ever sees a standard typed pointer (e.g., int*).

typedef struct {
    size_t size;
    size_t capacity;
} CB_ArrayHeader;

// Evaluates to the hidden header by doing pointer math backwards from the user's array pointer
#define CB__ARRAY_HEADER(arr) ((arr) ? (CB_ArrayHeader *)((char *)(arr) - sizeof(CB_ArrayHeader)) : NULL)

#define cb_array_size(arr) ((arr) ? CB__ARRAY_HEADER(arr)->size : 0)

// Retrieves a properly typed pointer to the first element's data
#define cb_array_front(arr) \
    (((arr) && CB__ARRAY_HEADER(arr)->size > 0) ? &(arr)[0] : NULL)

// Retrieves a properly typed pointer to the last element's data
#define cb_array_back(arr) \
    (((arr) && CB__ARRAY_HEADER(arr)->size > 0) ? &(arr)[CB__ARRAY_HEADER(arr)->size - 1] : NULL)

// Safely iterates over the array. Uses a hidden __i variable to prevent shadowing,
// and dynamically assigns the current element's address to the user's iterator pointer 'it'.
#define cb_array_foreach(arr, it) \
    for (size_t __i = 0; \
         __i < cb_array_size(arr) && ((it) = &(arr)[__i], 1); \
         ++__i)

#define cb_array_push_back(arr, val) do { \
    void *__tmp = cb__array_grow_back((arr), sizeof(*(arr))); \
    if (__tmp) { \
        (arr) = __tmp; \
        (arr)[CB__ARRAY_HEADER(arr)->size++] = (val); \
    } \
} while (0)

#define cb_array_push_back_many(arr, ...) do { \
    typeof(*(arr)) _temp[] = { __VA_ARGS__ }; \
    size_t _count = sizeof(_temp) / sizeof(_temp[0]); \
    for (size_t _i = 0; _i < _count; ++_i) { \
        cb_array_push_back((arr), _temp[_i]); \
    } \
} while (0)

#define cb_array_pop_back(arr) do { \
    (arr) = cb__array_shrink_back((arr)); \
} while (0)

#define cb_array_free(arr) do { \
    if (arr) free(CB__ARRAY_HEADER(arr)); \
} while (0)


//------------------------------------------------------------------------------------
// Singly Linked List
//------------------------------------------------------------------------------------
// Similar to the array, the user holds a typed pointer. The actual data structure
// metadata (head, tail, size) is stored in a hidden CB_ListHeader.

typedef struct CB_ListNode CB_ListNode;
typedef struct CB_ListHeader CB_ListHeader;

struct CB_ListNode {
    CB_ListNode *next;
};

struct CB_ListHeader {
    CB_ListNode *head;
    CB_ListNode *tail;
    size_t size;
};

#define CB__LIST_HEADER(lst) ((lst) ? (CB_ListHeader *)(lst) : NULL)

#define cb_list_size(lst) ((lst) ? CB__LIST_HEADER(lst)->size : 0)

// Retrieves a properly typed pointer to the first element's data
#define cb_list_front(lst) \
    (((lst) && CB__LIST_HEADER(lst)->head) ? (typeof(lst))(CB__LIST_HEADER(lst)->head + 1) : NULL)

// Retrieves a properly typed pointer to the last element's data
#define cb_list_back(lst) \
    (((lst) && CB__LIST_HEADER(lst)->tail) ? (typeof(lst))(CB__LIST_HEADER(lst)->tail + 1) : NULL)

#define cb_list_foreach(lst, it) \
    for (CB_ListNode *__curr = (lst) ? CB__LIST_HEADER(lst)->head : NULL; \
         __curr != NULL && ((it) = (typeof(lst))(__curr + 1), 1); \
         __curr = __curr->next)

#define cb_list_push_front(lst, val) do { \
    typeof(*(lst)) __tmp = (val); \
    (lst) = cb__list_grow_front((lst), &__tmp, sizeof(*(lst))); \
} while (0)

#define cb_list_push_back(lst, val) do { \
    typeof(*(lst)) __tmp = (val); \
    (lst) = cb__list_grow_back((lst), &__tmp, sizeof(*(lst))); \
} while (0)

#define cb_list_pop_front(lst) do { \
    (lst) = cb__list_shrink_front((lst)); \
} while (0)

#define cb_list_pop_back(lst) do { \
    (lst) = cb__list_shrink_back((lst)); \
} while (0)

#define cb_list_free(lst) do { \
    if (lst) { \
        CB_ListHeader *__header = CB__LIST_HEADER(lst); \
        CB_ListNode *__curr = __header->head; \
        while (__curr) { \
            CB_ListNode *__next = __curr->next; \
            free(__curr); \
            __curr = __next; \
        } \
        free(__header); \
        (lst) = NULL; \
    } \
} while (0)

//------------------------------------------------------------------------------------
// Doubly Linked List
//------------------------------------------------------------------------------------

typedef struct CB_DListNode CB_DListNode;
typedef struct CB_DListHeader CB_DListHeader;

struct CB_DListNode {
    CB_DListNode *next;
    CB_DListNode *prev;
};

struct CB_DListHeader {
    CB_DListNode *head;
    CB_DListNode *tail;
    size_t size;
};

#define CB__DLIST_HEADER(dlst) ((CB_DListHeader *)(dlst))

#define cb_dlist_size(dlst) ((dlst) ? CB__DLIST_HEADER(dlst)->size : 0)

// Retrieves a properly typed pointer to the first element's data
#define cb_dlist_front(dlst) \
    (((dlst) && CB__DLIST_HEADER(dlst)->head) ? (typeof(dlst))(CB__DLIST_HEADER(dlst)->head + 1) : NULL)

// Retrieves a properly typed pointer to the last element's data
#define cb_dlist_back(dlst) \
    (((dlst) && CB__DLIST_HEADER(dlst)->tail) ? (typeof(dlst))(CB__DLIST_HEADER(dlst)->tail + 1) : NULL)

#define cb_dlist_foreach(dlst, it) \
    for (CB_DListNode *__curr = (dlst) ? CB__DLIST_HEADER(dlst)->head : NULL; \
         __curr != NULL && ((it) = (typeof(dlst))(__curr + 1), 1); \
         __curr = __curr->next)

#define cb_dlist_push_front(dlst, val) do { \
        typeof(*(dlst)) __tmp = (val); \
        (dlst) = cb__dlist_grow_front((dlst), &__tmp, sizeof(*(dlst))); \
    } while (0)

#define cb_dlist_push_back(dlst, val) do { \
        typeof(*(dlst)) __tmp = (val); \
        (dlst) = cb__dlist_grow_back((dlst), &__tmp, sizeof(*(dlst))); \
    } while (0)

#define cb_dlist_pop_front(dlst) do { \
        (dlst) = cb__dlist_shrink_front((dlst)); \
    } while (0)

#define cb_dlist_pop_back(dlst) do { \
        (dlst) = cb__dlist_shrink_back((dlst)); \
    } while (0)

#define cb_dlist_free(dlst) do { \
    if (dlst) { \
        CB_DListHeader *__header = CB__DLIST_HEADER(dlst); \
        CB_DListNode *__curr = __header->head; \
        while (__curr) { \
            CB_DListNode *__next = __curr->next; \
            free(__curr); \
            __curr = __next; \
        } \
        free(__header); \
        (dlst) = NULL; \
    } \
} while (0)

//------------------------------------------------------------------------------------
// Stack
//------------------------------------------------------------------------------------

#define cb_stack_size(stk) cb_array_size((stk))

#define cb_stack_top(stk) cb_array_back((stk))

#define cb_stack_foreach(stk, it) cb_array_foreach((stk), (it))

#define cb_stack_push(stk, val) cb_array_push_back((stk), (val))

#define cb_stack_push_many(stk, ...) cb_array_push_back_many((stk), __VA_ARGS__)

#define cb_stack_pop(stk) cb_array_pop_back((stk))

//------------------------------------------------------------------------------------
// Queue 
//------------------------------------------------------------------------------------

#define cb_queue_size(q) cb_list_size((q))

#define cb_queue_front(q) cb_list_front((q))

#define cb_queue_back(q) cb_list_back((q))

#define cb_queue_foreach(q, it) cb_list_foreach((q), (it))

#define cb_queue_push(q, val) cb_list_push_back((q), (val))

#define cb_queue_pop(q) cb_list_pop_front((q))

//------------------------------------------------------------------------------------
// Deque 
//------------------------------------------------------------------------------------

#define cb_deque_size(dq) cb_list_size((dq))

#define cb_deque_front(dq) cb_list_front((dq))

#define cb_deque_back(dq) cb_list_back((dq))

#define cb_deque_foreach(dq, it) cb_list_foreach((dq), (it))

#define cb_queue_push_front(q, val) cb_list_push_front((q), (val))

#define cb_queue_push_back(q, val) cb_list_push_back((q), (val))

#define cb_queue_pop_front(q) cb_list_pop_front((q))

#define cb_queue_pop_back(q) cb_list_pop_back((q))


// TODO: Implement an allocator
// TODO: Implement a circular array
// TODO: Improve the queue implementation using the circular array
// TODO: Implement a priority queue
// TODO: Implement a hash map (using Sip Hash: https://en.wikipedia.org/wiki/SipHash) 
// TODO: Implement an AA Tree
// TODO: Implement a B+ Tree



//====================================================================================
// CBOX INTERNAL DECLARATIONS
//====================================================================================
// These are not meant to be called directly by the user.

void *cb__array_grow_back(void *array, size_t elem_size);
void *cb__array_shrink_back(void *array);
void *cb__list_grow_back(void *list, const void *data_ptr, const size_t elem_size);
void *cb__list_grow_front(void *list, const void *data_ptr, const size_t elem_size);
void *cb__list_shrink_front(void *list);
void *cb__list_shrink_back(void *list);
void *cb__dlist_grow_back(void *dlist, const void *data_ptr, const size_t elem_size);
void *cb__dlist_grow_front(void *dlist, const void *data_ptr, const size_t elem_size);
void *cb__dlist_shrink_front(void *dlist);
void *cb__dlist_shrink_back(void *dlist);

#endif // CBOX_H_

//====================================================================================
// CBOX IMPLEMENTATION
//====================================================================================
#ifdef CBOX_IMPLEMENTATION

#include <string.h>
#include <stdlib.h>

//------------------------------------------------------------------------------------
// String Implementation
//------------------------------------------------------------------------------------

CB_String cb__str_s(const char *s) {
    CB_String str;
    str.buf = (char *)s;
    str.len = (s == NULL) ? 0 : strlen(s);
    return str;
}

//------------------------------------------------------------------------------------
// Array Implementation
//------------------------------------------------------------------------------------

void *cb__array_grow_back(void *array, size_t elem_size) {
    if (array == NULL) {
        size_t initial_cap = 128;
        CB_ArrayHeader *__header = calloc(1, sizeof(CB_ArrayHeader) + initial_cap * elem_size);
        if (__header == NULL) return NULL;
        __header->size = 0;
        __header->capacity = initial_cap;
        return (void *)(__header + 1); // Return pointer to the data section
    }

    CB_ArrayHeader *__header = CB__ARRAY_HEADER(array);
    if (__header->size >= __header->capacity) {
        size_t __new_cap = __header->capacity << 1;
        CB_ArrayHeader *__tmp = realloc(__header, sizeof(CB_ArrayHeader) + __new_cap * elem_size);
        if (__tmp == NULL) return NULL;
        __header = __tmp;
        __header->capacity = __new_cap;
    }
    return (void *)(__header + 1);
}

void *cb__array_shrink_back(void *array) {
    if (array == NULL) return NULL;

    CB_ArrayHeader *__header = CB__ARRAY_HEADER(array);
    if (__header->size == 0) return (void *)(__header + 1);

    __header->size--;

    return (void *)(__header + 1);
}

//------------------------------------------------------------------------------------
// Linked List Implementation
//------------------------------------------------------------------------------------

void *cb__list_grow_front(void *list, const void *data_ptr, const size_t elem_size) {
    CB_ListHeader *__header = (CB_ListHeader *)list;
    if (__header == NULL) {
        __header = calloc(1, sizeof(CB_ListHeader));
        if (__header == NULL) return NULL;
        __header->head = NULL;
        __header->tail = NULL;
        __header->size = 0;
    }

    // Allocate node + space for the user's data payload
    CB_ListNode *__new = calloc(1, sizeof(CB_ListNode) + elem_size);
    if (__new == NULL) return __header;
    __new->next = NULL;
    void *__data_ptr = (__new + 1);
    memcpy(__data_ptr, data_ptr, elem_size);

    if (__header->size == 0) {
        __header->head = __new;
        __header->tail = __new;
    } else {
        __new->next = __header->head;
        __header->head = __new;
    }
    __header->size++;

    return __header;
}

void *cb__list_grow_back(void *list, const void *data_ptr, const size_t elem_size) {
    CB_ListHeader *__header = (CB_ListHeader *)list;
    if (__header == NULL) {
        __header = calloc(1, sizeof(CB_ListHeader));
        if (__header == NULL) return NULL;
        __header->head = NULL;
        __header->tail = NULL;
        __header->size = 0;
    }

    CB_ListNode *__new = calloc(1, sizeof(CB_ListNode) + elem_size);
    if (__new == NULL) return __header;
    __new->next = NULL;
    void *__data_ptr = (__new + 1);
    memcpy(__data_ptr, data_ptr, elem_size);

    if (__header->size == 0) {
        __header->head = __new;
        __header->tail = __new;
    } else {
        __header->tail->next = __new;
        __header->tail = __new;
    }
    __header->size++;

    return __header;
}

void *cb__list_shrink_front(void *list) {
    CB_ListHeader *__header = (CB_ListHeader *)list;
    if (__header == NULL || __header->size == 0) return __header;

    CB_ListNode *__old = __header->head;
    __header->head = __old->next;
    __old->next = NULL;

    if (__header->head == NULL) __header->tail = NULL;

    free(__old);
    __header->size--;

    return __header;
}

void *cb__list_shrink_back(void *list) {
    CB_ListHeader *__header = (CB_ListHeader *)list;
    if (__header == NULL || __header->size == 0) return __header;

    // Fast path for single element to avoid traversing/segfaulting
    if (__header->head == __header->tail) {
        free(__header->tail);
        __header->head = NULL;
        __header->tail = NULL;
        __header->size = 0;
        return __header;
    }

    // O(N) traversal for Singly Linked List pop_back
    CB_ListNode *__old = __header->head;
    while (__old->next != __header->tail) {
        __old = __old->next;
    }

    free(__header->tail);
    __old->next = NULL;
    __header->tail = __old;
    __header->size--;

    return __header;
}

//------------------------------------------------------------------------------------
// Doubly Linked List Implementation
//------------------------------------------------------------------------------------

void *cb__dlist_grow_front(void *dlist, const void *data_ptr, const size_t elem_size) {
    CB_DListHeader *__header = (CB_DListHeader *)dlist;
    if (__header == NULL) {
        __header = calloc(1, sizeof(CB_DListHeader));
        if (__header == NULL) return NULL;
        __header->head = NULL;
        __header->tail = NULL;
        __header->size = 0;
    }

    // Allocate node + space for the user's data payload
    CB_DListNode *__new = calloc(1, sizeof(CB_DListNode) + elem_size);
    if (__new == NULL) return __header;
    __new->next = NULL;
    __new->prev = NULL;

    // Shift pointer forward to copy user data directly into the payload memory area
    void *__data_ptr = (__new + 1);
    memcpy(__data_ptr, data_ptr, elem_size);

    if (__header->size == 0) {
        __header->head = __new;
        __header->tail = __new;
    } else {
        __new->next = __header->head;
        __header->head->prev = __new;
        __header->head = __new;
    }
    __header->size++;

    return __header;
}

void *cb__dlist_grow_back(void *dlist, const void *data_ptr, const size_t elem_size) {
    CB_DListHeader *__header = (CB_DListHeader *)dlist;
    if (__header == NULL) {
        __header = calloc(1, sizeof(CB_DListHeader));
        if (__header == NULL) return NULL;
        __header->head = NULL;
        __header->tail = NULL;
        __header->size = 0;
    }

    // Allocate node + space for the user's data payload
    CB_DListNode *__new = calloc(1, sizeof(CB_DListNode) + elem_size);
    if (__new == NULL) return __header;
    __new->next = NULL;
    __new->prev = NULL;
    void *__data_ptr = (__new + 1);
    memcpy(__data_ptr, data_ptr, elem_size);

    if (__header->size == 0) {
        __header->head = __new;
        __header->tail = __new;
    } else {
        __new->prev = __header->tail;
        __header->tail->next = __new;
        __header->tail = __new;
    }
    __header->size++;

    return __header;
}

void *cb__dlist_shrink_front(void *dlist) {
    CB_DListHeader *__header = (CB_DListHeader *)dlist;
    if (__header == NULL || __header->size == 0) return __header;

    CB_DListNode *__old = __header->head;
    __header->head = __old->next;

    if (__header->head != NULL) {
        __header->head->prev = NULL;
    } else {
        __header->tail = NULL;
    }

    free(__old);
    __header->size--;

    return __header;
}

void *cb__dlist_shrink_back(void *dlist) {
    CB_DListHeader *__header = (CB_DListHeader *)dlist;
    if (__header == NULL || __header->size == 0) return __header;

    CB_DListNode *__old = __header->tail;
    __header->tail = __old->prev;

    if (__header->tail != NULL) {
        __header->tail->next = NULL;
    } else {
        __header->head = NULL;
    }

    free(__old);
    __header->size--;

    return __header;
}

#endif // CBOX_IMPLEMENTATION
