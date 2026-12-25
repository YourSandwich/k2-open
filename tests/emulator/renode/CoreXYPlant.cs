// The x and y motors' rotors (PlantMotor.cs) and the carriage between its walls, for the stock boards' sensorless
// homing (notes/motor_sensorless_model.md). kin_corexy.c: stepper_x = x + y, stepper_y = x - y; motor x
// (0x81) steps on stepper_y's pins and motor y (0x82) on stepper_x's, each TIM3 counting up while its dir pin is high,
// so stepper_y = +x count and stepper_x = -y count, 0.0125 mm a step. Inputs: 0-3 step and dir of x then y, 4 enable,
// 5-6 the stall lines (each change logged with the carriage); the wiper loads nozzle_mcu's gauge while the carriage is
// on it. It runs at the master time source's sync, every machine stopped, so a run stays deterministic.
using System;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class CoreXYPlant : IGPIOReceiver, IDisposable
    {
        public CoreXYPlant(string motorX, string motorY, string gauge)
        {
            motors = new[] { new PlantMotor(motorX), new PlantMotor(motorY) };
            gaugeMachine = gauge;
            source = EmulationManager.Instance.CurrentEmulation.MasterTimeSource;
            source.SyncHook += OnSync;
        }

        // the carriage at power-on and the walls, in mm: scenario inputs
        public double StartX { get; set; }
        public double StartY { get; set; }
        public double WallXMax { get; set; } = double.PositiveInfinity;
        // the cutter lever's hard stop, Y-independent like WallXMax
        public double WallXMin { get; set; } = double.NegativeInfinity;
        public double WallYMin { get; set; } = double.NegativeInfinity;
        public double WiperXMin { get; set; } = double.PositiveInfinity;
        public double WiperXMax { get; set; }
        public double WiperYMin { get; set; }
        public double WiperYMax { get; set; }
        public int WiperCounts { get; set; }
        public double X => carriageX;
        public double Y => carriageY;
        public long EdgesX => motors[0].Edges;
        public long EdgesY => motors[1].Edges;
        public long CountX => motors[0].Count;
        public long CountY => motors[1].Count;
        public long SkippedX => motors[0].Skipped;
        public long SkippedY => motors[1].Skipped;

        public void Reset()
        {
        }

        public void Dispose()
        {
            source.SyncHook -= OnSync;
            this.Log(LogLevel.Info, "edges x {0} y {1}, TIM3 counts x {2} y {3}, carriage {4:F3} {5:F3} mm, "
                + "skipped x {6} y {7}", EdgesX, EdgesY, CountX, CountY, carriageX, carriageY, SkippedX, SkippedY);
        }

        public void OnGPIO(int number, bool value)
        {
            if(number == Enable)
            {
                enabled = !value;
                return;
            }
            if(number >= StallX)
            {
                LogStall(number == StallX ? "x" : "y", value);
                return;
            }
            var motor = motors[number / 2];
            if(number % 2 == 1)
            {
                motor.DirHigh = value;
                return;
            }
            if(value && !motor.StepHigh)
            {
                motor.Edges += motor.DirHigh ? 1 : -1;
            }
            motor.StepHigh = value;
        }

        private void OnSync(TimeInterval virtualTime)
        {
            var ticks = (long)(virtualTime.Ticks / TickNanoseconds);
            foreach(var motor in motors)
            {
                motor.Follow(enabled);
                for(var tick = lastTick; tick < ticks; tick++)
                {
                    motor.Filter();
                }
            }
            lastTick = ticks;
            // stepper_x = -(motor y's rotor), stepper_y = +(motor x's); the carriage from both, clamped, and the rotors
            // back from it
            (referenceX, referenceY) = Carriage(motors[0].Rotor, motors[1].Rotor);
            carriageX = Math.Max(Math.Min(referenceX, WallXMax), WallXMin);
            carriageY = Math.Max(referenceY, WallYMin);
            motors[0].Encoder.Position = (carriageX - carriageY - StartX + StartY) / MillimetresPerStep;
            motors[1].Encoder.Position = (StartX + StartY - carriageX - carriageY) / MillimetresPerStep;
            var wiping = carriageX >= WiperXMin && carriageX <= WiperXMax && carriageY >= WiperYMin
                && carriageY <= WiperYMax;
            if(wiping != onWiper)
            {
                onWiper = wiping;
                Gauge().Load = wiping ? WiperCounts : 0;
                this.Log(LogLevel.Info, "wiper {0}: carriage {1:F4} {2:F4} mm", wiping ? "on" : "off", carriageX,
                    carriageY);
            }
        }

        private CS1237 Gauge()
        {
            if(gauge == null && !(EmulationManager.Instance.CurrentEmulation.TryGetMachineByName(gaugeMachine,
                out var machine) && machine.TryGetByName("sysbus.gpioPortB.cs1237", out gauge)))
            {
                throw new InvalidOperationException($"no strain gauge on {gaugeMachine}");
            }
            return gauge;
        }

        private (double, double) Carriage(double x, double y)
        {
            var a = (StartX + StartY) / MillimetresPerStep - y;
            var b = (StartX - StartY) / MillimetresPerStep + x;
            return ((a + b) / 2 * MillimetresPerStep, (a - b) / 2 * MillimetresPerStep);
        }

        private void LogStall(string line, bool value)
        {
            var (commandedX, commandedY) = Carriage(motors[0].Target, motors[1].Target);
            this.Log(LogLevel.Info, "stall {0} {1}: carriage {2:F4} {3:F4} mm; steps past the X wall {4:F1} / {5:F1},"
                + " past the Y wall {6:F1} / {7:F1} (reference / commanded)", line, value ? "high" : "low", carriageX,
                carriageY, (referenceX - WallXMax) / MillimetresPerStep, (commandedX - WallXMax) / MillimetresPerStep,
                (WallYMin - referenceY) / MillimetresPerStep, (WallYMin - commandedY) / MillimetresPerStep);
        }

        private long lastTick;
        private bool enabled;
        private bool onWiper;
        private CS1237 gauge;
        private double carriageX;
        private double carriageY;
        private double referenceX;
        private double referenceY;

        private readonly PlantMotor[] motors;
        private readonly string gaugeMachine;
        private readonly TimeSourceBase source;

        private const int Enable = 4;
        private const int StallX = 5;
        private const double TickNanoseconds = 35000;
        private const double MillimetresPerStep = 40.0 / 3200;
    }
}
