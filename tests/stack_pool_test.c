#include "korvo_stack_pool.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    _Alignas(NJ_OBJ_ALIGN) static uint8_t memory[2][KORVO_STACK_CAPACITY];
    korvo_stack_slot slots[KORVO_STACK_COUNT] = {0};
    size_t small = KORVO_STACK_BYTES + sizeof(korvo_alloc_header);
    size_t large = KORVO_STACK_REQUEST_MAX;
    assert(!korvo_stack_take(slots, small));
    slots[0].buffer = memory[0];
    assert(!korvo_stack_take(slots, 0));
    assert(!korvo_stack_take(slots, large + 1));
    assert(korvo_stack_take(slots, small) == memory[0]);
    assert(!korvo_stack_take(slots, small));
    slots[1].buffer = memory[1];
    assert(korvo_stack_take(slots, large) == memory[1]);
    assert(!korvo_stack_take(slots, large));
    memset(memory[0], 0xa5, small);
    memset(memory[1], 0x5a, large);
    assert(korvo_stack_release(slots, memory[0], small));
    assert(!korvo_stack_release(slots, memory[0], small));
    assert(korvo_stack_take(slots, large) == memory[0]);
    assert(korvo_stack_release(slots, memory[1], large));
    /* Corruption quarantines only the damaged slot. */
    memory[0][large] ^= 1;
    assert(!korvo_stack_release(slots, memory[0], large));
    assert(korvo_stack_take(slots, small) == memory[1]);
    assert(!korvo_stack_release(slots, memory[1], large));
    assert(!korvo_stack_take(slots, small));
    puts("PASS bounded operand stack slots, fallback, reuse and guards");
    return 0;
}
