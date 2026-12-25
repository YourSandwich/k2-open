// The strain gauge's converter, a Chipsea CS1237 (user manual Rev 1.1), as Creality's nozzle firmware reads it: SCLK on
// PB13, DRDY/DOUT on PB14 (notes/prtouch_mcu_firmware.md). Rates, delays, clocks and settings follow the manual,
// sections 2.5 to 2.6.8.
// Where the manual is silent: input bits are taken at the falling edge, clocks outside a transaction are ignored, and
// the next conversion ends a transaction that still runs. Power-down is found at the falling edge, nobody reads DOUT
// before it.
// The measured value is made up: Baseline, plus Noise (xorshift32 from Seed), plus CountsPerStep for each Z step the
// nozzle has gone below ContactSteps, plus Load, which another model writes (CoreXYPlant.cs: the nozzle on the wiper).
// Inputs: 0 SCLK, 1 the PB14 line, 2 and 3 step and direction of the main board's stepper_z (mcu_pair.resc).
// Conversions may run on another machine's thread, so SCLK takes the clock source's lock as well. Inputs 1 to 3 stay
// outside it.
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Time;
using Antmicro.Renode.Utilities;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class CS1237 : IGPIOReceiver, System.IDisposable
    {
        public CS1237(IMachine machine)
        {
            this.machine = machine;
            DOUT = new GPIO();
            Reset();
        }

        public GPIO DOUT { get; }
        public int Baseline { get; set; }
        public int Noise { get; set; }
        public long ContactSteps { get; set; }
        public int CountsPerStep { get; set; }
        public int Load { get; set; }
        // one Info line per conversion, its count, virtual time and signed sample (what a reader sign-extends), and
        // one per transaction when it ends (Ended)
        public bool LogConversions { get; set; }
        public uint Seed
        {
            get => seed;
            set => seed = draw = value;
        }

        // the machine is disposed at the end of a run: the counts are a diagnostic of the SCLK callback rate
        public void Dispose()
        {
            this.Log(LogLevel.Info, "{0} conversions, {1} read, {2} transactions cut short by the next; "
                + "{3} SCLK callbacks; stepper_z at {4} steps", conversions, reads, cut, callbacks, zSteps);
        }

        public void Reset()
        {
            InLock(() =>
            {
                config = 0x0C;
                written = false;
                rose = TimeInterval.Empty;
                clock = Idle;
                callbacks = conversions = reads = cut = 0;
                zSteps = 0;
                draw = seed;
                Drive(true);
                return Settle(PowerUpSettling);
            });
        }

        public void OnGPIO(int number, bool value)
        {
            if(number == 1)
            {
                line = value;
                return;
            }
            if(number == 2)
            {
                if(value)
                {
                    zSteps += zUp ? 1 : -1;
                }
                return;
            }
            if(number == 3)
            {
                zUp = value;
                return;
            }
            InLock(() => Clock(value));
        }

        // runs body under the clock source's lock, then schedules the conversion it returns the time to (0: none),
        // since ScheduleAction syncs the CPU's time before it takes that lock itself
        private void InLock(System.Func<ulong> body)
        {
            ulong untilReady = 0, generation = 0;
            machine.ClockSource.ExecuteInLock(() =>
            {
                untilReady = body();
                generation = conversionGeneration;
            });
            if(untilReady != 0)
            {
                Schedule(untilReady, generation);
            }
        }

        private ulong Clock(bool value)
        {
            callbacks++;
            var now = TimeDomainsManager.Instance.GetEffectiveVirtualTimeStamp().TimeElapsed;
            if(value)
            {
                rose = now;
                if(clock != Idle)
                {
                    return Rise(++clock);
                }
            }
            else if(now.Ticks - rose.Ticks > PowerDownNanoseconds)
            {
                Ended();
                clock = Idle;
                return Settle(PowerUpSettling);
            }
            else if(clock >= 30 && clock <= 36)
            {
                command = (command << 1 | (line ? 1 : 0)) & 0x7F;
            }
            else if(clock >= 38 && clock <= 45 && command == WriteCommand)
            {
                data = data << 1 | (line ? 1 : 0);
            }
            return 0;
        }

        private ulong Rise(int n)
        {
            if(n == 1)
            {
                reads++;
                started = rose;
            }
            if(n <= 24)
            {
                Drive((sample >> (24 - n) & 1) != 0);
            }
            else if(n == 25)
            {
                Drive(written);
            }
            else if(n == 26)
            {
                Drive(false);
            }
            else if(n == 27)
            {
                Drive(true);
            }
            else if(n >= 38 && n <= 45 && command == ReadCommand)
            {
                Drive((config >> (45 - n) & 1) != 0);
            }
            else if(n == 46)
            {
                Drive(true);
                Ended();
                clock = Idle;
                if(command == WriteCommand)
                {
                    config = data & 0xFF;
                    written = true;
                    return Settle(ConfigSettling);
                }
                else if(command == ReadCommand)
                {
                    written = false;
                }
            }
            return 0;
        }

        // a transaction's line, behind LogConversions: its count, when its first clock rose, the sample shifted out on
        // clocks 1-24 and how many clocks it took (27 a read, 46 a configuration, any other count cut short)
        private void Ended()
        {
            if(LogConversions && clock > 0)
            {
                this.Log(LogLevel.Info, "transaction {0} at {1}: {2}, {3} clocks", reads, started, sample << 8 >> 8,
                    clock);
            }
        }

        // the MCU drives the line itself during configuration, so DOUT's own last level may no longer be the line's
        private void Drive(bool level)
        {
            if(DOUT.IsSet == level && line != level)
            {
                DOUT.Set(!level);
            }
            DOUT.Set(level);
        }

        // drops the scheduled conversion and returns the time to the next, for InLock to schedule
        private ulong Settle(ulong extraNanoseconds)
        {
            conversionGeneration++;
            var speed = config >> 4 & 3;
            return PeriodNanoseconds[speed] * (speed < 2 ? 3UL : 4UL) + extraNanoseconds;
        }

        private void Schedule(ulong untilReady, ulong generation)
        {
            machine.ScheduleAction(TimeInterval.FromNanoseconds(untilReady - UpdateNanoseconds), _ =>
            {
                if(generation == conversionGeneration)
                {
                    if(clock > 0 && clock != 27)
                    {
                        cut++;
                    }
                    Ended();
                    clock = Idle;
                    Drive(true);
                }
            });
            machine.ScheduleAction(TimeInterval.FromNanoseconds(untilReady), _ =>
            {
                if(generation == conversionGeneration)
                {
                    var value = Strain();
                    sample = value & 0xFFFFFF;
                    clock = 0;
                    command = data = 0;
                    conversions++;
                    if(LogConversions)
                    {
                        this.Log(LogLevel.Info, "conversion {0} at {1}: {2}", conversions,
                            TimeDomainsManager.Instance.GetEffectiveVirtualTimeStamp().TimeElapsed, value);
                    }
                    Drive(false);
                    Schedule(PeriodNanoseconds[config >> 4 & 3], generation);
                }
            });
        }

        private int Strain()
        {
            draw ^= draw << 13;
            draw ^= draw >> 17;
            draw ^= draw << 5;
            var value = Baseline + (long)(draw % (uint)(2 * Noise + 1)) - Noise
                + System.Math.Max(0, ContactSteps - zSteps) * CountsPerStep + Load;
            return (int)System.Math.Max(-0x800000, System.Math.Min(0x7FFFFF, value));
        }

        private int config;
        private int sample;
        private int command;
        private int data;
        private int clock;
        private bool written;
        private bool line;
        private TimeInterval rose;
        private TimeInterval started;
        private long zSteps;
        private bool zUp;
        private uint seed = 1;
        private uint draw;
        private ulong conversionGeneration;
        private ulong callbacks;
        private ulong conversions;
        private ulong reads;
        private ulong cut;

        private readonly IMachine machine;

        private const int Idle = -1;
        private const int WriteCommand = 0x65;
        private const int ReadCommand = 0x56;
        private const ulong UpdateNanoseconds = 26130;
        private const ulong PowerUpSettling = 2000000;
        private const ulong ConfigSettling = 800;
        private const ulong PowerDownNanoseconds = 100000;
        private static readonly ulong[] PeriodNanoseconds = { 100000000, 25000000, 1562500, 781250 };
    }
}
