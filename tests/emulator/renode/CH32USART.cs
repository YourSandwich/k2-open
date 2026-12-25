// CH32 USART (CH32 RM V2.5, chapter 18) as the motor and belt images use it: bytes a frame (10 bits at PCLK/BRR) apart
// set RXNE, ORE over a set RXNE, and IDLE a frame after the last, which a byte cancels (18.2); reading DATAR clears
// RXNE, and IDLE and ORE seen in STATR (18.10.1); TX goes out at once; DMA requests are levels (18.8); IRQ is RXNEIE's
// alone (CH32V003 RM V1.9 12.9-12.10). Logs "receiver polled", "receiver armed", and each IDLE's bytes and virtual
// time at Debug. Receive work runs on the board's CPU thread, in byte order, through TranslationCPU's private
// InvokeInCpuThreadSafely, so other Infrastructure.dll builds refuse.
using System;
using System.Collections.Generic;
using System.Reflection;
using System.Threading;
using Antmicro.Renode.Core;
using Antmicro.Renode.Exceptions;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Peripherals.CPU;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.UART
{
    public class CH32USART : IUART, IBytePeripheral, IWordPeripheral, IDoubleWordPeripheral, IKnownSize
    {
        public CH32USART(IMachine machine, RiscV32 cpu, ulong frequency)
        {
            if(typeof(TranslationCPU).Assembly.GetCustomAttribute<AssemblyInformationalVersionAttribute>()
                ?.InformationalVersion != Infrastructure)
            {
                throw new ConstructionException("CH32USART needs TranslationCPU.InvokeInCpuThreadSafely, read from "
                    + $"the IL of Renode 1.17.0 (Infrastructure.dll {Infrastructure}); this Renode differs, so it "
                    + "refuses to load");
            }
            var invoke = typeof(TranslationCPU).GetMethod("InvokeInCpuThreadSafely",
                BindingFlags.Instance | BindingFlags.NonPublic);
            invokeInCpuThread = (Action<Action>)Delegate.CreateDelegate(typeof(Action<Action>), cpu, invoke);
            this.machine = machine;
            this.frequency = frequency;
            ReceiveDMARequest = new GPIO();
            TransmitDMARequest = new GPIO();
            IRQ = new GPIO();
            Reset();
        }

        public long Size => 0x100;
        public GPIO ReceiveDMARequest { get; }
        public GPIO TransmitDMARequest { get; }
        public GPIO IRQ { get; }
        public event Action<byte> CharReceived;
        public Bits StopBits => Bits.One;
        public Parity ParityBit => Parity.None;
        public uint BaudRate => brr == 0 ? 0 : (uint)(frequency / brr);

        public void Reset()
        {
            lock(pending)
            {
                pending.Clear();
                receiving = false;
                generation++;
            }
            statr = TxEmpty | TxComplete;
            data = 0;
            brr = ctlr1 = ctlr2 = ctlr3 = gpr = ctlr4 = 0;
            seen = 0;
            received = 0;
            polled = armed = false;
            UpdateRequests();
        }

        public void WriteChar(byte value)
        {
            ulong start;
            lock(pending)
            {
                pending.Enqueue(value);
                if(receiving)
                {
                    return;
                }
                receiving = true;
                start = ++generation;
            }
            // outside `pending`: ScheduleAction takes the clock source's lock, which a receive entry holds as it
            // takes `pending`
            machine.ScheduleAction(FrameTime(), _ => ReceiveNext(start));
        }

        public byte ReadByte(long offset) => (byte)Read(offset);
        public void WriteByte(long offset, byte value) => Write(offset, value);
        public ushort ReadWord(long offset) => (ushort)Read(offset);
        public void WriteWord(long offset, ushort value) => Write(offset, value);
        public uint ReadDoubleWord(long offset) => Read(offset);
        public void WriteDoubleWord(long offset, uint value) => Write(offset, value);

        private uint Read(long offset)
        {
            switch(offset)
            {
            case 0x00:
                seen = statr & (Idle | Overrun);
                if(!polled && (ctlr3 & DmaReceive) != 0)
                {
                    polled = true;
                    this.Log(LogLevel.Info, "receiver polled");
                }
                return statr;
            case 0x04:
                statr &= ~(ReceiveNotEmpty | seen);
                seen = 0;
                UpdateRequests();
                return data;
            case 0x08: return brr;
            case 0x0C: return ctlr1;
            case 0x10: return ctlr2;
            case 0x14: return ctlr3;
            case 0x18: return gpr;
            case 0x1C: return ctlr4;
            }
            this.LogUnhandledRead(offset);
            return 0;
        }

        private void Write(long offset, uint value)
        {
            switch(offset)
            {
            case 0x00:
                statr &= value | ~(ReceiveNotEmpty | TxComplete);
                UpdateRequests();
                break;
            case 0x04:
                if((ctlr1 & (Enable | TransmitEnable)) == (Enable | TransmitEnable))
                {
                    CharReceived?.Invoke((byte)value);
                }
                statr |= TxEmpty | TxComplete;
                break;
            case 0x08: brr = value & 0xFFFF; break;
            case 0x0C:
                ctlr1 = value & 0x3FFF;
                UpdateRequests();
                if(!armed && (value & ReceiveInterruptEnable) != 0)
                {
                    armed = true;
                    this.Log(LogLevel.Info, "receiver armed");
                }
                if((value & 0xD0) != 0)
                {
                    this.Log(LogLevel.Warning, "interrupts not modelled (CTLR1 0x{0:X})", value);
                }
                break;
            case 0x10: ctlr2 = value & 0x7F7F; break;
            case 0x14:
                ctlr3 = value & 0x7FF;
                UpdateRequests();
                break;
            case 0x18: gpr = value & 0xFFFF; break;
            case 0x1C: ctlr4 = value; break;
            default: this.LogUnhandledWrite(offset, value); break;
            }
        }

        private void ReceiveNext(ulong start)
        {
            byte value;
            lock(pending)
            {
                if(start != generation)
                {
                    return;
                }
                value = pending.Dequeue();
                if(pending.Count > 0)
                {
                    machine.ScheduleAction(FrameTime(), _ => ReceiveNext(start));
                }
                else
                {
                    receiving = false;
                    var expected = ++generation;
                    machine.ScheduleAction(FrameTime(), _ => LineIdle(expected));
                }
            }
            OnCpuThread(() => Receive(value));
        }

        private void Receive(byte value)
        {
            if((ctlr1 & (Enable | ReceiveEnable)) != (Enable | ReceiveEnable))
            {
                return;
            }
            statr |= (statr & ReceiveNotEmpty) != 0 ? Overrun : 0;
            data = value;
            received++;
            statr |= ReceiveNotEmpty;
            UpdateRequests();
        }

        private void UpdateRequests()
        {
            ReceiveDMARequest.Set((statr & ReceiveNotEmpty) != 0 && (ctlr3 & DmaReceive) != 0);
            TransmitDMARequest.Set((statr & TxEmpty) != 0 && (ctlr3 & DmaTransmit) != 0);
            IRQ.Set((statr & (ReceiveNotEmpty | Overrun)) != 0 && (ctlr1 & ReceiveInterruptEnable) != 0);
        }

        private void LineIdle(ulong expected)
        {
            lock(pending)
            {
                if(expected != generation)
                {
                    return;
                }
            }
            OnCpuThread(() =>
            {
                if((ctlr1 & (Enable | ReceiveEnable)) == (Enable | ReceiveEnable))
                {
                    statr |= Idle;
                    this.Log(LogLevel.Debug, "IDLE after {0} bytes at {1:F6} s", received,
                        machine.LocalTimeSource.ElapsedVirtualTime.TotalSeconds);
                    received = 0;
                }
            });
        }

        private void OnCpuThread(Action action)
        {
            if(Volatile.Read(ref queued) == 0 && machine.SystemBus.TryGetCurrentCPU(out _))
            {
                action();
                return;
            }
            Interlocked.Increment(ref queued);
            invokeInCpuThread(() =>
            {
                Interlocked.Decrement(ref queued);
                action();
            });
        }

        private TimeInterval FrameTime()
        {
            return TimeInterval.FromMicroseconds(brr == 0 ? 0 : 10UL * brr * 1000000 / frequency);
        }

        private uint statr;
        private uint data;
        private uint brr;
        private uint ctlr1;
        private uint ctlr2;
        private uint ctlr3;
        private uint gpr;
        private uint ctlr4;
        private uint seen;
        private bool polled;
        private bool armed;
        private bool receiving;
        private ulong generation;
        private ulong received;
        private int queued;

        private readonly Queue<byte> pending = new Queue<byte>();
        private readonly IMachine machine;
        private readonly Action<Action> invokeInCpuThread;
        private readonly ulong frequency;

        private const string Infrastructure = "1.0.0+cd4b002aac2398994c4a61a34a8b31b5700facf2";
        private const uint Overrun = 1u << 3;
        private const uint Idle = 1u << 4;
        private const uint ReceiveNotEmpty = 1u << 5;
        private const uint TxComplete = 1u << 6;
        private const uint TxEmpty = 1u << 7;
        private const uint ReceiveEnable = 1u << 2;
        private const uint TransmitEnable = 1u << 3;
        private const uint ReceiveInterruptEnable = 1u << 5;
        private const uint Enable = 1u << 13;
        private const uint DmaReceive = 1u << 6;
        private const uint DmaTransmit = 1u << 7;
    }
}
