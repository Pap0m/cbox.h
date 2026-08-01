#pragma once

#ifndef CBOX_H_
#define CBOX_H_

#include <stddef.h>
#include <stdint.h>

//------------------------------------------------------------------------------------
// Default Config Macros
//------------------------------------------------------------------------------------

#define CBAIPDEF
#define CBINTDEF 
#define CBUTILDEF

//====================================================================================
// CBOX PUBLIC API
//====================================================================================

//------------------------------------------------------------------------------------
// Allocator 
//------------------------------------------------------------------------------------

typedef struct CB_Chunk CB_Chunk;
typedef struct CB_FreeNode CB_FreeNode;
typedef struct CB_ArenaSnapshot CB_ArenaSnapshot;
typedef struct CB_Arena CB_Arena;

struct CB_Arena {
    CB_Chunk *first;
    CB_Chunk *current;

    CB_Chunk *cached_mem;

    size_t offset;
    size_t free;

    CB_ArenaSnapshot *snapshot_stack;
};

CBAIPDEF void *cb_arena_alloc(CB_Arena *arena, size_t req_size);
CBAIPDEF void cb_arena_clear(CB_Arena *arena);
CBAIPDEF void cb_arena_mark(CB_Arena *arena);
CBAIPDEF void cb_arena_release(CB_Arena *arena);
CBAIPDEF void cb_arena_destroy(CB_Arena *arena);
CBAIPDEF void cb_smemset(void *const ptr, const size_t len);

//------------------------------------------------------------------------------------
// Pool Allocator 
//------------------------------------------------------------------------------------

typedef struct {
    uint32_t index;
    uint32_t generation;
} CB_Handle;

typedef struct {
    uint32_t generation;
    uint32_t next_free;
} CB_Slot;

typedef struct {
    CB_Slot *slots;
    size_t elem_size;
    uint32_t next_free;
    CB_Arena *arena;
} CB_Pool;

#define CB__NULL_INDEX UINT32_MAX

// Gets the memory address of the user data payload right after the slot metadata
#define CB__SLOT_DATA(slt) ((slt) ? ((char *)(slt) + sizeof(CB_Slot)) : NULL)

#define cb_pool_new(arena_ptr, type) cb__pool_init((arena_ptr), sizeof(type))

#define cb_pool_spawn(pool_ptr, ...) \
    cb__pool_spawn((pool_ptr), &(__VA_ARGS__))

#define cb_pool_get(pool_ptr, type, handle) \
    ((type *)cb__pool_get((pool_ptr), (handle)))

#define cb_pool_destroy_entity(pool_ptr, handle) \
    cb__pool_destroy_entity((pool_ptr), (handle))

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
// File I/O 
//------------------------------------------------------------------------------------

bool cb_file_exists(const char *path);
bool cb_read_file(CB_Arena *arena, const char *path, CB_String *str);
bool cb_write_file(const char *path, CB_String str);
bool cb_append_to_file(const char *path, CB_String str);
bool cb_rename_file(const char *old_path, const char *new_path);
bool cb_copy_file(const char *src, const char *dst);
bool cb_delete_file(const char *path);

//------------------------------------------------------------------------------------
// Result / Expected System 
//------------------------------------------------------------------------------------

typedef enum {
    STATUS_OK,
    STATUS_ERR
} Result_Status;

typedef struct {
    int code;
    CB_String reason;
} Error_Payload;

typedef struct {
    Result_Status status;
    union {
        void *ok_value;
        Error_Payload err;
    } data;
} Result;

#define cb_panic(fmt, ...) do { \
    fprintf(stderr, "PANIC: [%s:%d in %s]: " fmt "\n", __FILE__, __LINE__, __func__, ##__VA_ARGS__); \
    fflush(stderr); \
    abort(); \
} while (0)

#define cb_ok(arena_ptr, val) ({ \
    typeof(val) __tmp = (val); \
    cb__result_ok((arena_ptr), &__tmp, sizeof(__tmp)); \
})    

#define cb_err(code, reason) \
    cb__result_err((code), cb_str(reason))
    
#define cb_is_ok(res) ((res).status == STATUS_OK)

#define cb_is_err(res) ((res).status == STATUS_ERR)

#define cb_extract_into(res, var) \
    memcpy(&(var), (res).data.ok_value, sizeof(var))
    
#define cb_unwrap_or_panic(res, var) do { \
    if (cb_is_ok(res)) { \
        memcpy(&(var), (res).data.ok_value, sizeof(var)); \
    } else { \
        cb_panic("%.*s", (int)(res).data.err.reason.len, (res).data.err.reason.buf); \
    } \
} while (0)

//------------------------------------------------------------------------------------
// Dynamic Array
//------------------------------------------------------------------------------------
// The array API relies on a hidden header placed in memory just before the actual
// array pointer. The user only ever sees a standard typed pointer (e.g., int*).

typedef struct {
    size_t size;
    size_t capacity;
    CB_Arena *arena;
} CB_ArrayHeader;

// Evaluates to the hidden header by doing pointer math backwards from the user's array pointer
#define CB__ARRAY_HEADER(arr) ((arr) ? (CB_ArrayHeader *)((char *)(arr) - sizeof(CB_ArrayHeader)) : NULL)

#define cb_array_new(arena_ptr, type) (type *)cb__array_init((arena_ptr), sizeof(type))

#define cb_array_size(arr) ((arr) ? CB__ARRAY_HEADER(arr)->size : 0)

#define cb_array_at(arr, idx) \
    (((arr) && CB__ARRAY_HEADER(arr)->size > 0) ? &(arr)[idx] : NULL)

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
    (arr) = NULL; \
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
    CB_Arena *arena;
};

#define CB__LIST_HEADER(lst) ((lst) ? (CB_ListHeader *)(lst) : NULL)

#define cb_list_new(arena_ptr, type) (type *)cb__list_init((arena_ptr))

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
    (lst) = NULL; \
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
    CB_Arena *arena;
};

#define CB__DLIST_HEADER(dlst) ((CB_DListHeader *)(dlst))

#define cb_dlist_new(arena_ptr, type) (type *)cb__dlist_init((arena_ptr))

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
    (dlst) = NULL; \
} while (0)

//------------------------------------------------------------------------------------
// Circular Array
//------------------------------------------------------------------------------------

typedef struct {
    size_t size;
    size_t capacity;
    size_t front;
    size_t back;
    CB_Arena *arena;
} CB_CArrayHeader;

// Evaluates to the hidden header by doing pointer math backwards from the user's array pointer
#define CB__CARRAY_HEADER(carr) ((carr) ? (CB_CArrayHeader *)((char *)(carr) - sizeof(CB_CArrayHeader)) : NULL)

#define cb_carray_new(arena_ptr, type) (type *)cb__carray_init((arena_ptr), sizeof(type))

#define cb_carray_size(carr) ((carr) ? CB__CARRAY_HEADER(carr)->size : 0)

// Retrieves a properly typed pointer to the first element's data
#define cb_carray_front(carr) \
    (((carr) && CB__CARRAY_HEADER(carr)->size > 0) ? \
        &(carr)[CB__CARRAY_HEADER(carr)->front] : NULL)

// Retrieves a properly typed pointer to the last element's data
#define cb_carray_back(carr) \
    (((carr) && CB__CARRAY_HEADER(carr)->size > 0) ? \
        &(carr)[(CB__CARRAY_HEADER(carr)->back - 1 + CB__CARRAY_HEADER(carr)->capacity) % CB__CARRAY_HEADER(carr)->capacity] : NULL)

// Safely iterates over the array. Uses a hidden __i variable to prevent shadowing,
// and dynamically assigns the current element's address to the user's iterator pointer 'it'.
#define cb_carray_foreach(carr, it) \
    for (size_t __i = 0; \
         __i < cb_carray_size(carr) && ((it) = &(carr)[(CB__CARRAY_HEADER(carr)->front + __i) % CB__CARRAY_HEADER(carr)->capacity], 1); \
         ++__i)
    
#define cb_carray_push_front(carr, val) do { \
    void *__tmp = cb__carray_grow((carr), sizeof(*(carr))); \
    if (__tmp) { \
        (carr) = __tmp; \
        CB_CArrayHeader *__h = CB__CARRAY_HEADER(carr); \
        __h->front = (__h->front - 1 + __h->capacity) % __h->capacity; \
        (carr)[__h->front] = (val); \
        __h->size++; \
    } \
} while (0)

#define cb_carray_push_back(carr, val) do { \
    void *__tmp = cb__carray_grow((carr), sizeof(*(carr))); \
    if (__tmp) { \
        (carr) = __tmp; \
        CB_CArrayHeader *__h = CB__CARRAY_HEADER(carr); \
        (carr)[__h->back] = (val); \
        __h->back = (__h->back + 1) % __h->capacity; \
        __h->size++; \
    } \
} while (0)

#define cb_carray_pop_front(carr) do { \
    if ((carr) && CB__CARRAY_HEADER(carr)->size > 0) { \
        CB__CARRAY_HEADER(carr)->front = (CB__CARRAY_HEADER(carr)->front + 1) % CB__CARRAY_HEADER(carr)->capacity; \
        CB__CARRAY_HEADER(carr)->size--; \
    } \
} while (0)

#define cb_carray_pop_back(carr) do { \
    if ((carr) && CB__CARRAY_HEADER(carr)->size > 0) { \
        CB__CARRAY_HEADER(carr)->back = (CB__CARRAY_HEADER(carr)->back - 1 + CB__CARRAY_HEADER(carr)->capacity) % CB__CARRAY_HEADER(carr)->capacity; \
        CB__CARRAY_HEADER(carr)->size--; \
    } \
} while (0)

#define cb_carray_free(carr) do { \
    (carr) = NULL; \
} while (0)


//------------------------------------------------------------------------------------
// Stack
//------------------------------------------------------------------------------------

#define cb_stack_new(arena_ptr, type) (type *)cb__array_init((arena_ptr), sizeof(type))

#define cb_stack_size(stk) cb_array_size((stk))

#define cb_stack_top(stk) cb_array_back((stk))

#define cb_stack_foreach(stk, it) cb_array_foreach((stk), (it))

#define cb_stack_push(stk, val) cb_array_push_back((stk), (val))

#define cb_stack_push_many(stk, ...) cb_array_push_back_many((stk), __VA_ARGS__)

#define cb_stack_pop(stk) cb_array_pop_back((stk))

#define cb_stack_free(stk) cb_array_free((stk))

//------------------------------------------------------------------------------------
// Queue 
//------------------------------------------------------------------------------------

#define cb_queue_new(arena_ptr, type) (type *)cb__carray_init((arena_ptr), sizeof(type))

#define cb_queue_size(q) cb_carray_size((q))

#define cb_queue_front(q) cb_carray_front((q))

#define cb_queue_back(q) cb_carray_back((q))

#define cb_queue_foreach(q, it) cb_carray_foreach((q), (it))

#define cb_queue_push(q, val) cb_carray_push_back((q), (val))

#define cb_queue_pop(q) cb_carray_pop_front((q))

#define cb_queue_free(q) cb_carray_free((q))

//------------------------------------------------------------------------------------
// Deque 
//------------------------------------------------------------------------------------

#define cb_deque_new(arena_ptr, type) (type *)cb__carray_init((arena_ptr), sizeof(type))

#define cb_deque_size(dq) cb_carray_size((dq))

#define cb_deque_front(dq) cb_carray_front((dq))

#define cb_deque_back(dq) cb_carray_back((dq))

#define cb_deque_foreach(dq, it) cb_carray_foreach((dq), (it))

#define cb_deque_push_front(dq, val) cb_carray_push_front((dq), (val))

#define cb_deque_push_back(dq, val) cb_carray_push_back((dq), (val))

#define cb_deque_pop_front(dq) cb_carray_pop_front((dq))

#define cb_deque_pop_back(dq) cb_carray_pop_back((dq))

#define cb_deque_free(dq) cb_carray_free((dq))

//------------------------------------------------------------------------------------
// HashMap Implementation
//------------------------------------------------------------------------------------

typedef struct {
    uint8_t state;
    uint64_t hash;
    CB_String key;
} CB_HashSlot;

typedef struct {
    size_t size;
    size_t tombstones;
    size_t capacity;
    uint8_t key[16];
    CB_Arena *arena;
} CB_HashMapHeader;

// Evaluates to the hidden header by doing pointer math backwards from the user's array pointer
#define CB__HASHMAP_HEADER(hm) ((hm) ? (CB_HashMapHeader *)((char *)(hm) - sizeof(CB_HashMapHeader)) : NULL)

#define cb_hashmap_new(arena_ptr, type) (type *)cb__hashmap_init((arena_ptr), sizeof(type))

#define cb_hashmap_size(hm) ((hm) ? CB__HASHMAP_HEADER(hm)->size : 0)

#define cb_hashmap_at(hm, idx) \
    (((hm) && CB__HASHMAP_HEADER(hm)->size > 0) ? &(hm)[idx] : NULL)

#define cb_hashmap_foreach(hm, it) \
    for (size_t __i = 0; \
            __i < ((hm) ? CB__HASHMAP_HEADER(hm)->capacity : 0) && (((it) = &(hm)[__i]), 1); \
            ++__i) \
        if ((it)->slot.state == CB__SLOT_OCCUPIED)

#define cb_hashmap_put(hm, k, v) do { \
    uint64_t __h; \
    if (cb__hash_string(&__h, CB__HASHMAP_HEADER(hm)->key, 16, (k))) { \
        void *__tmp = cb__hashmap_grow_back((hm), sizeof(*(hm))); \
        if (__tmp) (hm) = __tmp; \
        size_t __cap = CB__HASHMAP_HEADER(hm)->capacity; \
        size_t __idx = __h & (__cap - 1); \
        size_t __target = __cap; \
        while ((hm)[__idx].slot.state != CB__SLOT_EMPTY) { \
            if ((hm)[__idx].slot.state == CB__SLOT_OCCUPIED && (hm)[__idx].slot.hash == __h && \
                (hm)[__idx].slot.key.len == (k).len && memcmp((hm)[__idx].slot.key.buf, (k).buf, (k).len) == 0) { \
                __target = __idx; \
                break; \
            } \
            if ((hm)[__idx].slot.state == CB__SLOT_TOMBSTONE && __target == __cap) { \
                __target = __idx; \
            } \
            __idx = (__idx + 1) & (__cap - 1); \
        } \
        if (__target == __cap) __target = __idx; \
        if ((hm)[__target].slot.state == CB__SLOT_EMPTY) { \
            CB__HASHMAP_HEADER(hm)->size++; \
        } else if ((hm)[__target].slot.state == CB__SLOT_TOMBSTONE) { \
            CB__HASHMAP_HEADER(hm)->size++; \
            CB__HASHMAP_HEADER(hm)->tombstones--; \
        } \
        (hm)[__target].slot.state = CB__SLOT_OCCUPIED; \
        (hm)[__target].slot.hash = __h; \
        (hm)[__target].slot.key = (k); \
        (hm)[__target].val = (v); \
    } \
} while (0)

#define cb_hashmap_get(hm, k) \
    (((hm) && CB__HASHMAP_HEADER(hm)->size > 0) ? (typeof(&(hm)[0]))cb__hashmap_get((hm), sizeof(*(hm)), (k)) : NULL)
    
#define cb_hashmap_remove(hm, k) do { \
    typeof(&(hm)[0]) __target = cb_hashmap_get((hm), (k)); \
    if (__target) { \
        __target->slot.state = CB__SLOT_TOMBSTONE; \
        CB__HASHMAP_HEADER(hm)->size--; \
        CB__HASHMAP_HEADER(hm)->tombstones++; \
    } \
} while(0)

#define cb_hashmap_free(hm) do { \
    (hm) = NULL; \
} while (0)

//====================================================================================
// CBOX UTILS DECLARATIONS
//====================================================================================

CBUTILDEF bool cb_generate_128bit_key(void *key, size_t key_size);
CBUTILDEF bool cb_generate_256bit_key(void *key, size_t key_size);
CBUTILDEF bool cb_generate_512bit_key(void *key, size_t key_size);
CBUTILDEF uint8_t cb_pack_8bit_le(const uint8_t *p, size_t size);
CBUTILDEF uint16_t cb_pack_16bit_le(const uint8_t *p, size_t size);
CBUTILDEF uint32_t cb_pack_32bit_le(const uint8_t *p, size_t size);
CBUTILDEF uint64_t cb_pack_64bit_le(const uint8_t *p, size_t size);

//====================================================================================
// CBOX INTERNAL DECLARATIONS
//====================================================================================
// These are not meant to be called directly by the user.

CBINTDEF CB_Pool cb__pool_init(CB_Arena *arena, size_t elem_size);
CBINTDEF CB_Handle cb__pool_spawn(CB_Pool *pool, const void *data_ptr);
CBINTDEF void *cb__pool_get(CB_Pool *pool, CB_Handle handle);
CBINTDEF void cb__pool_destroy_entity(CB_Pool *pool, CB_Handle handle);
CBINTDEF CB_Slot *cb__slot_at(CB_Slot *slots, const size_t elem_size, const size_t index);
CBINTDEF Result cb__result_ok(CB_Arena *arena, const void *data_ptr, size_t elem_size);
CBINTDEF Result cb__result_err(int code, CB_String reason);
CBINTDEF void *cb__array_init(CB_Arena *arena, size_t elem_size);
CBINTDEF void *cb__array_grow_back(void *array, size_t elem_size);
CBINTDEF void *cb__array_shrink_back(void *array);
CBINTDEF void *cb__list_init(CB_Arena *arena);
CBINTDEF void *cb__list_grow_back(void *list, const void *data_ptr, const size_t elem_size);
CBINTDEF void *cb__list_grow_front(void *list, const void *data_ptr, const size_t elem_size);
CBINTDEF void *cb__list_shrink_front(void *list);
CBINTDEF void *cb__list_shrink_back(void *list);
CBINTDEF void *cb__dlist_init(CB_Arena *arena);
CBINTDEF void *cb__dlist_grow_back(void *dlist, const void *data_ptr, const size_t elem_size);
CBINTDEF void *cb__dlist_grow_front(void *dlist, const void *data_ptr, const size_t elem_size);
CBINTDEF void *cb__dlist_shrink_front(void *dlist);
CBINTDEF void *cb__dlist_shrink_back(void *dlist);
CBINTDEF void *cb__carray_init(CB_Arena *arena, size_t elem_size);
CBINTDEF void *cb__carray_grow(void *carray, size_t elem_size);
CBINTDEF void *cb__hashmap_init(CB_Arena *arena, size_t elem_size);
CBINTDEF void *cb__hashmap_grow_back(void *hashmap, size_t elem_size);
CBINTDEF void *cb__hashmap_get(void *hashmap, size_t elem_size, CB_String key);
CBINTDEF bool cb__hash_string(uint64_t *hash_out, uint8_t *key, size_t key_size, const CB_String str);

#endif // CBOX_H_

//====================================================================================
// CBOX IMPLEMENTATION
//====================================================================================
#ifdef CBOX_IMPLEMENTATION

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/types.h>
#include <unistd.h>

#ifdef __linux__
#include <sys/mman.h>
#include <sys/random.h>
#elif _WIN32
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#endif

#define cb_defer goto defer;

//------------------------------------------------------------------------------------
// Result Implementation
//------------------------------------------------------------------------------------

Result cb__result_ok(CB_Arena *arena, const void *data_ptr, size_t elem_size) {
    Result r = {0};
    r.status = STATUS_OK;
    r.data.ok_value = cb_arena_alloc(arena, elem_size);
    if (r.data.ok_value) memcpy(r.data.ok_value, data_ptr, elem_size);
    return r;
}

Result cb__result_err(int code, CB_String reason) {
    return (Result) {
        .status = STATUS_ERR,
        .data.err = { .code = code, .reason = reason }
    };
}

//------------------------------------------------------------------------------------
// Allocator Implementation
//------------------------------------------------------------------------------------

#define CB__MB(n) (1024 * 1024 * (n))
#define CB__ALIGN_UP(x, align) (((x) + ((align) - 1)) & ~((align) - 1))

struct CB_Chunk {
    uintptr_t base;
    CB_Chunk *next;
    size_t size;
};

#define CB__CHUNK_SIZE CB__ALIGN_UP(sizeof(CB_Chunk), 16)

struct CB_ArenaSnapshot {
    CB_Chunk *chunk;
    size_t offset;
    CB_ArenaSnapshot *prev;
};

void *cb_arena_alloc(CB_Arena *arena, size_t req_size) {
    if (arena == NULL) return NULL;
    if (req_size == 0) return NULL;
    
    size_t total_req = req_size + CB__CHUNK_SIZE;
    size_t total_size = CB__ALIGN_UP(total_req, CB__MB(2));

    size_t alloc_size = CB__ALIGN_UP(req_size, 16);

    if (arena->current == NULL) {
        // TODO: guarantee 2MB boundary
#ifdef __linux__
        void *region = mmap(NULL, total_size, PROT_WRITE | PROT_READ, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        if (region == MAP_FAILED) return NULL;
#elif _WIN32
        void *region = VirtualAlloc(NULL, total_size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (region == NULL) return NULL;
#endif

        // build the chunk
        CB_Chunk *chunk = (CB_Chunk *)region;
        chunk->base = (uintptr_t)chunk;
        chunk->size = total_size;
        chunk->next = NULL;
        
#ifdef CBOX_SECURE_ZEROED_MEMORY
        cb_smemset((void *)((char *)chunk->base + CB__CHUNK_SIZE), chunk->size - CB__CHUNK_SIZE);
#endif

        // build the arena
        arena->first = chunk;
        arena->current = chunk;
        arena->offset = 0;
        arena->free = total_size - CB__CHUNK_SIZE;
        // arena->free_list = NULL;
    }

    // not enough memory, ask for another chunk of memory
    if (arena->free < alloc_size) {
        CB_Chunk *new_chunk = NULL;
        // search a suitable chunk on the cached_mem
        CB_Chunk *prev = NULL;
        CB_Chunk *curr = arena->cached_mem;

        while (curr) {
            if (curr->size >= (alloc_size + CB__CHUNK_SIZE)) break;

            prev = curr;
            curr = curr->next;
        }

        if (curr != NULL) {
            // it found a suitable chunk
            if (prev == NULL) {
                arena->cached_mem = curr->next;
            } else {
                prev->next = curr->next;
            }

            new_chunk = curr;
            new_chunk->next = NULL;

            curr = NULL;
            prev = NULL;
        } else {
#ifdef __linux__
            void *region = mmap(NULL, total_size, PROT_WRITE | PROT_READ, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
            if (region == MAP_FAILED) return NULL;
#elif _WIN32
            void *region = VirtualAlloc(NULL, total_size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
            if (region == NULL) return NULL;
#endif

            new_chunk = (CB_Chunk *)region;     
            new_chunk->base = (uintptr_t)new_chunk;
            new_chunk->size = total_size;
            new_chunk->next = NULL;
        } 
        
#ifdef CBOX_SECURE_ZEROED_MEMORY
        cb_smemset((void *)((char *)new_chunk->base + CB__CHUNK_SIZE), new_chunk->size - CB__CHUNK_SIZE);
#endif
        
        // link the old chunk to the new chunk
        arena->current->next = new_chunk;

        // make the chunk the current one
        arena->current = new_chunk;
        arena->offset = 0;
        arena->free = new_chunk->size - CB__CHUNK_SIZE;

        new_chunk = NULL;
    }

    size_t curr_offset = arena->offset;
    arena->offset += alloc_size;
    arena->free -= alloc_size;

    return (void *)((char *)arena->current->base + CB__CHUNK_SIZE + curr_offset);
}

void cb_arena_clear(CB_Arena *arena) {
    if (arena == NULL) return;
    if (arena->current == NULL) return;

    arena->current = arena->first;
    arena->offset = 0;
    arena->free = arena->current->size - CB__CHUNK_SIZE;

    arena->snapshot_stack = NULL;

    if (arena->current->next != NULL) {
        // push it into the arena->cached_mem
        if (arena->cached_mem == NULL) {
            arena->cached_mem = arena->current->next;
        } else {
            CB_Chunk *curr = arena->cached_mem;
            while (curr->next) {
                curr = curr->next;
            }
            curr->next = arena->current->next;
            curr = NULL;
        }
        arena->current->next = NULL;
    }
}

void cb_arena_mark(CB_Arena *arena) {
    if (arena == NULL) return;
    if (arena->current == NULL) return;

    CB_Chunk *snapshot_chunk = arena->current;
    size_t snapshot_offset = arena->offset;

    CB_ArenaSnapshot *snapshot = (CB_ArenaSnapshot *)cb_arena_alloc(arena, sizeof(CB_ArenaSnapshot));
    if (snapshot == NULL) return;

    snapshot->chunk = snapshot_chunk;
    snapshot->offset = snapshot_offset;
    snapshot->prev = arena->snapshot_stack;

    // push it to the top of the snapshot stack on the arena struct
    arena->snapshot_stack = snapshot;
}

void cb_arena_release(CB_Arena *arena) {
    if (arena == NULL) return;
    if (arena->current == NULL || arena->snapshot_stack == NULL) return;
    
    // pop the snapshot from the stack
    CB_ArenaSnapshot *snapshot = arena->snapshot_stack;

    CB_Chunk *snapshot_chunk = snapshot->chunk;
    size_t snapshot_offset = snapshot->offset;

    // pop the stack ptr one level
    arena->snapshot_stack = snapshot->prev;

#ifdef CBOX_SECURE_ZEROED_MEMORY
    size_t old_offset = arena->offset;
#endif

    // rewind arena
    arena->current = snapshot_chunk;
    arena->offset = snapshot_offset;
    arena->free = arena->current->size - CB__CHUNK_SIZE - arena->offset;

#ifdef CBOX_SECURE_ZEROED_MEMORY
    if (old_offset > snapshot_offset) {
        cb_smemset((void *)((char *)arena->current->base + CB__CHUNK_SIZE + arena->offset), 
            old_offset - snapshot_offset);
    }
#endif

    // move the extra chunk to the arena->cached_mem
    if (arena->current->next != NULL) {
#ifdef CBOX_SECURE_ZEROED_MEMORY
        CB_Chunk *to_zero = arena->current->next;
        while (to_zero) {
            cb_smemset((void *)((char *)to_zero->base + CB__CHUNK_SIZE), to_zero->size - CB__CHUNK_SIZE);
            to_zero = to_zero->next;
        }
#endif
        
        // push it into the arena->cached_mem
        if (arena->cached_mem == NULL) {
            arena->cached_mem = arena->current->next;
        } else {
            CB_Chunk *curr = arena->cached_mem;
            while (curr->next) {
                curr = curr->next;
            }
            curr->next = arena->current->next;
            curr = NULL;
        }
        arena->current->next = NULL;
    }
}

void cb_arena_destroy(CB_Arena *arena) {
    if (arena == NULL || arena->current == NULL) return;

    // Cache the next pointer before unmapping
    CB_Chunk *curr = arena->first;
    while (curr) {
        CB_Chunk *next = curr->next;

#ifdef CBOX_SECURE_ZEROED_MEMORY
        cb_smemset((void *)curr->base, curr->size);
#endif
        
#ifdef __linux__
        munmap((void *)curr->base, curr->size);
#elif _WIN32
        VirtualFree((void *)curr->base, curr->size, MEM_RELEASE);
#endif

        curr = next;
    }

    // Do the same for the cached list
    curr = arena->cached_mem;
    while (curr) {
        CB_Chunk *next = curr->next;

#ifdef CBOX_SECURE_ZEROED_MEMORY
        cb_smemset((void *)curr->base, curr->size);
#endif
        
#ifdef __linux__
        munmap((void *)curr->base, curr->size);
#elif _WIN32
        VirtualFree((void *)curr->base, curr->size, MEM_RELEASE);
#endif
        curr = next;
    }

    // Completely reset all arena state
    arena->first = NULL;
    arena->current = NULL;
    arena->offset = 0;
    arena->free = 0;
    arena->snapshot_stack = NULL;

    arena->cached_mem = NULL;
}

void cb_smemset(void *const ptr, const size_t len) {
    #ifdef __STDC_LIB_EXT1__
        memset_s(ptr, len, 0, len);
    #else
        volatile uint8_t *volatile ptr_ = (volatile uint8_t *volatile) ptr;
        for (size_t i = (size_t) 0U; i < len; ++i) {
            ptr_[i] = 0U;
        }
    #endif
}

//------------------------------------------------------------------------------------
// Pool Allocator Implementation
//------------------------------------------------------------------------------------

// Calculates the true memory address of a slot based on the custom stride
CB_Slot *cb__slot_at(CB_Slot *slots, const size_t elem_size, const size_t index) {
    if (slots == NULL) return NULL;
    return (CB_Slot *)((char *)slots + (index * (sizeof(CB_Slot) + elem_size)));
}

CB_Pool cb__pool_init(CB_Arena *arena, size_t elem_size) {
    return (CB_Pool) {
        .slots = cb__array_init(arena, sizeof(CB_Slot) + elem_size),
        .elem_size = elem_size,
        .next_free = CB__NULL_INDEX, // no free slots initially 
        .arena = arena,
    };
}

CB_Handle cb__pool_spawn(CB_Pool *pool, const void *data_ptr) {
    CB_Handle handle = {0};
    if (pool == NULL || pool->slots == NULL) return handle;

    uint32_t target_index;
    CB_Slot *slot;

    // Re-use a recycled slot from the free list if available
    if (pool->next_free != CB__NULL_INDEX) {
        target_index = pool->next_free;
        slot = cb__slot_at(pool->slots, pool->elem_size, target_index);
        
        // Pop the slot from the free list
        pool->next_free = slot->next_free;
    } else {
        target_index = CB__ARRAY_HEADER(pool->slots)->size;

        pool->slots = cb__array_grow_back(pool->slots, sizeof(CB_Slot) + pool->elem_size);
        
        CB__ARRAY_HEADER(pool->slots)->size++;

        slot = cb__slot_at(pool->slots, pool->elem_size, target_index);
        slot->generation = 1;
    }
    
    // Copy the user's data into the payload arena 
    if (data_ptr != NULL) {
        memcpy(CB__SLOT_DATA(slot), data_ptr, pool->elem_size);
    }

    handle.index = target_index;
    handle.generation = slot->generation;

    return handle;
}

void *cb__pool_get(CB_Pool *pool, CB_Handle handle) {
    if (pool == NULL || pool->slots == NULL) return NULL;

    // Check if index is within the bounds of the underlying array
    if (handle.index >= CB__ARRAY_HEADER(pool->slots)->size) return NULL;

    CB_Slot *slot = cb__slot_at(pool->slots, pool->elem_size, handle.index);

    // Check if the entity is still alive
    if (slot->generation != handle.generation) return NULL;

    return CB__SLOT_DATA(slot);
}

void cb__pool_destroy_entity(CB_Pool *pool, CB_Handle handle) {
    if (pool == NULL || pool->slots == NULL) return;
    if (handle.index >= CB__ARRAY_HEADER(pool->slots)->size) return;

    CB_Slot *slot = cb__slot_at(pool->slots, pool->elem_size, handle.index);

    // Ensure the handle matches the current generation
    if (slot->generation != handle.generation) return;

    // Increment generation to invalidate all old handles currently
    slot->generation++;
    
    // Push the slot to the front of the free list
    slot->next_free = pool->next_free;
    pool->next_free = handle.index;
}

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
// File I/O Implementation
//------------------------------------------------------------------------------------

bool cb_file_exists(const char *path) {
    if (path == NULL) return false;

#ifdef _WIN32
    DWORD attr = GetFileAttributesA(path);
    // Check that exists and that actually it is a file
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
#elif __linux__
    return access(path, F_OK) == 0;
#endif
}

bool cb_read_file(CB_Arena *arena, const char *path, CB_String *str) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) cb_defer;
    
    long long size = 0;
    if (fseek(f, 0L, SEEK_END) != 0) cb_defer;
#ifdef _WIN32
    size = _telli64(_fileno(f));
#elif __linux__ 
    size = ftell(f);
#endif
    if (size < 0) cb_defer;
    if (fseek(f, 0L, SEEK_SET) != 0) cb_defer;

    size_t old_len = str->len;
    size_t file_size = (size_t)size;
    size_t new_len = old_len + file_size;

    char *buffer = (char *)cb_arena_alloc(arena, new_len + 1);
    if (buffer == NULL) cb_defer;

    if (str->buf != NULL && str->len > 0) {
        memcpy(buffer, str->buf, old_len);
    }
    
    if (fread(buffer + old_len, 1, file_size, f) != file_size) cb_defer;
    if (ferror(f)) cb_defer;

    buffer[new_len] = '\0';

    fclose(f);

    str->buf = buffer;
    str->len = new_len;
    
    return true;

defer:
    if (f) fclose(f);
    return false;
}

bool cb_write_file(const char *path, CB_String str) {
   FILE *f = fopen(path, "wb"); 
   if (f == NULL) cb_defer;

   if (str.buf != NULL &&str.len > 0) {
       if (fwrite(str.buf, 1, str.len, f) != str.len) cb_defer;
   }

   fclose(f);
   return true;

defer:
    if (f) fclose(f);
    return false;
}

bool cb_append_to_file(const char *path, CB_String str) {
    FILE *f = fopen(path, "ab");
    if (f == NULL) cb_defer;

    if (str.buf != NULL && str.len > 0) {
        if (fwrite(str.buf, 1, str.len, f) != str.len) cb_defer;
    }
    
    fclose(f);
    return true;
    
defer:
    if (f) fclose(f);
    return false;
}

bool cb_rename_file(const char *old_path, const char *new_path) {
    if (old_path == NULL || new_path == NULL) return false;
    
    if (rename(old_path, new_path) == 0) return true;

    return false;
}

bool cb_copy_file(const char *src, const char *dst) {
    FILE *f_src = fopen(src, "rb");
    FILE *f_dst = NULL;
    
    if (f_src == NULL) cb_defer;
    
    f_dst = fopen(dst, "wb");
    if (f_dst == NULL) cb_defer;

    char buffer[4096];
    size_t bytes_read;

    // Stream the file in chunks to avoid allocating a massive buffer for large files
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), f_src)) > 0) {
        if (fwrite(buffer, 1, bytes_read, f_dst) != bytes_read) cb_defer;
    }

    if (ferror(f_src)) cb_defer;

    fclose(f_src);
    fclose(f_dst);
    return true;
    
defer:
    if (f_src) fclose(f_src);
    if (f_dst) fclose(f_dst);
    return false;
}

bool cb_delete_file(const char *path) {
    if (path == NULL) return false;
    if (remove(path) == 0) return true;

    return false;
}

//------------------------------------------------------------------------------------
// Array Implementation
//------------------------------------------------------------------------------------

void *cb__array_init(CB_Arena *arena, size_t elem_size) {
    size_t initial_cap = 128;
    CB_ArrayHeader *__header = cb_arena_alloc(arena, sizeof(CB_ArrayHeader) + initial_cap * elem_size);
    if (__header == NULL) return NULL;
    __header->size = 0;
    __header->capacity = initial_cap;
    __header->arena = arena;
    return (void *)(__header + 1);
}

void *cb__array_grow_back(void *array, size_t elem_size) {
    CB_ArrayHeader *__header = CB__ARRAY_HEADER(array);
    if (__header == NULL) return (void *)(__header + 1);
    
    if (__header->size >= __header->capacity) {
        size_t __new_cap = __header->capacity << 1;
        size_t old_size = sizeof(CB_ArrayHeader) + __header->capacity * elem_size;
        size_t new_size = sizeof(CB_ArrayHeader) + __new_cap * elem_size;
        
        CB_ArrayHeader *__tmp = cb_arena_alloc(__header->arena, new_size);
        if (__tmp == NULL) return NULL;
        memcpy(__tmp, __header, old_size);
        
        __header = __tmp;
        __header->capacity = __new_cap;
    }
    return (void *)(__header + 1);
}

void *cb__array_shrink_back(void *array) {
    CB_ArrayHeader *__header = CB__ARRAY_HEADER(array);
    if (__header == NULL || __header->size == 0) return (void *)(__header + 1);

    __header->size--;

    return (void *)(__header + 1);
}

//------------------------------------------------------------------------------------
// Linked List Implementation
//------------------------------------------------------------------------------------

void *cb__list_init(CB_Arena *arena) {
    CB_ListHeader *__header = cb_arena_alloc(arena, sizeof(CB_ListHeader));
    if (__header == NULL) return NULL;
    __header->head = NULL;
    __header->tail = NULL;
    __header->size = 0;
    __header->arena = arena;
    return __header;
}

void *cb__list_grow_front(void *list, const void *data_ptr, const size_t elem_size) {
    CB_ListHeader *__header = (CB_ListHeader *)list;
    if (__header == NULL) return __header;

    // Allocate node + space for the user's data payload
    CB_ListNode *__new = cb_arena_alloc(__header->arena, sizeof(CB_ListNode) + elem_size);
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
    if (__header == NULL) return __header;

    CB_ListNode *__new = cb_arena_alloc(__header->arena, sizeof(CB_ListNode) + elem_size);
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

    __header->size--;
    return __header;
}

void *cb__list_shrink_back(void *list) {
    CB_ListHeader *__header = (CB_ListHeader *)list;
    if (__header == NULL || __header->size == 0) return __header;

    // Fast path for single element to avoid traversing/segfaulting
    if (__header->head == __header->tail) {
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

    __old->next = NULL;
    __header->tail = __old;
    __header->size--;

    return __header;
}

//------------------------------------------------------------------------------------
// Doubly Linked List Implementation
//------------------------------------------------------------------------------------

void *cb__dlist_init(CB_Arena *arena) {
    CB_DListHeader *__header = cb_arena_alloc(arena, sizeof(CB_DListHeader));
    if (__header == NULL) return NULL;
    __header->head = NULL;
    __header->tail = NULL;
    __header->size = 0;
    __header->arena = arena;
    return __header;
}

void *cb__dlist_grow_front(void *dlist, const void *data_ptr, const size_t elem_size) {
    CB_DListHeader *__header = (CB_DListHeader *)dlist;
    if (__header == NULL) return __header;

    // Allocate node + space for the user's data payload
    CB_DListNode *__new = cb_arena_alloc(__header->arena, sizeof(CB_DListNode) + elem_size);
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
    if (__header == NULL) return __header;

    // Allocate node + space for the user's data payload
    CB_DListNode *__new = cb_arena_alloc(__header->arena, sizeof(CB_DListNode) + elem_size);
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

    __header->size--;
    return __header;
}

//------------------------------------------------------------------------------------
// Circular Array Implementation
//------------------------------------------------------------------------------------

void *cb__carray_init(CB_Arena *arena, size_t elem_size) {
    size_t initial_cap = 128;
    CB_CArrayHeader *__header = cb_arena_alloc(arena, sizeof(CB_CArrayHeader) + initial_cap * elem_size);
    if (__header == NULL) return NULL;
    
    __header->size = 0;
    __header->capacity = initial_cap;
    __header->front = 0;
    __header->back = 0;
    __header->arena = arena;
    
    return (void *)(__header + 1);
}

void *cb__carray_grow(void *carray, size_t elem_size) {
    CB_CArrayHeader *__header = CB__CARRAY_HEADER(carray);
    if (__header == NULL) return (void *)(__header + 1);
    
    if (__header->size >= __header->capacity) {
        size_t __new_cap = __header->capacity << 1;
        size_t new_size = sizeof(CB_CArrayHeader) + __new_cap * elem_size;
        
        CB_CArrayHeader *__tmp = cb_arena_alloc(__header->arena, new_size);
        if (__tmp == NULL) return NULL;
        
        // Setup new header state
        __tmp->size = __header->size;
        __tmp->capacity = __new_cap;
        __tmp->arena = __header->arena;
        __tmp->front = 0;
        __tmp->back = __header->size; // back now points exactly after the unwrapped data
        
        // unwrap the elements into the new contiguous space sequentially
        char *dst = (char *)(__tmp + 1);
        char *src = (char *)(__header + 1);
        
        for (size_t i = 0; i < __header->size; i++) {
            size_t src_idx = (__header->front + i) % __header->capacity;
            memcpy(dst + (i * elem_size), src + (src_idx * elem_size), elem_size);
        }
        
        __header = __tmp;
    }
    return (void *)(__header + 1);
}

//------------------------------------------------------------------------------------
// HashMap Implementation
//------------------------------------------------------------------------------------

#define CB__SLOT_EMPTY     0
#define CB__SLOT_OCCUPIED  1
#define CB__SLOT_TOMBSTONE 2

void *cb__hashmap_init(CB_Arena *arena, size_t elem_size) {
    uint8_t key[16] = {0};
    if (!cb_generate_128bit_key(key, sizeof(key))) return NULL;
    size_t initial_cap = 128;
    CB_HashMapHeader *__header = cb_arena_alloc(arena, sizeof(CB_HashMapHeader) + initial_cap * elem_size);
    if (__header == NULL) return NULL;
    __header->size = 0;
    __header->capacity = initial_cap;
    memcpy(__header->key, key, sizeof(key));
    __header->arena = arena;
    return (void *)(__header + 1);
}

void *cb__hashmap_grow_back(void *hashmap, size_t elem_size) {
    CB_HashMapHeader *__header = CB__HASHMAP_HEADER(hashmap);
    if (__header == NULL) return (void *)(__header + 1);

    double load_factor = (double)(__header->size + __header->tombstones) / (double)__header->capacity;
    
    if (load_factor >= 0.70) {
        size_t __new_cap = __header->capacity << 1;
        size_t new_size = sizeof(CB_HashMapHeader) + __new_cap * elem_size;
        
        CB_HashMapHeader *__tmp = cb_arena_alloc(__header->arena, new_size);
        if (__tmp == NULL) return NULL;
        
        // 0 corresponds to CB__SLOT_EMPTY
        memset(__tmp + 1, 0, __new_cap * elem_size);
        
        __tmp->size = 0;
        __tmp->tombstones = 0;
        __tmp->capacity = __new_cap;
        __tmp->arena = __header->arena;
        memcpy(__tmp->key, __header->key, sizeof(__header->key));

        // rehashing
        CB_HashSlot *old_slots = (CB_HashSlot *)(__header + 1);
        char *new_array = (char *)(__tmp + 1);

        for (size_t i = 0; i < __header->capacity; ++i) {
            CB_HashSlot *old_slot = (CB_HashSlot *)((char *)old_slots + (i * elem_size));
          
            // Only rehash currently occupied slots and discard tombstones entirely 
            if (old_slot->state == CB__SLOT_OCCUPIED) {
                size_t idx = old_slot->hash & (__new_cap - 1);
                CB_HashSlot *new_slot = (CB_HashSlot *)(new_array + (idx * elem_size));

                while (new_slot->state != CB__SLOT_EMPTY) {
                    idx = (idx + 1) & (__new_cap - 1);
                    new_slot = (CB_HashSlot *)(new_array + (idx * elem_size));
                }

                // copy the entire struct
                memcpy(new_slot, old_slot, elem_size);
                __tmp->size++;
            }
        }
        return (void *)new_array;
    }
    return (void *)(__header + 1);
}

void *cb__hashmap_get(void *hashmap, size_t elem_size, CB_String key) {
    CB_HashMapHeader *__header = CB__HASHMAP_HEADER(hashmap);
    if (__header == NULL || __header->size == 0) return NULL;

    uint64_t __h;
    if (!cb__hash_string(&__h, __header->key, sizeof(__header->key), key)) return NULL;

    size_t __cap = __header->capacity;
    size_t __idx = __h & (__cap - 1);
    char *array = (char *)(__header + 1);

    while (1) {
        CB_HashSlot *slot = (CB_HashSlot *)(array + (__idx * elem_size));

        // Stop probing if we hit an empty slot
        if (slot->state == CB__SLOT_EMPTY) return NULL;
        
        // Only return if it's occupied and the keys match exactly
        if (slot->state == CB__SLOT_OCCUPIED && slot->hash == __h && 
            slot->key.len == key.len && memcmp(slot->key.buf, key.buf, key.len) == 0) {
            return (void *)slot;
        }
        
        __idx = (__idx + 1) & (__cap - 1);
    }
    return NULL;
}

// Macro for circular left shift (Rotation)
#define CB__ROTL(x, b) (uint64_t)((x) = ((x) << (b)) | ((x) >> (64 - (b))))

// SipRound Macro
#define CB__SIPROUND do { \
    /* Vertical Mix */ \
    /* Addition */ \
    v0 += v1; \
    v2 += v3; \
    /* Rotation */ \
    CB__ROTL(v1, 13); \
    CB__ROTL(v3, 16); \
    /* XOR */ \
    v1 ^= v0; \
    v3 ^= v2; \
    /* Rotate v0 */ \
    CB__ROTL(v0, 32); \
    /* Horizontal Mix */ \
    /* Addition */ \
    v2 += v1; \
    v0 += v3; \
    /* Rotation */ \
    CB__ROTL(v1, 17); \
    CB__ROTL(v3, 21); \
    /* XOR */ \
    v1 ^= v2; \
    v3 ^= v0; \
    /* Rotate v2 */ \
    CB__ROTL(v2, 32); \
} while (0)

bool cb__hash_string(uint64_t *hash_out, uint8_t *key, size_t key_size, const CB_String str) {
    if (key_size != 16) return false;

    const uint64_t k0 = cb_pack_64bit_le(key, key_size / 2);
    
    const uint64_t k1 = cb_pack_64bit_le(key + 8, key_size / 2);

    uint64_t v0 = k0 ^ 0x736f6d6570736575;
    uint64_t v1 = k1 ^ 0x646f72616e646f6d;
    uint64_t v2 = k0 ^ 0x6c7967656e657261;
    uint64_t v3 = k1 ^ 0x7465646279746573;
    
    size_t left = str.len % 8;
    const uint8_t *ptr = (const uint8_t *)str.buf;
    const uint8_t *end = ptr + (str.len - (left));

    while (ptr < end) {
        // pack it into a one 8 byte unsigned integer
        uint64_t mi = cb_pack_64bit_le(ptr, 8);

        // pre-mix 
        v3 ^= mi;

        CB__SIPROUND;
        CB__SIPROUND;

        // post-mix
        v0 ^= mi;

        // move to the next 8 bytes
        ptr += 8;
    }

    // if str is less than 8 bytes
    uint64_t b = ((uint64_t)(str.len & 0xFF)) << 56;
    switch (left) {
        case 7: b |= ((uint64_t)ptr[6]) << 48; __attribute__((fallthrough));
        case 6: b |= ((uint64_t)ptr[5]) << 40; __attribute__((fallthrough));
        case 5: b |= ((uint64_t)ptr[4]) << 32; __attribute__((fallthrough));
        case 4: b |= ((uint64_t)ptr[3]) << 24; __attribute__((fallthrough));
        case 3: b |= ((uint64_t)ptr[2]) << 16; __attribute__((fallthrough));
        case 2: b |= ((uint64_t)ptr[1]) << 8; __attribute__((fallthrough));
        case 1: b |= ((uint64_t)ptr[0]); __attribute__((fallthrough));
        case 0: break;
    }

    v3 ^= b;
    CB__SIPROUND;
    CB__SIPROUND;
    v0 ^= b;

    v2 ^= 0xFF;

    CB__SIPROUND;
    CB__SIPROUND;
    CB__SIPROUND;
    CB__SIPROUND;

    *hash_out = v0 ^ v1 ^ v2 ^ v3;
    
    return true;
}

//====================================================================================
// CBOX UTILS IMPLEMENTATION 
//====================================================================================

bool cb_generate_128bit_key(void *key, size_t key_size) {
    if (key_size != 16) return false;
#ifdef __linux__
    ssize_t size = getrandom(key, key_size, GRND_NONBLOCK);
    if (size < 16) return false;
#elif _WIN32
    NTSTATUS status = BCryptGenRandom(0, key, key_size, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (status != STATUS_SUCCESS) return false;
#endif 
    return true;
}

bool cb_generate_256bit_key(void *key, size_t key_size) {
    if (key_size != 32) return false;
#ifdef __linux__
    ssize_t size = getrandom(key, key_size, GRND_NONBLOCK);
    if (size < 32) return false;
#elif _WIN32
    NTSTATUS status = BCryptGenRandom(0, key, key_size, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (status != STATUS_SUCCESS) return false;
#endif 
    return true;
}

bool cb_generate_512bit_key(void *key, size_t key_size) {
    if (key_size != 64) return false;
#ifdef __linux__
    ssize_t size = getrandom(key, key_size, GRND_NONBLOCK);
    if (size < 64) return false;
#elif _WIN32
    NTSTATUS status = BCryptGenRandom(0, key, key_size, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (status != STATUS_SUCCESS) return false;
#endif 
    return true;
}

uint8_t cb_pack_8bit_le(const uint8_t *p, size_t size) {
    uint8_t packed = 0;
    size_t limit = size < sizeof(packed) ? size : sizeof(packed);
    for (size_t i = 0; i < limit; ++i) {
        packed |= ((uint8_t)p[i] << (i * 8));
    }
    return packed;
}

uint16_t cb_pack_16bit_le(const uint8_t *p, size_t size) {
    uint16_t packed = 0;
    size_t limit = size < sizeof(packed) ? size : sizeof(packed);
    for (size_t i = 0; i < limit; ++i) {
        packed |= ((uint16_t)p[i] << (i * 8));
    }
    return packed;
}

uint32_t cb_pack_32bit_le(const uint8_t *p, size_t size) {
    uint32_t packed = 0;
    size_t limit = size < sizeof(packed) ? size : sizeof(packed);
    for (size_t i = 0; i < limit; ++i) {
        packed |= ((uint32_t)p[i] << (i * 8));
    }
    return packed;
}

uint64_t cb_pack_64bit_le(const uint8_t *p, size_t size) {
    uint64_t packed = 0;
    size_t limit = size < sizeof(packed) ? size : sizeof(packed);
    for (size_t i = 0; i < limit; ++i) {
        packed |= ((uint64_t)p[i] << (i * 8));
    }
    return packed;
}


// TODOS:
// TODO: Implement a zip zip Tree
// TODO: Implement a priority queue
// TODO: Implement an AST Tree

#endif // CBOX_IMPLEMENTATION