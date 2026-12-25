// CH32 DMA (CH32 RM V2.5, chapter 11). Channel x (1-based, also its GPIO input number) has CFGR, CNTR,
// PADDR, MADDR at 0x08 + 20*(x-1). Enabling a channel (CFGR EN, bit 0) restarts its transfer at PADDR and
// MADDR (11.2.1). While its request input is high it moves one item per step, PSIZE/MSIZE wide (bits
// 9:8/11:10), memory to peripheral with DIR (bit 4), stepping with PINC/MINC (bits 6/7), until CNTR
// reaches 0; CIRC (bit 5) then reloads count and addresses. INTFR (0x00) keeps GIF/TCIF/HTIF per channel
// (bits 4x-4..4x-2), cleared through INTFCR (0x04). Memory-to-memory and interrupts are not modelled.
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;

namespace Antmicro.Renode.Peripherals.DMA
{
    public class CH32DMA : IDoubleWordPeripheral, IGPIOReceiver, IKnownSize
    {
        public CH32DMA(IMachine machine, int numberOfChannels)
        {
            bus = machine.SystemBus;
            channels = new Channel[numberOfChannels];
            Reset();
        }

        public long Size => 0x400;

        public void Reset()
        {
            for(var i = 0; i < channels.Length; i++)
            {
                channels[i] = new Channel();
            }
            flags = 0;
        }

        public void OnGPIO(int number, bool value)
        {
            if(number < 1 || number > channels.Length)
            {
                this.Log(LogLevel.Warning, "request on unknown channel {0}", number);
                return;
            }
            channels[number - 1].Request = value;
            Pump(number - 1);
        }

        public uint ReadDoubleWord(long offset)
        {
            if(offset == 0x00)
            {
                return flags;
            }
            var channel = ChannelAt(offset, out var register);
            if(channel == null)
            {
                this.LogUnhandledRead(offset);
                return 0;
            }
            switch(register)
            {
            case 0x0: return channel.Config;
            case 0x4: return channel.Count;
            case 0x8: return channel.Peripheral;
            default: return channel.Memory;
            }
        }

        public void WriteDoubleWord(long offset, uint value)
        {
            if(offset == 0x04)
            {
                flags &= ~value;
                return;
            }
            var channel = ChannelAt(offset, out var register);
            if(channel == null)
            {
                this.LogUnhandledWrite(offset, value);
                return;
            }
            switch(register)
            {
            case 0x0:
                var enabling = (value & Enable) != 0 && (channel.Config & Enable) == 0;
                channel.Config = value & 0x7FFF;
                if((value & MemoryToMemory) != 0)
                {
                    this.Log(LogLevel.Warning, "memory-to-memory not modelled (CFGR 0x{0:X})", value);
                }
                if(enabling)
                {
                    channel.Initial = channel.Count;
                    channel.CurrentPeripheral = channel.Peripheral;
                    channel.CurrentMemory = channel.Memory;
                    Pump((int)((offset - 0x08) / 20));
                }
                break;
            case 0x4: channel.Count = value & 0xFFFF; break;
            case 0x8: channel.Peripheral = value; break;
            default: channel.Memory = value; break;
            }
        }

        private Channel ChannelAt(long offset, out long register)
        {
            register = (offset - 0x08) % 20;
            var index = (offset - 0x08) / 20;
            return offset >= 0x08 && index < channels.Length && register <= 0xC ? channels[index] : null;
        }

        private void Pump(int index)
        {
            var channel = channels[index];
            while(channel.Request && (channel.Config & Enable) != 0 && channel.Count > 0)
            {
                var peripheralSize = 1u << (int)(channel.Config >> 8 & 3);
                var memorySize = 1u << (int)(channel.Config >> 10 & 3);
                ulong source = channel.CurrentPeripheral, destination = channel.CurrentMemory;
                var sourceSize = peripheralSize;
                var destinationSize = memorySize;
                if((channel.Config & MemoryToPeripheral) != 0)
                {
                    source = channel.CurrentMemory;
                    destination = channel.CurrentPeripheral;
                    sourceSize = memorySize;
                    destinationSize = peripheralSize;
                }
                channel.CurrentPeripheral += (channel.Config & PeripheralIncrement) != 0 ? peripheralSize : 0;
                channel.CurrentMemory += (channel.Config & MemoryIncrement) != 0 ? memorySize : 0;
                channel.Count--;
                var shift = 4 * index;
                flags |= (Global | (channel.Count <= channel.Initial / 2 ? HalfTransfer : 0) | (channel.Count == 0 ? TransferComplete : 0)) << shift;
                if(channel.Count == 0 && (channel.Config & Circular) != 0)
                {
                    channel.Count = channel.Initial;
                    channel.CurrentPeripheral = channel.Peripheral;
                    channel.CurrentMemory = channel.Memory;
                }
                Write(destination, destinationSize, Read(source, sourceSize));
            }
        }

        private uint Read(ulong address, uint size)
        {
            return size == 1 ? bus.ReadByte(address) : size == 2 ? bus.ReadWord(address) : bus.ReadDoubleWord(address);
        }

        private void Write(ulong address, uint size, uint value)
        {
            if(size == 1)
            {
                bus.WriteByte(address, (byte)value);
            }
            else if(size == 2)
            {
                bus.WriteWord(address, (ushort)value);
            }
            else
            {
                bus.WriteDoubleWord(address, value);
            }
        }

        private uint flags;

        private readonly IBusController bus;
        private readonly Channel[] channels;

        private const uint Enable = 1u << 0;
        private const uint MemoryToPeripheral = 1u << 4;
        private const uint Circular = 1u << 5;
        private const uint PeripheralIncrement = 1u << 6;
        private const uint MemoryIncrement = 1u << 7;
        private const uint MemoryToMemory = 1u << 14;
        private const uint Global = 1u << 0;
        private const uint TransferComplete = 1u << 1;
        private const uint HalfTransfer = 1u << 2;

        private class Channel
        {
            public uint Config;
            public uint Count;
            public uint Initial;
            public uint Peripheral;
            public uint Memory;
            public ulong CurrentPeripheral;
            public ulong CurrentMemory;
            public bool Request;
        }
    }
}
