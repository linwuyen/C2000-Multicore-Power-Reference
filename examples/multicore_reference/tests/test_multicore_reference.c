#include "multicore_reference.h"

#include <assert.h>
#include <stdio.h>

static void testValidReferenceAndSafeZero(void)
{
    MulticoreCpu1State cpu1;
    MulticoreCpu2State cpu2;
    MulticoreFrame frame;

    MulticoreCpu1_init(&cpu1, 100U);
    MulticoreCpu2_init(&cpu2);
    assert(cpu2.safe_zero_active);

    frame = MulticoreCpu1_buildFrame(
        &cpu1,
        MULTICORE_COMMAND_SET_REFERENCE,
        12345,
        0x0001U);
    assert(frame.sequence == 100U);
    assert(MulticoreCpu2_consumeFrame(&cpu2, &frame) == MULTICORE_ACCEPTED);
    assert(!cpu2.safe_zero_active);
    assert(cpu2.applied_reference_q15 == 12345);

    frame = MulticoreCpu1_buildFrame(
        &cpu1,
        MULTICORE_COMMAND_SAFE_ZERO,
        22222,
        0U);
    assert(frame.reference_q15 == MULTICORE_SAFE_ZERO_Q15);
    assert(MulticoreCpu2_consumeFrame(&cpu2, &frame) == MULTICORE_ACCEPTED);
    assert(cpu2.safe_zero_active);
    assert(cpu2.applied_reference_q15 == MULTICORE_SAFE_ZERO_Q15);
    assert(cpu2.accepted_count == 2U);
}

static void testCorruptionFailsSafe(void)
{
    MulticoreCpu1State cpu1;
    MulticoreCpu2State cpu2;
    MulticoreFrame frame;

    MulticoreCpu1_init(&cpu1, 1U);
    MulticoreCpu2_init(&cpu2);
    frame = MulticoreCpu1_buildFrame(
        &cpu1,
        MULTICORE_COMMAND_SET_REFERENCE,
        16000,
        0U);
    frame.reference_q15++;

    assert(
        MulticoreCpu2_consumeFrame(&cpu2, &frame) ==
        MULTICORE_REJECT_BAD_CHECKSUM);
    assert(cpu2.safe_zero_active);
    assert(cpu2.applied_reference_q15 == MULTICORE_SAFE_ZERO_Q15);
    assert(cpu2.rejected_count == 1U);
}

static void testStaleSequenceFailsSafe(void)
{
    MulticoreCpu1State cpu1;
    MulticoreCpu2State cpu2;
    MulticoreFrame first;
    MulticoreFrame second;

    MulticoreCpu1_init(&cpu1, 50U);
    MulticoreCpu2_init(&cpu2);
    first = MulticoreCpu1_buildFrame(
        &cpu1,
        MULTICORE_COMMAND_SET_REFERENCE,
        1000,
        0U);
    second = MulticoreCpu1_buildFrame(
        &cpu1,
        MULTICORE_COMMAND_SET_REFERENCE,
        2000,
        0U);

    assert(MulticoreCpu2_consumeFrame(&cpu2, &second) == MULTICORE_ACCEPTED);
    assert(
        MulticoreCpu2_consumeFrame(&cpu2, &first) ==
        MULTICORE_REJECT_STALE_SEQUENCE);
    assert(cpu2.safe_zero_active);
    assert(cpu2.applied_reference_q15 == MULTICORE_SAFE_ZERO_Q15);
}

static void testBadCommandFailsSafe(void)
{
    MulticoreCpu1State cpu1;
    MulticoreCpu2State cpu2;
    MulticoreFrame frame;

    MulticoreCpu1_init(&cpu1, 7U);
    MulticoreCpu2_init(&cpu2);
    frame = MulticoreCpu1_buildFrame(
        &cpu1,
        MULTICORE_COMMAND_SET_REFERENCE,
        123,
        0U);
    frame.command = 99U;
    frame.checksum = MulticoreFrame_checksum(&frame);

    assert(
        MulticoreCpu2_consumeFrame(&cpu2, &frame) ==
        MULTICORE_REJECT_BAD_COMMAND);
    assert(cpu2.safe_zero_active);
}

static MulticoreConsumeResult sendReference(
    MulticoreCpu1State *cpu1,
    MulticoreCpu2State *cpu2)
{
    MulticoreFrame frame = MulticoreCpu1_buildFrame(
        cpu1,
        MULTICORE_COMMAND_SET_REFERENCE,
        1000,
        0U);
    return MulticoreCpu2_consumeFrame(cpu2, &frame);
}

static void testSequenceWrapIsAccepted(void)
{
    MulticoreCpu1State cpu1;
    MulticoreCpu2State cpu2;
    MulticoreFrame beforeWrap;
    MulticoreFrame afterWrap;

    MulticoreCpu1_init(&cpu1, UINT32_MAX);
    MulticoreCpu2_init(&cpu2);
    beforeWrap = MulticoreCpu1_buildFrame(
        &cpu1, MULTICORE_COMMAND_SET_REFERENCE, 1000, 0U);
    afterWrap = MulticoreCpu1_buildFrame(
        &cpu1, MULTICORE_COMMAND_SET_REFERENCE, 2000, 0U);
    assert(beforeWrap.sequence == UINT32_MAX);
    assert(afterWrap.sequence == 0U);

    assert(MulticoreCpu2_consumeFrame(&cpu2, &beforeWrap) == MULTICORE_ACCEPTED);
    assert(MulticoreCpu2_consumeFrame(&cpu2, &afterWrap) == MULTICORE_ACCEPTED);
    assert(!cpu2.safe_zero_active);
    assert(cpu2.applied_reference_q15 == 2000);

    /* Replays across the wrap are still stale and still force safe zero. */
    assert(
        MulticoreCpu2_consumeFrame(&cpu2, &beforeWrap) ==
        MULTICORE_REJECT_STALE_SEQUENCE);
    assert(cpu2.safe_zero_active);
    assert(cpu2.applied_reference_q15 == MULTICORE_SAFE_ZERO_Q15);
    assert(
        MulticoreCpu2_consumeFrame(&cpu2, &afterWrap) ==
        MULTICORE_REJECT_STALE_SEQUENCE);

    /* A rejected frame does not block the next fresh one. */
    assert(sendReference(&cpu1, &cpu2) == MULTICORE_ACCEPTED);
}

static void testSequenceHalfRangeBoundary(void)
{
    MulticoreCpu1State cpu1;
    MulticoreCpu2State cpu2;

    MulticoreCpu1_init(&cpu1, 10U);
    MulticoreCpu2_init(&cpu2);
    assert(sendReference(&cpu1, &cpu2) == MULTICORE_ACCEPTED);
    MulticoreCpu1_init(&cpu1, 10U + 0x80000000UL);
    assert(sendReference(&cpu1, &cpu2) == MULTICORE_REJECT_STALE_SEQUENCE);
    MulticoreCpu1_init(&cpu1, 10U + 0x7FFFFFFFUL);
    assert(sendReference(&cpu1, &cpu2) == MULTICORE_ACCEPTED);
}

static void testProducerRestartNeedsConsumerInit(void)
{
    MulticoreCpu1State cpu1;
    MulticoreCpu2State cpu2;

    MulticoreCpu1_init(&cpu1, 1000U);
    MulticoreCpu2_init(&cpu2);
    assert(sendReference(&cpu1, &cpu2) == MULTICORE_ACCEPTED);

    MulticoreCpu1_init(&cpu1, 0U);
    assert(sendReference(&cpu1, &cpu2) == MULTICORE_REJECT_STALE_SEQUENCE);
    assert(cpu2.safe_zero_active);

    MulticoreCpu2_init(&cpu2);
    assert(cpu2.safe_zero_active);
    assert(sendReference(&cpu1, &cpu2) == MULTICORE_ACCEPTED);
}

static void testMissingCommandTimesOut(void)
{
    MulticoreCpu1State cpu1;
    MulticoreCpu2State cpu2;

    MulticoreCpu1_init(&cpu1, 1U);
    MulticoreCpu2_init(&cpu2);
    assert(!MulticoreCpu2_tick(NULL, 3U));

    /* Already at safe zero: nothing to time out. */
    assert(!MulticoreCpu2_tick(&cpu2, 1U));
    assert(cpu2.timeout_count == 0U);

    assert(sendReference(&cpu1, &cpu2) == MULTICORE_ACCEPTED);
    assert(!MulticoreCpu2_tick(&cpu2, 3U));
    assert(!MulticoreCpu2_tick(&cpu2, 3U));

    /* A fresh frame restarts the count. */
    assert(sendReference(&cpu1, &cpu2) == MULTICORE_ACCEPTED);
    assert(!MulticoreCpu2_tick(&cpu2, 3U));
    assert(!MulticoreCpu2_tick(&cpu2, 3U));
    assert(cpu2.applied_reference_q15 == 1000);
    assert(MulticoreCpu2_tick(&cpu2, 3U));
    assert(cpu2.safe_zero_active);
    assert(cpu2.applied_reference_q15 == MULTICORE_SAFE_ZERO_Q15);

    /* Reported once, then the next fresh frame is applied again. */
    assert(!MulticoreCpu2_tick(&cpu2, 3U));
    assert(cpu2.timeout_count == 1U);
    assert(sendReference(&cpu1, &cpu2) == MULTICORE_ACCEPTED);
    assert(cpu2.applied_reference_q15 == 1000);

    /* A zero timeout fails safe instead of disabling the check. */
    assert(MulticoreCpu2_tick(&cpu2, 0U));
    assert(cpu2.safe_zero_active);
}

static void testReplayDoesNotKeepOutputAlive(void)
{
    MulticoreCpu1State cpu1;
    MulticoreCpu2State cpu2;
    MulticoreFrame frame;

    MulticoreCpu1_init(&cpu1, 1U);
    MulticoreCpu2_init(&cpu2);
    frame = MulticoreCpu1_buildFrame(
        &cpu1, MULTICORE_COMMAND_SET_REFERENCE, 1000, 0U);
    assert(MulticoreCpu2_consumeFrame(&cpu2, &frame) == MULTICORE_ACCEPTED);
    assert(MulticoreCpu2_tick(&cpu2, 1U));
    assert(
        MulticoreCpu2_consumeFrame(&cpu2, &frame) ==
        MULTICORE_REJECT_STALE_SEQUENCE);
    assert(cpu2.safe_zero_active);
    assert(cpu2.applied_reference_q15 == MULTICORE_SAFE_ZERO_Q15);
}

int main(void)
{
    testValidReferenceAndSafeZero();
    testCorruptionFailsSafe();
    testStaleSequenceFailsSafe();
    testBadCommandFailsSafe();
    testSequenceWrapIsAccepted();
    testSequenceHalfRangeBoundary();
    testProducerRestartNeedsConsumerInit();
    testMissingCommandTimesOut();
    testReplayDoesNotKeepOutputAlive();
    puts("PASS: public multicore reference");
    return 0;
}
