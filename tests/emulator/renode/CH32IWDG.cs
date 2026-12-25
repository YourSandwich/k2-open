// CH32 IWDG (CH32 RM V2.5, chapter 7) for the motor boards' way into their bootloader: 0x5555 opens PSCR and RLDR
// (7.2.1, 7.3.1); 0xAAAA loads RLDR into the 12-bit downcounter, before a start too (our reading of 7.3.3); 0xCCCC
// starts it for good (7.2.1). It counts at LSI / 4 << PR (PR 7 as 6, 7.3.2), LSI 40 kHz (3.3.1), and expires counter
// + 1 counts after a start or feed (7.2.1). PVU and RVU read 0 (7.3.4). Where the RM is silent, STM32's IWDG: 0xFFF
// (Table 7-1) until loaded, another key ends write access. Each write is logged (value, virtual time, PC); at expiry,
// the bootloader not emulated, it halts the core on the CPU's own thread, so RAM keeps what the bootloader would find.
using System;
using System.Reflection;
using Antmicro.Renode.Core;
using Antmicro.Renode.Exceptions;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Peripherals.CPU;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.Timers
{
    public class CH32IWDG : IDoubleWordPeripheral, IWordPeripheral, IKnownSize
    {
        public CH32IWDG(IMachine machine, RiscV32 cpu, ulong lsiFrequency)
        {
            if(typeof(TranslationCPU).Assembly.GetCustomAttribute<AssemblyInformationalVersionAttribute>()
                ?.InformationalVersion != Infrastructure)
            {
                throw new ConstructionException("CH32IWDG needs TranslationCPU.InvokeInCpuThreadSafely, read from "
                    + $"the IL of Renode 1.17.0 (Infrastructure.dll {Infrastructure}); this Renode differs, so it "
                    + "refuses to load");
            }
            var invoke = typeof(TranslationCPU).GetMethod("InvokeInCpuThreadSafely",
                BindingFlags.Instance | BindingFlags.NonPublic);
            invokeInCpuThread = (Action<Action>)Delegate.CreateDelegate(typeof(Action<Action>), cpu, invoke);
            this.machine = machine;
            this.cpu = cpu;
            this.lsiFrequency = lsiFrequency;
            Reset();
        }

        public long Size => 0x400;

        public void Reset()
        {
            prescaler = 0;
            reload = counter = 0xFFF;
            unlocked = running = false;
            generation++;
        }

        public ushort ReadWord(long offset) => (ushort)ReadDoubleWord(offset);
        public void WriteWord(long offset, ushort value) => WriteDoubleWord(offset, value);

        public uint ReadDoubleWord(long offset)
        {
            switch(offset)
            {
            case 0x04: return prescaler;
            case 0x08: return reload;
            case 0x00:
            case 0x0C: return 0;
            }
            this.LogUnhandledRead(offset);
            return 0;
        }

        public void WriteDoubleWord(long offset, uint value)
        {
            var pc = machine.SystemBus.TryGetCurrentCPU(out var current) ? $"0x{current.PC.RawValue:x}" : "none";
            current?.SyncTime();
            var now = machine.LocalTimeSource.ElapsedVirtualTime;
            this.Log(LogLevel.Info, "write 0x{0:x2} value 0x{1:X} at {2:F6} s pc {3}", offset, value,
                now.TotalSeconds, pc);
            switch(offset)
            {
            case 0x00:
                unlocked = value == UnlockKey;
                if(value == FeedKey)
                {
                    counter = reload;
                    Arm();
                }
                else if(value == StartKey && !running)
                {
                    running = true;
                    startPc = pc;
                    Arm();
                }
                break;
            case 0x04:
            case 0x08:
                if(!unlocked)
                {
                    this.Log(LogLevel.Warning, "write 0x{0:x2} without 0x5555 first: ignored", offset);
                }
                else if(offset == 0x04)
                {
                    prescaler = value & 0x7;
                }
                else
                {
                    reload = value & 0xFFF;
                }
                break;
            default:
                this.LogUnhandledWrite(offset, value);
                break;
            }
        }

        private void Arm()
        {
            if(!running)
            {
                return;
            }
            var armed = ++generation;
            var counts = (counter + 1UL) * (4UL << (int)Math.Min(prescaler, 6u));
            machine.ScheduleAction(TimeInterval.FromMicroseconds(counts * 1000000 / lsiFrequency), _ => Expire(armed));
        }

        private void Expire(ulong armed)
        {
            if(armed != generation)
            {
                return;
            }
            this.Log(LogLevel.Info, "expired at {0:F6} s, started by 0xCCCC at pc {1}",
                machine.LocalTimeSource.ElapsedVirtualTime.TotalSeconds, startPc);
            if(machine.SystemBus.TryGetCurrentCPU(out _))
            {
                Halt();
                return;
            }
            invokeInCpuThread(Halt);
        }

        private void Halt()
        {
            cpu.IsHalted = true;
            this.Log(LogLevel.Info, "core halted at the reset: the bootloader is not emulated");
        }

        private uint prescaler;
        private uint reload;
        private uint counter;
        private bool unlocked;
        private bool running;
        private ulong generation;
        private string startPc = "none";

        private readonly IMachine machine;
        private readonly RiscV32 cpu;
        private readonly Action<Action> invokeInCpuThread;
        private readonly ulong lsiFrequency;

        private const string Infrastructure = "1.0.0+cd4b002aac2398994c4a61a34a8b31b5700facf2";
        private const uint UnlockKey = 0x5555;
        private const uint FeedKey = 0xAAAA;
        private const uint StartKey = 0xCCCC;
    }
}
