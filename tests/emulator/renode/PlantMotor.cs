// A motor board's rotor for the plants (CoreXYPlant.cs, ZPlant.cs): it follows the board's TIM3 count through the
// image's reference filter (Han's tracking differentiator, 0x9b40 and 0x905c: 35 us ticks, h = 20 ticks,
// r = (2pi 1000)^2 x 0.76947 rad/s^2), holding the steps counted while the board is disabled.
using System;
using Antmicro.Renode.Core;
using Antmicro.Renode.Peripherals.Timers;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class PlantMotor
    {
        public PlantMotor(string machine)
        {
            this.machine = machine;
        }

        public long Edges { get; set; }
        public long Count { get; private set; }
        public long Skipped => timer?.SkippedEdges ?? 0;
        public bool DirHigh { get; set; }
        public bool StepHigh { get; set; }
        public double Rotor => theta / RadiansPerStep;
        public long Target => Count - held;

        public MT6826S Encoder { get; private set; }

        public void Follow(bool enabled)
        {
            Resolve();
            var delta = timer.ExternalEdges - Count;
            Count = timer.ExternalEdges;
            if(!enabled)
            {
                held += delta;
            }
        }

        // 0x9b40: e = theta - x, u = fhan(e, w), theta += w dt, w += u dt
        public void Filter()
        {
            var e = theta - Target * RadiansPerStep;
            var y = e + H * omega;
            var a = Math.Abs(y) > D0 ? omega + (Math.Sqrt(D * D + 8 * R * Math.Abs(y)) - D) / 2 * Math.Sign(y)
                : omega + y / H;
            var u = Math.Abs(a) > D ? -R * Math.Sign(a) : -a / H;
            theta += omega * Dt;
            omega += u * Dt;
        }

        private void Resolve()
        {
            if(timer != null)
            {
                return;
            }
            if(!EmulationManager.Instance.CurrentEmulation.TryGetMachineByName(machine, out var found)
                || !found.TryGetByName("sysbus.spi1.encoder", out MT6826S encoder)
                || !found.TryGetByName("sysbus.tim3", out timer))
            {
                throw new InvalidOperationException($"no motor board {machine} with an encoder and tim3");
            }
            Encoder = encoder;
        }

        private long held;
        private double theta;
        private double omega;
        private CH32Timer timer;
        private readonly string machine;

        private const double Dt = 35e-6;
        private const double H = 20 * Dt;
        private static readonly double R = Math.Pow(2 * Math.PI * 1000, 2) * 0.7694675326347351;
        private static readonly double D = R * H;
        private static readonly double D0 = H * D;
        private static readonly double RadiansPerStep = 2 * Math.PI / 3200;
    }
}
