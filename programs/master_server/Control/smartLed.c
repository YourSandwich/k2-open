/* The light inside the printer. In smart mode it goes on when the printer works or has a fault, and off after 20
 * minutes without either. Names are ours where no log text gives them (stock is stripped). GPLv3. */
#include "smartLed.h"

#include <string.h>
#include <sys/sysinfo.h>

#include "SaveFile.h"
#include "SystemServer.pb-c.h"
#include "logc.h"

static struct {
    bool smart;
    bool state;
    int deviceState;
    char errorState;
    unsigned long long lastUse; /* seconds since the start */
} led;

static unsigned long long GetUptime(void)
{
    struct sysinfo info;
    if (sysinfo(&info) != 0) {
        return 0;
    }
    return info.uptime;
}

static void SetLightState(bool state)
{
    logcImpl(1, "Control/smartLed.c:28", "smartLed set light state = %d:%d", led.state, state);
    if (state == led.state) {
        return;
    }
    led.state = state;
    SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
    config.has_light_sw = 1;
    config.light_sw = state;
    __attribute__((unused)) int result = SaveFileUpdateSystemConfig(&config);
}

void SmartLedInit(bool smart, bool state)
{
    logcImpl(1, "Control/smartLed.c:40", "smartLed init, smart = %d, state = %d", smart, state);
    led.smart = smart;
    led.state = state;
    led.lastUse = GetUptime();
}

/* 0xe124c */
void SmartLedSwitch(bool on)
{
    logcImpl(1, "Control/smartLed.c:48", "smartLed switch, on = %d", on);
    led.smart = on;
}

void SmartLedSetDeviceState(int state)
{
    logcImpl(1, "Control/smartLed.c:55", "smartLed set device state = %d", state);
    led.deviceState = state;
    if (!led.smart) {
        return;
    }
    if (led.deviceState != 0) {
        SetLightState(true);
    }
    led.lastUse = GetUptime();
}

void SmartLedSetErrorState(char state)
{
    logcImpl(1, "Control/smartLed.c:66", "smartLed set error state = %d", state);
    if (state == led.errorState) {
        return;
    }
    led.errorState = state;
    if (!led.smart) {
        return;
    }
    if (state != 0) {
        SetLightState(true);
    }
    led.lastUse = GetUptime();
}

void SmartLedCheck(void)
{
    if (!led.smart) {
        return;
    }
    if (led.deviceState != 0) {
        return;
    }
    if (led.errorState != 0) {
        return;
    }
    if (!led.state) {
        return;
    }
    if (GetUptime() - led.lastUse < 20 * 60) {
        return;
    }
    logcImpl(1, "Control/smartLed.c:85", "smartLed check, set light state = false");
    SetLightState(false);
}

/* 0xe14c0 */
void SmartLedUserSetLightState(bool state)
{
    logcImpl(1, "Control/smartLed.c:91", "smartLed user set light state = %d", state);
    led.state = state;
    if (state) {
        led.lastUse = GetUptime();
    }
}
