// The motor boards' angle sensor, shaped like MagnTek's MT6826S (data sheet Rev. 1.1; the type is inferred, see
// notes/motor_sensorless_model.md and sensorless_homing.md), on SPI1, mode 3, framed by PA4: read (3), write (6),
// program EEPROM (C).
// Every byte the chip does not drive reads 0xFF, from the board's pull-up. The images take parameter 173 from such a
// byte and read 255, as on a printer (notes/issues/motor_control_wrapper.md).
// The registers begin at the values that the images check for, so nothing is written, as on a board that has started
// once.
// The angle is made up: Offset plus Position in steps (from the CoreXY plant or a bench), 32768 counts for a turn of
// 3200 steps.
// Jump arms a fault: the next 16 reads alternate between Jump counts more and none. 16, because mot0_022 compares two
// samples in one control step of four only.
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.SPI;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class MT6826S : ISPIPeripheral, IGPIOReceiver, System.IDisposable
    {
        public MT6826S()
        {
            Reset();
        }

        public double Position { get; set; }
        public int Offset { get; set; }
        public int Jump
        {
            get { return jump; }
            set
            {
                jump = value;
                burst = BurstReads;
            }
        }
        // one angle read per control step of the image (0xbace): a count of its control-step bodies
        public ulong AngleReads => angleReads;

        public void Dispose()
        {
            this.Log(LogLevel.Info, "{0} angle reads, {1} other reads, {2} register writes, {3} EEPROM programs",
                angleReads, otherReads, writes, programs);
        }

        public void Reset()
        {
            registers = new byte[0x200];
            registers[0x08] = 0x0C;
            registers[0x0D] = 0x01;
            registers[0x0E] = 0x08;
            registers[0x11] = 0x05;
            registers[0x12] = 0xA0;
            registers[0xDA] = 0x01;
            registers[0xEA] = 0x01;
            index = burst = 0;
            angleReads = otherReads = writes = programs = 0;
        }

        public void OnGPIO(int number, bool value)
        {
            if(number == 0 && !value)
            {
                index = 0;
            }
        }

        public byte Transmit(byte data)
        {
            var position = index++;
            if(position == 0)
            {
                command = data >> 4;
                address = (data & 0xF) << 8;
                return HiZ;
            }
            if(position == 1)
            {
                address |= data;
                if(command == Read)
                {
                    if(address == AngleHigh)
                    {
                        angleReads++;
                        angle = Angle();
                    }
                    else
                    {
                        otherReads++;
                    }
                }
                return HiZ;
            }
            var register = address++ & 0x1FF;
            switch(command)
            {
            case Read:
                return register == AngleHigh ? (byte)(angle >> 7) : register == AngleLow ? (byte)((angle & 0x7F) << 1)
                    : registers[register];
            case Write:
                writes++;
                this.Log(LogLevel.Warning, "register 0x{0:X3} written with 0x{1:X2}", register, data);
                registers[register] = data;
                return HiZ;
            case Program:
                programs++;
                this.Log(LogLevel.Warning, "EEPROM program");
                return ProgramAcknowledge;
            }
            this.Log(LogLevel.Warning, "unknown command 0x{0:X}", command);
            return HiZ;
        }

        // frames follow PA4 only: when the SPI controller calls this is not part of the chip's protocol
        public void FinishTransmission()
        {
        }

        // latched at the address byte, so both angle bytes come from one sample
        private int Angle()
        {
            var counts = (long)System.Math.Floor(Position * CountsPerTurn / StepsPerTurn);
            var glitch = 0;
            if(burst > 0)
            {
                glitch = (BurstReads - burst) % 2 == 0 ? jump : 0;  // the burst's first read jumped, then every other
                burst--;
            }
            return (int)(((counts + Offset + glitch) % CountsPerTurn + CountsPerTurn) % CountsPerTurn);
        }

        private byte[] registers;
        private int index;
        private int jump;
        private int burst;
        private int command;
        private int address;
        private int angle;
        private ulong angleReads;
        private ulong otherReads;
        private ulong writes;
        private ulong programs;

        private const int Read = 0x3;
        private const int Write = 0x6;
        private const int Program = 0xC;
        private const int AngleHigh = 0x003;
        private const int AngleLow = 0x004;
        private const byte ProgramAcknowledge = 0x55;
        private const byte HiZ = 0xFF;
        private const int BurstReads = 16;
        private const int CountsPerTurn = 32768;
        private const int StepsPerTurn = 3200;
    }
}
