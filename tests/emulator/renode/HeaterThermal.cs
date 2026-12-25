// One heater and its thermistor (tests/emulator/models.md). The heater pin's level drives a first-order plant fitted to
// the measured unit (thermal_fit.py), dT/dt = Gain * on - Loss * (T - Ambient), solved exactly between level changes.
// Every TickMilliseconds the thermistor's reading goes into the channel's ADC0 input (adc0 offset 0x100 + 4 * channel,
// gd32f303.repl) as stock klippy's thermistor.py calc_adc gives it: Steinhart-Hart C1-C3, Cardano's root when C3 is not
// 0, R / (R + Pullup), times ADC_MAX 4095. Input 0 is the heater pin, high for on: printer.cfg names the heater pins
// uninverted, and the firmware drives them through BOP and BC (notes/gd32_thermal_io.decode.md). The formula
// follows klippy/extras/thermistor.py, Copyright (C) 2016-2019  Kevin O'Connor <kevin@koconnor.net>. Every 10 s
// of virtual time the model logs the duty it saw, against which klippy's queue_digital_out on_ticks are checked. The
// tick runs inside BaseClockSource.Advance, under the clock source's lock and not always on the CPU's thread; the
// heater pin's edges, on the CPU's thread, take the same lock, so the two never change the plant's fields at once.
using System;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class HeaterThermal : IGPIOReceiver
    {
        public HeaterThermal(IMachine machine)
        {
            this.machine = machine;
            Reset();
            Schedule();
        }

        public double Gain { get; set; }
        public double Loss { get; set; }
        public double Ambient { get; set; } = 25;
        public double C1 { get; set; }
        public double C2 { get; set; }
        public double C3 { get; set; }
        public double Pullup { get; set; } = 4700;
        public ulong Input { get; set; }
        public double Temperature => temperature;

        public void Reset()
        {
            machine.ClockSource.ExecuteInLock(() =>
            {
                started = false;
                on = false;
            });
        }

        public void OnGPIO(int number, bool value)
        {
            machine.ClockSource.ExecuteInLock(() =>
            {
                Advance();
                on = value;
            });
        }

        private void Schedule()
        {
            machine.ScheduleAction(TimeInterval.FromMilliseconds(TickMilliseconds), _ =>
            {
                Advance();
                if(Input != 0)
                {
                    machine.SystemBus.WriteDoubleWord(Input, Counts());
                }
                if(now - windowStart >= WindowSeconds)
                {
                    this.Log(LogLevel.Info, "duty {0:F4} over {1:F1} s, {2:F2} C", onSeconds / (now - windowStart),
                        now - windowStart, temperature);
                    windowStart = now;
                    onSeconds = 0;
                }
                Schedule();
            });
        }

        private void Advance()
        {
            var time = machine.LocalTimeSource.ElapsedVirtualTime.TotalSeconds;
            if(!started)
            {
                temperature = Ambient;
                now = windowStart = time;
                started = true;
            }
            var elapsed = time - now;
            var steady = Ambient + (on ? Gain / Loss : 0);
            temperature = steady + (temperature - steady) * Math.Exp(-Loss * elapsed);
            onSeconds += on ? elapsed : 0;
            now = time;
        }

        private uint Counts()
        {
            var inverse = 1 / (temperature + 273.15);
            double lnR;
            if(C3 != 0)
            {
                var y = (C1 - inverse) / (2 * C3);
                var x = Math.Sqrt(Math.Pow(C2 / (3 * C3), 3) + y * y);
                lnR = Math.Pow(x - y, 1.0 / 3) - Math.Pow(x + y, 1.0 / 3);
            }
            else
            {
                lnR = (inverse - C1) / C2;
            }
            var r = Math.Exp(lnR);
            return (uint)Math.Round(r / (Pullup + r) * 4095);
        }

        private readonly IMachine machine;
        private bool started;
        private bool on;
        private double temperature;
        private double now;
        private double windowStart;
        private double onSeconds;

        private const ulong TickMilliseconds = 50;
        private const double WindowSeconds = 10;
    }
}
