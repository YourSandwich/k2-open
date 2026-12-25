// What Renode's RISC-V CPU lacks of the QingKe V4 core (manual V1.5): the XW compressed loads and stores (encodings
// from LLVM's RISCVInstrInfoXwch.td), the registers gintenr, intsyscr and corecfgr, the hidden register stack at
// interrupts and their nesting.
// Nesting keeps the interrupted level's mepc, mcause and mstatus as well and gives them back after its mret. The manual
// is silent on it, but the images' handlers save none of them, so the hardware must. Levels deeper than PMTCFG allows
// get no restore.
// Not as in the chip: a handler nests only once it sets MIE itself, exceptions go to mtvec without the vector table,
// and main runs in Machine mode, because in User mode the emulator takes interrupts whatever MIE says.
// As a peripheral it is a window on the vector table: QingKe finds its handlers under mtvec, Renode's CLIC under mtvt,
// which it aligns to 64 bytes. So mtvt points here, and reads go on to mtvec's table.
using System.Collections.Generic;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;

namespace Antmicro.Renode.Peripherals.CPU
{
    public class QingKeCore : IDoubleWordPeripheral, IKnownSize
    {
        public QingKeCore(IMachine machine, RiscV32 cpu, ulong clicAddress)
        {
            this.cpu = cpu;
            this.clicAddress = clicAddress;
            bus = machine.SystemBus;
            cpu.InstallCustomInstruction("001xxxxxxxxxxx00", op => Load(op, Compact(op), CompactByteOffset(op), 1), "qk.c.lbu");
            cpu.InstallCustomInstruction("101xxxxxxxxxxx00", op => Store(op, Compact(op), CompactByteOffset(op), 1), "qk.c.sb");
            cpu.InstallCustomInstruction("001xxxxxxxxxxx10", op => Load(op, Compact(op), CompactHalfOffset(op), 2), "qk.c.lhu");
            cpu.InstallCustomInstruction("101xxxxxxxxxxx10", op => Store(op, Compact(op), CompactHalfOffset(op), 2), "qk.c.sh");
            cpu.InstallCustomInstruction("10000xxxx00xxx00", op => Load(op, StackPointer, op >> 7 & 15, 1), "qk.c.lbusp");
            cpu.InstallCustomInstruction("10000xxxx10xxx00", op => Store(op, StackPointer, op >> 7 & 15, 1), "qk.c.sbsp");
            cpu.InstallCustomInstruction("10000xxxx01xxx00", op => Load(op, StackPointer, StackHalfOffset(op), 2), "qk.c.lhusp");
            cpu.InstallCustomInstruction("10000xxxx11xxx00", op => Store(op, StackPointer, StackHalfOffset(op), 2), "qk.c.shsp");
            cpu.RegisterCSR(0x800, () => cpu.MSTATUS.RawValue & MieMpie, value => cpu.MSTATUS = cpu.MSTATUS.RawValue & ~MieMpie | value & MieMpie, "gintenr");
            cpu.RegisterCSR(0x804, () => intsyscr, WriteIntsyscr, "intsyscr");
            cpu.RegisterCSR(0xBC0, () => corecfgr, value => corecfgr = value, "corecfgr");
            // tlib calls the begin hook before it writes mepc, mcause and mstatus, and the end hook after mret has
            // taken its return PC (antmicro/tlib arch/riscv helper.c do_interrupt, op_helper.c helper_mret)
            cpu.AddHookAtInterruptBegin(Enter);
            cpu.AddHookAtInterruptEnd(_ => Leave());
        }

        public long Size => 0x400;

        public void Reset()
        {
            levels.Clear();
            unrestored = 0;
            intsyscr = corecfgr = 0;
        }

        public uint ReadDoubleWord(long offset)
        {
            return bus.ReadDoubleWord((cpu.MTVEC.RawValue & ~3UL) + (ulong)offset);
        }

        public void WriteDoubleWord(long offset, uint value)
        {
            this.LogUnhandledWrite(offset, value);
        }

        private void Load(ulong op, int baseRegister, ulong offset, int size)
        {
            var address = Address(baseRegister, offset);
            cpu.SetRegister(Compact(op, 2), size == 1 ? bus.ReadByte(address) : (ulong)bus.ReadWord(address));
        }

        private void Store(ulong op, int baseRegister, ulong offset, int size)
        {
            var address = Address(baseRegister, offset);
            var value = cpu.GetRegister(Compact(op, 2)).RawValue;
            if(size == 1)
            {
                bus.WriteByte(address, (byte)value);
            }
            else
            {
                bus.WriteWord(address, (ushort)value);
            }
        }

        private ulong Address(int baseRegister, ulong offset)
        {
            return cpu.GetRegister(baseRegister).RawValue + offset & 0xFFFFFFFF;
        }

        private ulong[] SaveCallerSaved()
        {
            var values = new ulong[CallerSaved.Length];
            for(var i = 0; i < CallerSaved.Length; i++)
            {
                values[i] = cpu.GetRegister(CallerSaved[i]).RawValue;
            }
            return values;
        }

        private void Enter(ulong index)
        {
            var depth = (intsyscr & NestingEnable) != 0 ? 1 << (int)(intsyscr >> 2 & 3) : 1;
            if(levels.Count >= depth)
            {
                unrestored++;
                this.Log(LogLevel.Error, "trap 0x{0:X} at PC 0x{1:X} nests deeper than {2} levels: its mret restores nothing",
                    index, cpu.PC.RawValue, depth);
                return;
            }
            levels.Push(new Level((intsyscr & HardwareStackEnable) != 0 ? SaveCallerSaved() : null, cpu.MEPC.RawValue,
                cpu.MCAUSE.RawValue, cpu.MSTATUS.RawValue & MppMpie));
        }

        private void Leave()
        {
            if(unrestored > 0)
            {
                unrestored--;
                return;
            }
            // the startup code's mret into main has no interrupt behind it
            if(levels.Count == 0)
            {
                return;
            }
            var level = levels.Pop();
            for(var i = 0; level.Registers != null && i < CallerSaved.Length; i++)
            {
                cpu.SetRegister(CallerSaved[i], level.Registers[i]);
            }
            cpu.MEPC = level.Mepc;
            cpu.MCAUSE = level.Mcause;
            cpu.MSTATUS = cpu.MSTATUS.RawValue & ~MppMpie | level.MppMpie;
        }

        private void WriteIntsyscr(ulong value)
        {
            intsyscr = value;
            var preemptionBits = (value & NestingEnable) != 0 ? value >> 2 & 3 : 0;
            bus.WriteByte(clicAddress, (byte)(preemptionBits << 1));
        }

        private static int Compact(ulong op, int shift = 7) => 8 + (int)(op >> shift & 7);
        private static ulong CompactByteOffset(ulong op) => (op >> 12 & 1) | (op >> 10 & 3) << 3 | (op >> 5 & 3) << 1;
        private static ulong CompactHalfOffset(ulong op) => (op >> 10 & 7) << 3 | (op >> 5 & 3) << 1;
        private static ulong StackHalfOffset(ulong op) => (op >> 8 & 7) << 1 | (op >> 7 & 1) << 4;

        private ulong intsyscr;
        private ulong corecfgr;
        private int unrestored;

        private readonly Stack<Level> levels = new Stack<Level>();
        private readonly RiscV32 cpu;
        private readonly IBusController bus;
        private readonly ulong clicAddress;

        private const int StackPointer = 2;
        private const ulong MieMpie = 0x88;
        private const ulong HardwareStackEnable = 1;
        private const ulong NestingEnable = 2;
        private const ulong MppMpie = 0x1880;
        private static readonly int[] CallerSaved = { 1, 5, 6, 7, 10, 11, 12, 13, 14, 15, 16, 17, 28, 29, 30, 31 };

        private struct Level
        {
            public Level(ulong[] registers, ulong mepc, ulong mcause, ulong mppMpie)
            {
                Registers = registers;
                Mepc = mepc;
                Mcause = mcause;
                MppMpie = mppMpie;
            }

            public readonly ulong[] Registers;
            public readonly ulong Mepc;
            public readonly ulong Mcause;
            public readonly ulong MppMpie;
        }
    }
}
