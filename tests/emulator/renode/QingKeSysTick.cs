// QingKe V4 SysTick (QingKe V4 manual V1.5, chapter 5; register bits CH32 RM V2.5, 9.5.5): a 64-bit counter at HCLK/8,
// or HCLK with STCLK (STK_CTLR bit 2), while STE (bit 0); MODE (bit 4) counts down; INIT (bit 5) loads 0 up or CMP
// down; CNTIF (STK_SR bit 0) sets on reaching CMP up or 0 down and clears on writing 0; STRE (bit 3) restarts the count
// there, otherwise it runs on through 2^64. Counted lazily from virtual time on access. The interrupt (STIE, SWIE) is
// not modelled. That time moves only when the CPU reports progress, at the end of an execution chunk, so an access sees
// the chunk's start, up to one chunk late; SyncOnAccess reports the CPU's progress first, as Renode's own timers do on
// read (ICPU.SyncTime), at a cost per access.
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;

namespace Antmicro.Renode.Peripherals.Timers
{
    public class QingKeSysTick : IDoubleWordPeripheral, IKnownSize
    {
        public QingKeSysTick(IMachine machine, ulong frequency)
        {
            this.machine = machine;
            this.frequency = frequency;
        }

        public long Size => 0x100;

        public bool SyncOnAccess { get; set; }

        public void Reset()
        {
            ctlr = sr = 0;
            count = compare = stamp = 0;
        }

        public uint ReadDoubleWord(long offset)
        {
            Sync();
            switch(offset)
            {
            case 0x00: return ctlr;
            case 0x04: return sr;
            case 0x08: return (uint)count;
            case 0x0C: return (uint)(count >> 32);
            case 0x10: return (uint)compare;
            case 0x14: return (uint)(compare >> 32);
            }
            this.LogUnhandledRead(offset);
            return 0;
        }

        public void WriteDoubleWord(long offset, uint value)
        {
            Sync();
            switch(offset)
            {
            case 0x00:
                ctlr = value & ~Init;
                stamp = Ticks();
                if((value & Init) != 0)
                {
                    count = (value & Down) != 0 ? compare : 0;
                }
                if((value & (Stie | Swie)) != 0)
                {
                    this.Log(LogLevel.Warning, "STIE/SWIE not modelled (STK_CTLR 0x{0:X})", value);
                }
                break;
            case 0x04: sr &= value; break;
            case 0x08: count = count & ~0xFFFFFFFFUL | value; break;
            case 0x0C: count = count & 0xFFFFFFFFUL | (ulong)value << 32; break;
            case 0x10: compare = compare & ~0xFFFFFFFFUL | value; break;
            case 0x14: compare = compare & 0xFFFFFFFFUL | (ulong)value << 32; break;
            default: this.LogUnhandledWrite(offset, value); break;
            }
        }

        private ulong Ticks()
        {
            return (ulong)(machine.LocalTimeSource.ElapsedVirtualTime.TotalMicroseconds * frequency / 1e6) / ((ctlr & Stclk) != 0 ? 1UL : 8UL);
        }

        private ulong Restart(ulong ticks)
        {
            return compare == ulong.MaxValue ? ticks : ticks % (compare + 1);
        }

        private void Sync()
        {
            if(SyncOnAccess && machine.SystemBus.TryGetCurrentCPU(out var cpu))
            {
                cpu.SyncTime();
            }
            var now = Ticks();
            var elapsed = now - stamp;
            stamp = now;
            if((ctlr & Ste) == 0 || elapsed == 0)
            {
                return;
            }
            var reload = (ctlr & Stre) != 0;
            var distance = (ctlr & Down) != 0 ? count : compare - count;
            if(elapsed < distance)
            {
                count = (ctlr & Down) != 0 ? count - elapsed : count + elapsed;
                return;
            }
            sr |= Cntif;
            if(!reload)
            {
                count = (ctlr & Down) != 0 ? count - elapsed : count + elapsed;
            }
            else
            {
                count = (ctlr & Down) != 0 ? compare - Restart(elapsed - distance) : Restart(elapsed - distance);
            }
        }

        private uint ctlr;
        private uint sr;
        private ulong count;
        private ulong compare;
        private ulong stamp;

        private readonly IMachine machine;
        private readonly ulong frequency;

        private const uint Ste = 1u << 0;
        private const uint Stie = 1u << 1;
        private const uint Stclk = 1u << 2;
        private const uint Stre = 1u << 3;
        private const uint Down = 1u << 4;
        private const uint Init = 1u << 5;
        private const uint Swie = 1u << 31;
        private const uint Cntif = 1u << 0;
    }
}
