// CH32 ADC1 and ADC2 (CH32 RM V2.5, chapter 12), one model since dual mode couples them; ADC2 is at
// +0x400. Conversions complete at once. CTLR2 (12.3.3): CAL/RSTCAL (bits 2/3) clear at once; JSWSTART
// (bit 21) with JEXTSEL 111 (bits 14:12) converts the injected group, and in ADC1 with DUALMOD (CTLR1
// bits 19:16) 0001 or 0101 ADC2's group too (12.2.7); SWSTART (bit 22) with EXTSEL 111 (bits 19:17), or
// ADON written 1 again, converts regular rank 1 (RSQR3 bits 4:0). Injected rank k of JL+1 (ISQR,
// 12.3.12) lands in IDATARk as input minus IOFRk (12.3.6, 12.3.13); JEOC/JSTRT/EOC (STATR bits 2/3/1)
// or EOC/STRT (bits 1/4) set, cleared by writing 0 (12.3.1), EOC also by reading RDATAR. Right
// alignment only. The reserved offsets 0x100+4*ch of each ADC hold the scenario's channel inputs.
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;

namespace Antmicro.Renode.Peripherals.Analog
{
    public class CH32ADC : IDoubleWordPeripheral, IKnownSize
    {
        public long Size => 0x800;

        public void Reset()
        {
            System.Array.Clear(registers, 0, registers.Length);
        }

        public uint ReadDoubleWord(long offset)
        {
            var value = registers[offset / 4];
            if((offset & 0x3FF) == RegularData)
            {
                registers[(offset & 0x400) / 4] &= ~EndOfConversion;
            }
            return value;
        }

        public void WriteDoubleWord(long offset, uint value)
        {
            var adc = offset & 0x400;
            switch(offset & 0x3FF)
            {
            case Status: registers[adc / 4] &= value; break;
            case Control2: WriteControl2(adc, value); break;
            default: registers[offset / 4] = value; break;
            }
        }

        private void WriteControl2(long adc, uint value)
        {
            var old = this[adc, Control2];
            this[adc, Control2] = value & ~(SoftwareStart | InjectedSoftwareStart | Calibrate | ResetCalibration);
            if((value & InjectedSoftwareStart) != 0 && (value & 0x7000) == 0x7000)
            {
                ConvertInjected(adc);
                var dualMode = this[0, Control1] >> 16 & 0xF;
                if(adc == 0 && (dualMode == 1 || dualMode == 5))
                {
                    ConvertInjected(0x400);
                }
            }
            if((value & SoftwareStart) != 0 && (value & 0xE0000) == 0xE0000 || (old & 1) != 0 && value == old)
            {
                this[adc, RegularData] = Input(adc, this[adc, RegularSequence3] & 0x1F);
                this[adc, Status] |= EndOfConversion | RegularStarted;
            }
            if((value & LeftAlignment) != 0)
            {
                this.Log(LogLevel.Warning, "left alignment not modelled (CTLR2 0x{0:X})", value);
            }
        }

        private void ConvertInjected(long adc)
        {
            var sequence = this[adc, InjectedSequence];
            var length = (int)(sequence >> 20 & 3) + 1;
            for(var rank = 0; rank < length; rank++)
            {
                var channel = sequence >> (5 * (4 - length + rank)) & 0x1F;
                this[adc, InjectedData + 4 * rank] = Input(adc, channel) - this[adc, InjectedOffset + 4 * rank] & 0xFFFF;
            }
            this[adc, Status] |= EndOfConversion | InjectedEndOfConversion | InjectedStarted;
        }

        private uint Input(long adc, uint channel) => this[adc, Inputs + 4 * channel];

        private uint this[long adc, long register]
        {
            get => registers[(adc + register) / 4];
            set => registers[(adc + register) / 4] = value;
        }

        private readonly uint[] registers = new uint[0x800 / 4];

        private const long Status = 0x00;
        private const long Control1 = 0x04;
        private const long Control2 = 0x08;
        private const long InjectedOffset = 0x14;
        private const long RegularSequence3 = 0x34;
        private const long InjectedSequence = 0x38;
        private const long InjectedData = 0x3C;
        private const long RegularData = 0x4C;
        private const long Inputs = 0x100;
        private const uint EndOfConversion = 1u << 1;
        private const uint InjectedEndOfConversion = 1u << 2;
        private const uint InjectedStarted = 1u << 3;
        private const uint RegularStarted = 1u << 4;
        private const uint Calibrate = 1u << 2;
        private const uint ResetCalibration = 1u << 3;
        private const uint LeftAlignment = 1u << 11;
        private const uint InjectedSoftwareStart = 1u << 21;
        private const uint SoftwareStart = 1u << 22;
    }
}
