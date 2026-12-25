// The accelerometer ST LIS2DW12 (data sheet DocID029682 Rev 4, bits as in ST's lis2dw12_reg.h) as Creality's nozzle
// firmware drives it:
// software SPI mode 3, CS on PA4, SCLK PA5, SDI PA7, SDO PA6 (notes/lis2dw_mcu_firmware.md). High-performance mode,
// bypass and the continuous FIFO are there, everything else logs a warning.
// Where the data sheet is silent: a set leaves the FIFO once a read has passed OUT_Z_H, an empty FIFO returns the
// latest conversion, and FIFO_OVR clears when a set leaves.
// The samples are made up: X, Y and Z as raw 16-bit values (low 2 bits 0), each plus Noise (xorshift32 from Seed).
// Conversions may run on another machine's thread: sync guards the FIFO and the latest set, but is never held around
// odr's setters, which take the lock that Convert already runs under.
using System.Collections.Generic;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Timers;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class LIS2DW : IGPIOReceiver, System.IDisposable
    {
        public LIS2DW(IMachine machine)
        {
            SDO = new GPIO();
            odr = new LimitTimer(machine.ClockSource, 1000000, this, "odr", direction: Direction.Ascending,
                eventEnabled: true);
            odr.LimitReached += Convert;
            Reset();
        }

        public GPIO SDO { get; }
        public short X { get; set; }
        public short Y { get; set; }
        public short Z { get; set; }
        public int Noise { get; set; }
        public uint Seed
        {
            get => seed;
            set => seed = draw = value;
        }

        // the machine is disposed at the end of a run: the counts are a diagnostic of the SPI callback rate
        public void Dispose()
        {
            this.Log(LogLevel.Info, "{0} conversions, {1} sets overwritten in the FIFO, {2} sets read; {3} transfers, "
                + "{4} SCLK callbacks", conversions, overwritten, setsRead, transfers, callbacks);
        }

        public void Reset()
        {
            registers = new byte[0x40];
            registers[Ctrl2] = 0x04;
            lock(sync)
            {
                fifo.Clear();
                overrun = false;
                latest = new byte[6];
                conversions = overwritten = setsRead = 0;
                draw = seed;
            }
            selected = false;
            odr.Reset();
            bit = 0;
            callbacks = transfers = 0;
            SDO.Set(true);
        }

        public void OnGPIO(int number, bool value)
        {
            if(number == 2)
            {
                sdi = value;
                return;
            }
            if(number == 0)
            {
                if(value && selected && bit > 0)
                {
                    transfers++;
                }
                selected = !value;
                bit = 0;
                SDO.Set(true);
                return;
            }
            if(!selected)
            {
                return;
            }
            callbacks++;
            if(value)
            {
                Rise();
            }
            else
            {
                Fall();
            }
        }

        private void Rise()
        {
            shift = (byte)(shift << 1 | (sdi ? 1 : 0));
            bit++;
            if(bit == 8)
            {
                reading = (shift & 0x80) != 0;
                address = shift & 0x7F;
            }
            else if(bit > 8 && bit % 8 == 0)
            {
                if(!reading)
                {
                    Write(address, shift);
                }
                else if(address == OutZH)
                {
                    Pop();
                }
                if((registers[Ctrl2] & IfAddInc) != 0)
                {
                    address = address == OutZH ? OutXL : address + 1;
                }
            }
        }

        private void Fall()
        {
            if(!reading || bit < 8)
            {
                return;
            }
            var position = (bit - 8) % 8;
            if(position == 0)
            {
                output = Read(address);
            }
            SDO.Set((output >> (7 - position) & 1) != 0);
        }

        private byte Read(int register)
        {
            if(register >= OutXL && register <= OutZH)
            {
                lock(sync)
                {
                    return Current()[register - OutXL];
                }
            }
            switch(register)
            {
            case WhoAmI: return DeviceId;
            case FifoSamples:
                lock(sync)
                {
                    var threshold = registers[FifoCtrl] & 0x1F;
                    var reached = threshold != 0 && fifo.Count >= threshold;
                    return (byte)((reached ? 0x80 : 0) | (overrun ? 0x40 : 0) | fifo.Count);
                }
            case FifoCtrl: return registers[FifoCtrl];
            }
            if(register >= Ctrl1 && register <= Ctrl6)
            {
                return registers[register];
            }
            this.Log(LogLevel.Warning, "read of unmodelled register 0x{0:X2}", register);
            return 0;
        }

        private void Write(int register, byte value)
        {
            if(register == FifoCtrl)
            {
                var mode = value >> 5;
                lock(sync)
                {
                    registers[FifoCtrl] = value;
                    if(mode == Bypass)
                    {
                        fifo.Clear();
                        overrun = false;
                    }
                }
                if(mode != Bypass && mode != Continuous)
                {
                    this.Log(LogLevel.Warning, "FIFO_CTRL 0x{0:X2}: only bypass and continuous are modelled", value);
                }
                return;
            }
            if(register < Ctrl1 || register > Ctrl6)
            {
                this.Log(LogLevel.Warning, "write of 0x{0:X2} to unmodelled 0x{1:X2} dropped", value, register);
                return;
            }
            registers[register] = value;
            if(register == Ctrl1)
            {
                var rate = value >> 4;
                if((value >> 2 & 3) != HighPerformance)
                {
                    this.Log(LogLevel.Warning, "CTRL1 0x{0:X2}: only high-performance mode is modelled", value);
                }
                var running = rate != 0 && rate < PeriodMicroseconds.Length;
                if(running)
                {
                    odr.Value = 0;
                    odr.Limit = PeriodMicroseconds[rate];
                }
                odr.Enabled = running;
            }
        }

        private byte[] Current()
        {
            return registers[FifoCtrl] >> 5 != Bypass && fifo.Count > 0 ? fifo.Peek() : latest;
        }

        private void Pop()
        {
            lock(sync)
            {
                setsRead++;
                if(registers[FifoCtrl] >> 5 != Bypass && fifo.Count > 0)
                {
                    fifo.Dequeue();
                    overrun = false;
                }
            }
        }

        private void Convert()
        {
            lock(sync)
            {
                conversions++;
                latest = new byte[6];
                Put(latest, 0, X);
                Put(latest, 2, Y);
                Put(latest, 4, Z);
                if(registers[FifoCtrl] >> 5 == Bypass)
                {
                    return;
                }
                if(fifo.Count == FifoDepth)
                {
                    fifo.Dequeue();
                    overrun = true;
                    overwritten++;
                }
                fifo.Enqueue(latest);
            }
        }

        private void Put(byte[] set, int index, short axis)
        {
            draw ^= draw << 13;
            draw ^= draw >> 17;
            draw ^= draw << 5;
            var value = axis + (long)(draw % (uint)(2 * Noise + 1)) - Noise;
            var raw = (int)System.Math.Max(short.MinValue, System.Math.Min(short.MaxValue, value)) & ~3;
            set[index] = (byte)raw;
            set[index + 1] = (byte)(raw >> 8);
        }

        private byte[] registers;
        private byte[] latest;
        private bool selected;
        private bool sdi;
        private bool reading;
        private bool overrun;
        private int bit;
        private int address;
        private byte shift;
        private byte output;
        private uint seed = 1;
        private uint draw;
        private ulong callbacks;
        private ulong conversions;
        private ulong overwritten;
        private ulong setsRead;
        private ulong transfers;

        private readonly Queue<byte[]> fifo = new Queue<byte[]>();
        private readonly object sync = new object();
        private readonly LimitTimer odr;

        private const int WhoAmI = 0x0F;
        private const int Ctrl1 = 0x20;
        private const int Ctrl2 = 0x21;
        private const int Ctrl6 = 0x25;
        private const int OutXL = 0x28;
        private const int OutZH = 0x2D;
        private const int FifoCtrl = 0x2E;
        private const int FifoSamples = 0x2F;
        private const byte DeviceId = 0x44;
        private const int IfAddInc = 1 << 2;
        private const int HighPerformance = 1;
        private const int Bypass = 0;
        private const int Continuous = 6;
        private const int FifoDepth = 32;
        // high-performance mode's ODR[3:0] codes 1-9 (table 30: 12.5, 12.5, 25, 50, 100, 200, 400, 800, 1600 Hz)
        private static readonly ulong[] PeriodMicroseconds =
            { 0, 80000, 80000, 40000, 20000, 10000, 5000, 2500, 1250, 625 };
    }
}
