/*
 * Host model of the few driverlib calls that power_bringup.c uses. It models
 * the OST latch, the time-base counter and GPIO99. Not a peripheral simulator.
 */
#ifndef DRIVERLIB_H
#define DRIVERLIB_H

#include <stdbool.h>
#include <stdint.h>

#define EPWM1_BASE 1U
#define EPWM_TZ_FLAG_OST 0x4U
#define EPWM_TZ_SIGNAL_OSHT5 0x1000U
#define EPWM_TZ_SIGNAL_OSHT6 0x2000U
#define EPWM_TZ_OST_FLAG_OST5 0x10U
#define EPWM_TZ_OST_FLAG_OST6 0x20U
#define EPWM_TIME_BASE_STATUS_COUNT_UP 1U

void EPWM_forceTripZoneEvent(uint32_t base, uint16_t event);
void EPWM_clearTripZoneFlag(uint32_t base, uint16_t flags);
void EPWM_clearOneShotTripZoneFlag(uint32_t base, uint16_t flags);
uint16_t EPWM_getTripZoneFlagStatus(uint32_t base);
uint16_t EPWM_getOneShotTripZoneFlagStatus(uint32_t base);
void EPWM_enableTripZoneSignals(uint32_t base, uint16_t signals);
uint16_t EPWM_getTimeBaseCounterValue(uint32_t base);
uint16_t EPWM_getTimeBaseCounterDirection(uint32_t base);
void EPWM_setCounterCompareValue(uint32_t base, int module, uint16_t value);
void GPIO_writePin(uint32_t pin, uint32_t value);
uint32_t GPIO_readPin(uint32_t pin);
void GPIO_setPinConfig(uint32_t config);
void SysCtl_setEPWMClockDivider(int divider);
void SysCtl_enableWatchdog(void);
void SysCtl_serviceWatchdog(void);

enum
{
    EPWM_TZ_FORCE_EVENT_OST,
    EPWM_COUNTER_COMPARE_A,
    GPIO_99_GPIO99,
    GPIO_0_EPWM1A,
    GPIO_1_EPWM1B,
    SYSCTL_EPWMCLK_DIV_1
};

/* Configuration calls with no modeled effect; arguments are not evaluated. */
#define SysCtl_disablePeripheral(...) ((void)0)
#define SysCtl_enablePeripheral(...) ((void)0)
#define SysCtl_setWatchdogMode(...) ((void)0)
#define SysCtl_setWatchdogPredivider(...) ((void)0)
#define SysCtl_setWatchdogPrescaler(...) ((void)0)
#define GPIO_setControllerCore(...) ((void)0)
#define GPIO_setPadConfig(...) ((void)0)
#define GPIO_setDirectionMode(...) ((void)0)
#define EPWM_setClockPrescaler(...) ((void)0)
#define EPWM_setTimeBasePeriod(...) ((void)0)
#define EPWM_setTimeBaseCounter(...) ((void)0)
#define EPWM_setTimeBaseCounterMode(...) ((void)0)
#define EPWM_setCounterCompareShadowLoadMode(...) ((void)0)
#define EPWM_setActionQualifierAction(...) ((void)0)
#define EPWM_setRisingEdgeDeadBandDelayInput(...) ((void)0)
#define EPWM_setFallingEdgeDeadBandDelayInput(...) ((void)0)
#define EPWM_setDeadBandDelayMode(...) ((void)0)
#define EPWM_setDeadBandDelayPolarity(...) ((void)0)
#define EPWM_setDeadBandCounterClock(...) ((void)0)
#define EPWM_setRisingEdgeDelayCount(...) ((void)0)
#define EPWM_setFallingEdgeDelayCount(...) ((void)0)
#define EPWM_setTripZoneAction(...) ((void)0)

#endif
