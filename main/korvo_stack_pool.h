#pragma once

#include "nj2me/nj_types.h"
#include <string.h>

/* Only the VM's stack size class may borrow these two internal buffers.
 * The launcher owns allocation and release. Render workers never enter
 * the VM allocator. Each request includes the port allocation header. */
typedef struct { uint32_t bytes, internal, reserved[2]; } korvo_alloc_header;
_Static_assert(sizeof(korvo_alloc_header) == NJ_OBJ_ALIGN, "VM allocation header alignment");

enum { KORVO_STACK_COUNT = 2 };
#define KORVO_STACK_GUARD UINT32_C(0x74534a4e)
#define KORVO_STACK_BYTES ((size_t)NJ_MAX_STACK_SLOTS * sizeof(nj_value))
#define KORVO_STACK_LIMIT (KORVO_STACK_BYTES + 4u * NJ_OBJ_ALIGN)

#define KORVO_STACK_REQUEST_MAX (((KORVO_STACK_LIMIT + 15u) & ~(size_t)15u) + sizeof(korvo_alloc_header))
#define KORVO_STACK_CAPACITY (KORVO_STACK_REQUEST_MAX + NJ_OBJ_ALIGN)

typedef struct {
    uint8_t *buffer;
    size_t live;
    bool damaged;
} korvo_stack_slot;

static inline void *korvo_stack_take(korvo_stack_slot slots[], size_t bytes)
{
    const uint32_t guard = KORVO_STACK_GUARD;
    if (!bytes || bytes > KORVO_STACK_REQUEST_MAX) return NULL;
    for (unsigned i = 0; i < KORVO_STACK_COUNT; ++i) {
        korvo_stack_slot *slot = &slots[i];
        if (!slot->buffer || slot->live || slot->damaged) continue;
        slot->live = bytes;
        memcpy(slot->buffer + bytes, &guard, sizeof(guard));
        return slot->buffer;
    }
    return NULL;
}

static inline bool korvo_stack_release(korvo_stack_slot slots[], void *p, size_t bytes)
{
    for (unsigned i = 0; i < KORVO_STACK_COUNT; ++i) {
        korvo_stack_slot *slot = &slots[i];
        if (slot->buffer != p || !slot->live) continue;
        uint32_t guard;
        memcpy(&guard, slot->buffer + slot->live, sizeof(guard));
        slot->damaged = guard != KORVO_STACK_GUARD || slot->live != bytes;
        slot->live = 0;
        return !slot->damaged;
    }
    return false;
}
