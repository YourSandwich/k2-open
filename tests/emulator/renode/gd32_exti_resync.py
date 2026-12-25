# Renode's STM32F1AFIO keeps each EXTI line's last level and changes it only on edges of the port the line selects. A
# pin already high when the firmware selects its port therefore leaves the line low, and the pin's first falling edge
# raises nothing. On the chip the selection is a multiplexer in front of the EXTI edge detector (*inference*), so the
# line follows the newly selected pin at once. On each write of AFIO_EXTISS0-3 (0x08-0x14, four lines of four bits each)
# this sets every line of that register to the level of the pin it selects, read from that port's input register as the
# firmware would read it. The AFIO resets the lines when it handles the write and Renode has no after-write hook, so the
# set runs 1 us of virtual time after the write (a zero delay would run at once on a paused machine, before the write);
# the firmware enables a line in EXTI only after selecting it. gd32_exti_resync.resc installs it; it runs in Renode's
# IronPython 2.7.
import os
import sys

if __name__ != 'gd32_exti_resync':  # included by a Renode script: load as a module, so the hook can import it
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import gd32_exti_resync

PORTS = 7  # GPIOA-GPIOG at 0x40010800 + 0x400 x port, ISTAT at +0x08


def write(machine, afio, offset, value):
    if not 0x08 <= offset <= 0x14:
        return
    from Antmicro.Renode.Time import TimeInterval
    first = (offset - 0x08) // 4 * 4

    def resync(_):
        for i in range(4):
            port, line = value >> 4 * i & 0xF, first + i
            if port < PORTS:
                level = machine.SystemBus.ReadDoubleWord(0x40010808 + 0x400 * port) >> line & 1
                afio.Connections[line].Set(bool(level))
    machine.ScheduleAction(TimeInterval.FromMicroseconds(1), resync)
