// The CH32 timer (CH32V003 RM V1.9, chapters 10 and 11) as far as the belt image uses TIM2 (notes/belt_mdl_firmware.md)
// and the motor image TIM1 and TIM3 (notes/motor_sensorless_model.md): internal clock, edge- or centre-aligned, and
// external clock mode 1 on TI1.
// A cycle has ATRLR + 1 counts (10.3.5), Renode's STM32_Timer has ATRLR. A new ATRLR counts at once. A mode that is
// missing logs a warning; the compare, enable and dead-time registers only keep their values.
// Not registers, but for the tests: ExternalEdges is the signed sum of the TI1 edges counted, SkippedEdges that of the
// edges not counted (CEN clear or another mode), CounterWrites the number of writes to CNT, which leave ExternalEdges
// alone.
// Overflows and the registers share the clock source's lock. TI1's edges come in the sync phase, when neither runs.
using System.Collections.Generic;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.Timers
{
    public class CH32Timer : IWordPeripheral, IKnownSize, IGPIOReceiver
    {
        public CH32Timer(IMachine machine, ulong frequency)
        {
            clockSource = machine.ClockSource;
            IRQ = new GPIO();
            timer = new LimitTimer(machine.ClockSource, frequency, this, "counter", direction: Direction.Ascending,
                eventEnabled: true, autoUpdate: true);
            timer.LimitReached += Overflow;
            Reset();
        }

        public long Size => 0x400;
        public GPIO IRQ { get; }
        public long ExternalEdges { get; private set; }
        public ulong CounterWrites { get; private set; }
        public long SkippedEdges { get; private set; }

        public void Reset()
        {
            clockSource.ExecuteInLock(() =>
            {
                ctlr1 = smcfgr = dmaintenr = intfr = chctlr1 = ccer = psc = rptcr = count = 0;
                ExternalEdges = 0;
                CounterWrites = 0;
                SkippedEdges = 0;
                atrlr = 0xFFFF;
                repetition = 0;
                down = ti1 = false;
                stored.Clear();
                timer.Reset();
                timer.Divider = 1;
                timer.Limit = HalfPeriod;
                IRQ.Unset();
            });
        }

        public ushort ReadWord(long offset)
        {
            ushort value = 0;
            clockSource.ExecuteInLock(() => value = ReadRegister(offset));
            return value;
        }

        public void WriteWord(long offset, ushort value)
        {
            clockSource.ExecuteInLock(() => WriteRegister(offset, value));
        }

        private ushort ReadRegister(long offset)
        {
            switch(offset)
            {
            case Ctlr1: return Centred ? (ushort)(ctlr1 & ~Dir | (down ? Dir : 0)) : ctlr1;
            case Smcfgr: return smcfgr;
            case Dmaintenr: return dmaintenr;
            case Intfr: return intfr;
            case Swevgr: return 0;
            case Chctlr1: return chctlr1;
            case Ccer: return ccer;
            case Cnt: return External ? count : (ushort)(down ? atrlr - timer.Value : timer.Value);
            case Psc: return psc;
            case Atrlr: return atrlr;
            case Rptcr: return rptcr;
            }
            if(StoredOnly.Contains(offset))
            {
                return stored.TryGetValue(offset, out var value) ? value : (ushort)0;
            }
            this.LogUnhandledRead(offset);
            return 0;
        }

        private void WriteRegister(long offset, ushort value)
        {
            switch(offset)
            {
            case Ctlr1:
                if((value & Opm) != 0 || (value & Dir) != 0 && !External && (value & Cms) == 0)
                {
                    this.Log(LogLevel.Warning, "CTLR1 0x{0:X4}: one-pulse mode and edge-aligned down-counting on the "
                        + "internal clock are not modelled", value);
                }
                if((value & Cms) != (ctlr1 & Cms))
                {
                    down = false;
                }
                ctlr1 = value;
                timer.Limit = HalfPeriod;
                timer.Enabled = (value & Cen) != 0 && !External;
                break;
            case Smcfgr:
                var mode = value & Sms;
                if(mode != 0 && mode != ExternalClock1 || mode == ExternalClock1 && (value & Ts) != Ti1fp1)
                {
                    this.Log(LogLevel.Warning, "SMCFGR 0x{0:X4}: only the internal clock and external clock mode 1 on "
                        + "TI1FP1 are modelled", value);
                }
                smcfgr = value;
                timer.Enabled = (ctlr1 & Cen) != 0 && !External;
                break;
            case Dmaintenr:
                if((value & ~Uie) != 0)
                {
                    this.Log(LogLevel.Warning, "DMAINTENR 0x{0:X4}: only the update interrupt is modelled", value);
                }
                dmaintenr = value;
                break;
            case Intfr: intfr &= value; break;
            case Swevgr:
                if((value & Ug) != 0)
                {
                    timer.Value = count = 0;
                    timer.Divider = psc + 1UL;
                    repetition = rptcr;
                    down = false;
                    if((ctlr1 & (Udis | Urs)) == 0)
                    {
                        intfr |= Uif;
                    }
                }
                break;
            case Chctlr1: chctlr1 = value; break;
            case Ccer: ccer = value; break;
            case Cnt:
                if(External)
                {
                    CounterWrites++;
                    this.Log(LogLevel.Info, "CNT 0x{0:X4} written over 0x{1:X4} (write {2}, {3} edges counted)", value,
                        count, CounterWrites, ExternalEdges);
                    count = value;
                }
                else
                {
                    timer.Value = value;
                }
                break;
            case Psc: psc = value; break;
            case Atrlr:
                atrlr = value;
                timer.Limit = HalfPeriod;
                break;
            case Rptcr: rptcr = value; break;
            default:
                if(StoredOnly.Contains(offset))
                {
                    stored[offset] = value;
                    return;
                }
                this.LogUnhandledWrite(offset, value);
                return;
            }
            IRQ.Set((intfr & dmaintenr & Uif) != 0);
        }

        public void OnGPIO(int number, bool value)
        {
            if(number != 0 || value == ti1)
            {
                return;
            }
            ti1 = value;
            if(value == ((ccer & Cc1p) != 0))
            {
                return;
            }
            var countDown = (ctlr1 & Dir) != 0;
            if(!External || (ctlr1 & Cen) == 0)
            {
                SkippedEdges += countDown ? -1 : 1;
                return;
            }
            ExternalEdges += countDown ? -1 : 1;
            var wrap = count == (countDown ? 0 : atrlr);
            count = wrap ? (countDown ? atrlr : (ushort)0) : (ushort)(countDown ? count - 1 : count + 1);
            if(wrap)
            {
                Overflow();
            }
        }

        private bool External => (smcfgr & Sms) == ExternalClock1;
        private bool Centred => (ctlr1 & Cms) != 0;
        // centre-aligned, each limit is one half: up to ATRLR, then down to 0
        private ulong HalfPeriod => Centred ? atrlr : atrlr + 1UL;

        private void Overflow()
        {
            if(Centred && !External)
            {
                down = !down;
            }
            if(repetition > 0)
            {
                repetition--;
                return;
            }
            repetition = rptcr;
            if((ctlr1 & Udis) != 0)
            {
                return;
            }
            timer.Divider = psc + 1UL;
            intfr |= Uif;
            IRQ.Set((dmaintenr & Uie) != 0);
        }

        private ushort ctlr1;
        private ushort smcfgr;
        private ushort dmaintenr;
        private ushort intfr;
        private ushort chctlr1;
        private ushort ccer;
        private ushort psc;
        private ushort atrlr;
        private ushort rptcr;
        private ushort count;
        private int repetition;
        private bool down;
        private bool ti1;

        private readonly Dictionary<long, ushort> stored = new Dictionary<long, ushort>();
        private readonly LimitTimer timer;
        private readonly IClockSource clockSource;

        private const long Ctlr1 = 0x00;
        private const long Smcfgr = 0x08;
        private const long Dmaintenr = 0x0C;
        private const long Intfr = 0x10;
        private const long Swevgr = 0x14;
        private const long Chctlr1 = 0x18;
        private const long Ccer = 0x20;
        private const long Cnt = 0x24;
        private const long Psc = 0x28;
        private const long Atrlr = 0x2C;
        private const long Rptcr = 0x30;
        // CTLR2, CHCTLR2, CH1CVR-CH4CVR, BDTR, DMACFGR, DMAADR (10.4)
        private static readonly HashSet<long> StoredOnly = new HashSet<long> { 0x04, 0x1C, 0x34, 0x38, 0x3C, 0x40, 0x44, 0x48, 0x4C };

        private const ushort Cen = 1 << 0;
        private const ushort Udis = 1 << 1;
        private const ushort Urs = 1 << 2;
        private const ushort Opm = 1 << 3;
        private const ushort Dir = 1 << 4;
        private const ushort Cms = 3 << 5;
        private const ushort Uie = 1 << 0;
        private const ushort Uif = 1 << 0;
        private const ushort Ug = 1 << 0;
        private const ushort Sms = 7;
        private const ushort ExternalClock1 = 7;
        private const ushort Ts = 7 << 4;
        private const ushort Ti1fp1 = 5 << 4;
        private const ushort Cc1p = 1 << 1;
    }
}
