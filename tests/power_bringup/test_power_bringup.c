#include "driverlib.h"
#include "power_bringup.h"

#include <stdio.h>
#include <stdlib.h>

#define PERIOD 5000U
#define CHECK(x) \
    do { if(!(x)) { printf("FAIL %s:%d: %s\n", __func__, __LINE__, #x); exit(1); } } while(0)

static struct
{
    bool ost;
    bool forceBroken;      /* TZFRC has no effect */
    bool clearBroken;      /* TZCLR has no effect */
    bool counterStuck;
    unsigned flagLag;      /* reads that still return the old OST value */
    bool laggedValue;
    unsigned flagLagSetting;
    uint32_t pin99;
    uint32_t phase;        /* 0 .. 2*PERIOD-1 */
    uint32_t releasePhase;
    uint32_t pinAtRelease;
    uint16_t cmpa;
    uint16_t signals;
    uint16_t sources;
    bool pwmMuxed;
    bool divSet;
    bool watchdogOn;
    unsigned watchdogKicks;
} hw;

static void setOst(bool value)
{
    if(hw.ost != value)
    {
        hw.laggedValue = hw.ost;
        hw.flagLag = hw.flagLagSetting;
        hw.ost = value;
    }
}

void EPWM_forceTripZoneEvent(uint32_t b, uint16_t e)
{
    (void)b; (void)e;
    if(!hw.forceBroken) { setOst(true); }
}
void EPWM_clearTripZoneFlag(uint32_t b, uint16_t f)
{
    (void)b;
    if(((f & EPWM_TZ_FLAG_OST) != 0U) && !hw.clearBroken)
    {
        hw.releasePhase = hw.phase;
        hw.pinAtRelease = hw.pin99;
        setOst(false);
    }
}
void EPWM_clearOneShotTripZoneFlag(uint32_t b, uint16_t f)
{
    (void)b;
    hw.sources &= (uint16_t)~f;
}
uint16_t EPWM_getTripZoneFlagStatus(uint32_t b)
{
    bool v = hw.ost;
    (void)b;
    if(hw.flagLag != 0U) { hw.flagLag--; v = hw.laggedValue; }
    return v ? EPWM_TZ_FLAG_OST : 0U;
}
uint16_t EPWM_getOneShotTripZoneFlagStatus(uint32_t b) { (void)b; return hw.sources; }
void EPWM_enableTripZoneSignals(uint32_t b, uint16_t s) { (void)b; hw.signals |= s; }
uint16_t EPWM_getTimeBaseCounterDirection(uint32_t b)
{
    (void)b;
    if(!hw.counterStuck) { hw.phase = (hw.phase + 7U) % (2U * PERIOD); }
    return (hw.phase < PERIOD) ? EPWM_TIME_BASE_STATUS_COUNT_UP : 0U;
}
uint16_t EPWM_getTimeBaseCounterValue(uint32_t b)
{
    (void)b;
    return (uint16_t)((hw.phase < PERIOD) ? hw.phase : (2U * PERIOD - hw.phase));
}
void EPWM_setCounterCompareValue(uint32_t b, int m, uint16_t v) { (void)b; (void)m; hw.cmpa = v; }
void GPIO_writePin(uint32_t p, uint32_t v) { CHECK(p == 99U); hw.pin99 = v; }
uint32_t GPIO_readPin(uint32_t p) { CHECK(p == 99U); return hw.pin99; }
void GPIO_setPinConfig(uint32_t c)
{
    if((c == GPIO_0_EPWM1A) || (c == GPIO_1_EPWM1B)) { CHECK(hw.ost); hw.pwmMuxed = true; }
}
void SysCtl_setEPWMClockDivider(int d) { hw.divSet = (d == SYSCTL_EPWMCLK_DIV_1); }
void SysCtl_enableWatchdog(void) { hw.watchdogOn = true; }
void SysCtl_serviceWatchdog(void) { hw.watchdogKicks++; }

/* What the hardware does when an enabled one-shot source fires. */
static void hardwareTrip(uint16_t signal, uint16_t flag)
{
    if((hw.signals & signal) != 0U) { hw.sources |= flag; setOst(true); }
}

static void checkSafe(PowerBringupState state, PowerBringupFault fault)
{
    CHECK(hw.ost);
    CHECK(hw.pin99 == 1U);
    CHECK(g_sPowerBringupDiag.state == state);
    CHECK(g_sPowerBringupDiag.fault == fault);
}

static void boot(void)
{
    hw.ost = false; hw.forceBroken = false; hw.clearBroken = false;
    hw.counterStuck = false; hw.flagLag = 0U; hw.flagLagSetting = 5U;
    hw.pin99 = 0U; hw.phase = 3000U; hw.signals = 0U; hw.sources = 0U;
    hw.pwmMuxed = false; hw.divSet = false; hw.watchdogOn = false;
    hw.watchdogKicks = 0U;
    g_sPowerBringupCommand.armRequest = 0U;
    g_sPowerBringupCommand.stopRequest = 0U;
    g_sPowerBringupCommand.dutyPermille = 100U;
    g_sPowerBringupDiag.state = POWER_STATE_BOOT;
    g_sPowerBringupDiag.tripSource = 0U;
    PowerBringup_InitEarlySafeState();
    CHECK(hw.pin99 == 1U);
}

static void bootReady(void)
{
    boot();
    PowerBringup_InitPwm();
    checkSafe(POWER_STATE_READY, POWER_FAULT_NONE);
}

static void arm(void)
{
    g_sPowerBringupCommand.armRequest = 1U;
    PowerBringup_Service();
}

static void bootRunning(void)
{
    bootReady();
    arm();
    CHECK(g_sPowerBringupDiag.state == POWER_STATE_RUNNING);
    CHECK(!hw.ost && (hw.pin99 == 0U));
}

static void testInit(void)
{
    bootReady();
    CHECK(hw.pwmMuxed && hw.divSet && hw.watchdogOn);
    CHECK(hw.cmpa == 4500U);
    CHECK(g_sPowerBringupDiag.tbprd == 5000U);
    CHECK(g_sPowerBringupDiag.deadbandCount == 100U);
    PowerBringup_Service();
    checkSafe(POWER_STATE_READY, POWER_FAULT_NONE);
}

static void testInitWithoutTripIsFault(void)
{
    boot();
    hw.forceBroken = true;
    PowerBringup_InitPwm();
    CHECK(g_sPowerBringupDiag.state == POWER_STATE_FAULT);
    CHECK(g_sPowerBringupDiag.fault == POWER_FAULT_TRIP_NOT_CONFIRMED);
    CHECK(!hw.pwmMuxed && (hw.pin99 == 1U));
    arm();
    CHECK(g_sPowerBringupDiag.state == POWER_STATE_FAULT);
    CHECK(hw.pin99 == 1U);
}

static void testArmReleasesInWindow(void)
{
    uint32_t start;

    for(start = 0U; start < 2U * PERIOD; start += 13U)
    {
        bootReady();
        hw.phase = start;
        arm();
        CHECK(g_sPowerBringupDiag.state == POWER_STATE_RUNNING);
        CHECK(hw.releasePhase < 250U);
        CHECK(hw.pinAtRelease == 0U);
        CHECK(g_sPowerBringupDiag.bufferEnableLevel == 0U);
        CHECK(g_sPowerBringupDiag.tripStatus == 0U);
    }
}

static void testArmFailureIsSafe(void)
{
    bootReady();
    hw.clearBroken = true;
    arm();
    checkSafe(POWER_STATE_FAULT, POWER_FAULT_ARM_FAILED);

    bootReady();
    hw.counterStuck = true;
    arm();
    checkSafe(POWER_STATE_FAULT, POWER_FAULT_ARM_FAILED);

    /* The clear works but its read-back never does: must be tripped again. */
    bootReady();
    hw.flagLagSetting = 100U;
    arm();
    checkSafe(POWER_STATE_FAULT, POWER_FAULT_ARM_FAILED);
}

static void testHaltAndClockFailTrip(void)
{
    bootRunning();
    hw.flagLagSetting = 0U;
    hardwareTrip(EPWM_TZ_SIGNAL_OSHT6, EPWM_TZ_OST_FLAG_OST6);
    CHECK(hw.ost);
    PowerBringup_Service();
    checkSafe(POWER_STATE_FAULT, POWER_FAULT_HARDWARE_TRIP);
    CHECK(g_sPowerBringupDiag.tripSource == EPWM_TZ_OST_FLAG_OST6);
    arm();
    checkSafe(POWER_STATE_FAULT, POWER_FAULT_HARDWARE_TRIP);

    bootRunning();
    hw.flagLagSetting = 0U;
    hardwareTrip(EPWM_TZ_SIGNAL_OSHT5, EPWM_TZ_OST_FLAG_OST5);
    PowerBringup_Service();
    checkSafe(POWER_STATE_FAULT, POWER_FAULT_HARDWARE_TRIP);
    CHECK(g_sPowerBringupDiag.tripSource == EPWM_TZ_OST_FLAG_OST5);

    /* A halt before ARM does not block a later ARM. */
    bootReady();
    hardwareTrip(EPWM_TZ_SIGNAL_OSHT6, EPWM_TZ_OST_FLAG_OST6);
    PowerBringup_Service();
    checkSafe(POWER_STATE_READY, POWER_FAULT_NONE);
    arm();
    CHECK(g_sPowerBringupDiag.state == POWER_STATE_RUNNING);
    CHECK(hw.sources == 0U);
}

static void testLostTripInReady(void)
{
    bootReady();
    hw.flagLagSetting = 0U;
    hw.ost = false;
    arm();
    checkSafe(POWER_STATE_FAULT, POWER_FAULT_TRIP_LOST);
}

static void testStop(void)
{
    bootRunning();
    g_sPowerBringupCommand.stopRequest = 1U;
    arm();
    checkSafe(POWER_STATE_READY, POWER_FAULT_NONE);
    PowerBringup_Service();
    checkSafe(POWER_STATE_READY, POWER_FAULT_NONE);
    arm();
    CHECK(g_sPowerBringupDiag.state == POWER_STATE_RUNNING);

    hw.forceBroken = true;
    g_sPowerBringupCommand.stopRequest = 1U;
    PowerBringup_Service();
    CHECK(g_sPowerBringupDiag.state == POWER_STATE_FAULT);
    CHECK(g_sPowerBringupDiag.fault == POWER_FAULT_TRIP_NOT_CONFIRMED);
    CHECK(hw.pin99 == 1U);
}

static void testDutyLimitsAndLatch(void)
{
    static const uint16_t good[][2] =
        { { 50U, 4750U }, { 250U, 3750U }, { 500U, 2500U }, { 900U, 500U } };
    static const uint16_t bad[] = { 0U, 49U, 901U, 1000U, 65535U };
    unsigned i;

    bootRunning();
    for(i = 0U; i < 4U; i++)
    {
        g_sPowerBringupCommand.dutyPermille = good[i][0];
        PowerBringup_Service();
        CHECK(hw.cmpa == good[i][1]);
        CHECK(g_sPowerBringupDiag.state == POWER_STATE_RUNNING);
    }
    for(i = 0U; i < 5U; i++)
    {
        bootRunning();
        g_sPowerBringupCommand.dutyPermille = bad[i];
        PowerBringup_Service();
        checkSafe(POWER_STATE_FAULT, POWER_FAULT_DUTY_OUT_OF_RANGE);
        CHECK(hw.cmpa == 4500U);

        g_sPowerBringupCommand.stopRequest = 1U;
        g_sPowerBringupCommand.dutyPermille = 100U;
        PowerBringup_Service();
        arm();
        checkSafe(POWER_STATE_FAULT, POWER_FAULT_DUTY_OUT_OF_RANGE);

        PowerBringup_ForceSafe(POWER_FAULT_ARM_FAILED);
        checkSafe(POWER_STATE_FAULT, POWER_FAULT_DUTY_OUT_OF_RANGE);
    }
}

static void testWatchdogServicedInEveryState(void)
{
    unsigned before;

    bootRunning();
    before = hw.watchdogKicks;
    PowerBringup_Service();
    CHECK(hw.watchdogKicks == before + 1U);
    g_sPowerBringupCommand.dutyPermille = 0U;
    PowerBringup_Service();
    PowerBringup_Service();
    CHECK(g_sPowerBringupDiag.state == POWER_STATE_FAULT);
    CHECK(hw.watchdogKicks == before + 3U);
}

int main(void)
{
    testInit();
    testInitWithoutTripIsFault();
    testArmReleasesInWindow();
    testArmFailureIsSafe();
    testHaltAndClockFailTrip();
    testLostTripInReady();
    testStop();
    testDutyLimitsAndLatch();
    testWatchdogServicedInEveryState();
    puts("PASS: power bring-up state machine (host model)");
    return 0;
}
