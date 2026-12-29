#ifndef POWER_BRINGUP_H
#define POWER_BRINGUP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    POWER_STATE_BOOT = 0,
    POWER_STATE_SAFE_INIT,
    POWER_STATE_READY,
    POWER_STATE_RUNNING,
    POWER_STATE_FAULT
} PowerBringupState;

typedef enum
{
    POWER_FAULT_NONE = 0,
    POWER_FAULT_DUTY_OUT_OF_RANGE,
    POWER_FAULT_TRIP_NOT_CONFIRMED,  /* OST was forced but never read back set */
    POWER_FAULT_ARM_FAILED,          /* OST could not be released as requested */
    POWER_FAULT_HARDWARE_TRIP,       /* clock fail or CPU halt while RUNNING */
    POWER_FAULT_TRIP_LOST            /* OST found clear while not RUNNING */
} PowerBringupFault;

typedef struct
{
    volatile uint16_t armRequest;
    volatile uint16_t stopRequest;
    volatile uint16_t dutyPermille;
} PowerBringupCommand;

typedef struct
{
    volatile PowerBringupState state;
    volatile PowerBringupFault fault;
    volatile uint16_t requestedDutyPermille;
    volatile uint16_t appliedDutyPermille;
    volatile uint16_t tbprd;
    volatile uint16_t cmpa;
    volatile uint16_t deadbandCount;
    volatile uint16_t tripStatus;
    volatile uint16_t tripSource;     /* EPWM_TZ_OST_FLAG_OSTx, kept with the fault */
    volatile uint16_t bufferEnableLevel;
} PowerBringupDiag;

extern volatile PowerBringupCommand g_sPowerBringupCommand;
extern volatile PowerBringupDiag g_sPowerBringupDiag;

/*
 * Call immediately after Device_initGPIO() and before Board_init().
 * This establishes the board-level PWM buffer in its documented safe state.
 */
void PowerBringup_InitEarlySafeState(void);

/*
 * Configure EPWM1A/B while the external buffer is disabled and OST is latched.
 * Returns in READY, or in FAULT if OST could not be confirmed; in that case the
 * EPWM pins are not muxed. It does not energize J5. Also starts the watchdog,
 * so PowerBringup_Service() must run at least every 50 ms afterwards.
 */
void PowerBringup_InitPwm(void);

/*
 * Foreground-only command service. Commands are intentionally simple volatile
 * variables so the first bench can drive them from the debugger without
 * granting SCI/host code direct PWM authority.
 *
 * Write the commands while the CPU is running. Halting the CPU in RUNNING trips
 * the outputs and latches POWER_FAULT_HARDWARE_TRIP.
 */
void PowerBringup_Service(void);

/* Force EPWM1A/B low through OST and disable the external PWM buffer. */
void PowerBringup_ForceSafe(PowerBringupFault fault);

#ifdef __cplusplus
}
#endif

#endif
