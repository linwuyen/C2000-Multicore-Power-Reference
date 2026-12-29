#include "multicore_reference.h"

#include <string.h>

void MulticoreCpu2_init(MulticoreCpu2State *state)
{
    if (state == NULL)
    {
        return;
    }

    (void)memset(state, 0, sizeof(*state));
    state->safe_zero_active = true;
    state->applied_reference_q15 = MULTICORE_SAFE_ZERO_Q15;
}

static MulticoreConsumeResult reject(
    MulticoreCpu2State *state,
    MulticoreConsumeResult result)
{
    state->rejected_count++;
    state->safe_zero_active = true;
    state->applied_reference_q15 = MULTICORE_SAFE_ZERO_Q15;
    return result;
}

/*
 * Serial-number comparison: the uint32_t sequence wraps from its maximum to 0,
 * so "newer" means ahead by 1 .. 0x7FFFFFFF modulo 2^32.
 */
static bool isNewerSequence(uint32_t sequence, uint32_t last_sequence)
{
    uint32_t ahead = (uint32_t)(sequence - last_sequence);

    return (ahead != 0UL) && (ahead < 0x80000000UL);
}

MulticoreConsumeResult MulticoreCpu2_consumeFrame(
    MulticoreCpu2State *state,
    const MulticoreFrame *frame)
{
    if ((state == NULL) || (frame == NULL))
    {
        return MULTICORE_REJECT_BAD_MAGIC;
    }
    if (frame->magic != MULTICORE_FRAME_MAGIC)
    {
        return reject(state, MULTICORE_REJECT_BAD_MAGIC);
    }
    if (frame->checksum != MulticoreFrame_checksum(frame))
    {
        return reject(state, MULTICORE_REJECT_BAD_CHECKSUM);
    }
    if (state->has_sequence && !isNewerSequence(frame->sequence, state->last_sequence))
    {
        return reject(state, MULTICORE_REJECT_STALE_SEQUENCE);
    }
    if ((frame->command != (uint16_t)MULTICORE_COMMAND_SAFE_ZERO) &&
        (frame->command != (uint16_t)MULTICORE_COMMAND_SET_REFERENCE))
    {
        return reject(state, MULTICORE_REJECT_BAD_COMMAND);
    }

    state->last_sequence = frame->sequence;
    state->has_sequence = true;
    state->accepted_count++;
    state->ticks_since_accepted = 0UL;

    if (frame->command == (uint16_t)MULTICORE_COMMAND_SAFE_ZERO)
    {
        state->safe_zero_active = true;
        state->applied_reference_q15 = MULTICORE_SAFE_ZERO_Q15;
    }
    else
    {
        state->safe_zero_active = false;
        state->applied_reference_q15 = frame->reference_q15;
    }

    return MULTICORE_ACCEPTED;
}

bool MulticoreCpu2_tick(MulticoreCpu2State *state, uint32_t timeout_ticks)
{
    if ((state == NULL) || state->safe_zero_active)
    {
        return false;
    }

    state->ticks_since_accepted++;
    if (state->ticks_since_accepted < timeout_ticks)
    {
        return false;
    }

    state->timeout_count++;
    state->safe_zero_active = true;
    state->applied_reference_q15 = MULTICORE_SAFE_ZERO_Q15;
    return true;
}
