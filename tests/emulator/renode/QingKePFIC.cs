// QingKe V4 PFIC (QingKe V4 manual V1.5, 3.1) on top of Renode's CLIC, which holds the interrupt state
// and delivers it: IENR/IRER (0x100/0x180) set/clear enables, ISR/IPR (0x00/0x20) read enables and
// pending back, IPRIOR (0x400+n) is a priority byte, smaller first (3.3). The CLIC orders larger first,
// so its clicintctl gets the inverted byte. Every interrupt is a hardware-vectored CLIC interrupt.
using System;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;

namespace Antmicro.Renode.Peripherals.IRQControllers
{
    [AllowedTranslations(AllowedTranslation.ByteToDoubleWord | AllowedTranslation.WordToDoubleWord)]
    public class QingKePFIC : IDoubleWordPeripheral, IKnownSize
    {
        public QingKePFIC(IMachine machine, ulong clicAddress)
        {
            bus = machine.SystemBus;
            clicInterrupts = clicAddress + 0x1000;
        }

        public long Size => 0x1000;

        public void Reset()
        {
            Array.Clear(priority, 0, priority.Length);
        }

        public uint ReadDoubleWord(long offset)
        {
            if(offset >= Iprior && offset < Iprior + priority.Length)
            {
                return BitConverter.ToUInt32(priority, (int)(offset - Iprior));
            }
            switch(offset & ~0x1FL)
            {
            case Isr: return Gather(offset, Enable);
            case Ipr: return Gather(offset, Pending);
            }
            this.LogUnhandledRead(offset);
            return 0;
        }

        public void WriteDoubleWord(long offset, uint value)
        {
            if(offset >= Iprior && offset < Iprior + priority.Length)
            {
                for(var i = 0; i < 4; i++)
                {
                    var n = (int)(offset - Iprior) + i;
                    priority[n] = (byte)(value >> (8 * i));
                    bus.WriteByte(Clic(n, Control), (byte)~priority[n]);
                }
                return;
            }
            switch(offset & ~0x1FL)
            {
            case Ienr:
            case Irer:
                for(var i = 0; i < 32; i++)
                {
                    if((value >> i & 1) == 0)
                    {
                        continue;
                    }
                    var n = 32 * (int)((offset & 0x1F) >> 2) + i;
                    var enable = (offset & ~0x1FL) == Ienr;
                    if(enable)
                    {
                        bus.WriteByte(Clic(n, Attribute), HardwareVectored);
                        bus.WriteByte(Clic(n, Control), (byte)~priority[n]);
                    }
                    bus.WriteByte(Clic(n, Enable), enable ? (byte)1 : (byte)0);
                }
                return;
            }
            this.LogUnhandledWrite(offset, value);
        }

        private uint Gather(long offset, int field)
        {
            var value = 0u;
            for(var i = 0; i < 32; i++)
            {
                value |= (uint)(bus.ReadByte(Clic(32 * (int)((offset & 0x1F) >> 2) + i, field)) & 1) << i;
            }
            return value;
        }

        private ulong Clic(int n, int field)
        {
            return clicInterrupts + 4 * (ulong)n + (ulong)field;
        }

        private readonly IBusController bus;
        private readonly ulong clicInterrupts;
        private readonly byte[] priority = new byte[256];

        private const long Isr = 0x00;
        private const long Ipr = 0x20;
        private const long Ienr = 0x100;
        private const long Irer = 0x180;
        private const long Iprior = 0x400;
        private const int Pending = 0;
        private const int Enable = 1;
        private const int Attribute = 2;
        private const int Control = 3;
        private const byte HardwareVectored = 1;
    }
}
