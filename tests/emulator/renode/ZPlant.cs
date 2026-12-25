// The z and z1 rotors (PlantMotor.cs) for the stock Z boards 0x83 and 0x84: each follows its own board's TIM3 count
// while PA9 is low and turns its own encoder, with no walls and no coupling. Per board it keeps |ctrl+0x124| (the
// position error, rad) at its maximum before and after the first PA9 low edge, and logs the mode word sys+0x32 at its
// first read and each change (notes/sensorless_homing.md, Stall mode and output), and each change of
// d = edges - (TIM3 count + skipped) with TIM3's CTLR1 and CCER. Inputs: 0-3 step and dir of z then z1, 4 enable,
// 5-6 the stall lines. It runs at the master time source's sync, every machine stopped.
using System;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class ZPlant : IGPIOReceiver, IDisposable
    {
        public ZPlant(string motorZ, string motorZ1)
        {
            machines = new[] { motorZ, motorZ1 };
            motors = new[] { new PlantMotor(motorZ), new PlantMotor(motorZ1) };
            source = EmulationManager.Instance.CurrentEmulation.MasterTimeSource;
            source.SyncHook += OnSync;
        }

        public void Reset()
        {
        }

        public void Dispose()
        {
            source.SyncHook -= OnSync;
            for(var i = 0; i < motors.Length; i++)
            {
                var motor = motors[i];
                this.Log(LogLevel.Info, "{0}: edges {1}, TIM3 count {2}, skipped {3}, held {4}, rotor {5:F4}, "
                    + "target {6}, {7:F6} s since its last edge, first enable at {8:F6} s, |ctrl+0x124| before it "
                    + "{9:G6} rad at {10:F6} s over {11} syncs, after it {12:G6} rad at {13:F6} s over {14} syncs, "
                    + "mode {15}",
                    Labels[i], motor.Edges, motor.Count, motor.Skipped, motor.Count - motor.Target, motor.Rotor,
                    motor.Target, now - lastEdge[i], firstEnable, maxError[i, 0], maxAt[i, 0], reads[i, 0],
                    maxError[i, 1], maxAt[i, 1], reads[i, 1], mode[i]);
            }
        }

        public void OnGPIO(int number, bool value)
        {
            if(number == Enable)
            {
                if(!value && enableHigh && double.IsNaN(firstEnable))
                {
                    firstEnable = now;
                }
                enableHigh = value;
                enabled = !value;
                return;
            }
            if(number >= StallZ)
            {
                var stalled = motors[number - StallZ];
                this.Log(LogLevel.Info, "stall {0} {1} at {2:F6} s: rotor {3:F4}, target {4}", Labels[number - StallZ],
                    value ? "high" : "low", now, stalled.Rotor, stalled.Target);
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
                lastEdge[number / 2] = now;
            }
            motor.StepHigh = value;
            lastStep[number / 2] = now;
        }

        private void OnSync(TimeInterval virtualTime)
        {
            now = virtualTime.TotalSeconds;
            var ticks = (long)(virtualTime.Ticks / TickNanoseconds);
            var span = double.IsNaN(firstEnable) ? 0 : 1;
            for(var i = 0; i < motors.Length; i++)
            {
                var motor = motors[i];
                motor.Follow(enabled);
                for(var tick = lastTick; tick < ticks; tick++)
                {
                    motor.Filter();
                }
                motor.Encoder.Position = motor.Rotor;
                var bus = Bus(i);
                var error = BitConverter.UInt32BitsToSingle(bus.ReadDoubleWord(ErrorAddress));
                if(float.IsNaN(error) || Math.Abs(error) > maxError[i, span])
                {
                    maxError[i, span] = Math.Abs(error);
                    maxAt[i, span] = now;
                }
                reads[i, span]++;
                int read = bus.ReadWord(ModeAddress);
                if(read != mode[i])
                {
                    this.Log(LogLevel.Info, "mode {0} {1} at {2:F6} s, last read at {3:F6} s", Labels[i], read, now,
                        lastSync);
                    mode[i] = read;
                }
                var d = motor.Edges - (motor.Count + motor.Skipped);
                if(d != gaps[i] && lastStep[i] < lastSync)
                {
                    this.Log(LogLevel.Info, "conservation {0} d {1} at {2:F6} s: edges {3}, TIM3 count {4}, "
                        + "skipped {5}, plant dir {6}, step {7}, CTLR1 0x{8:X4}, CCER 0x{9:X4}", Labels[i], d, now,
                        motor.Edges, motor.Count, motor.Skipped, motor.DirHigh ? "high" : "low",
                        motor.StepHigh ? "high" : "low", bus.ReadWord(Tim3Ctlr1Address), bus.ReadWord(Tim3CcerAddress));
                    gaps[i] = d;
                }
            }
            lastTick = ticks;
            lastSync = now;
        }

        private IBusController Bus(int i)
        {
            if(buses[i] != null)
            {
                return buses[i];
            }
            if(!EmulationManager.Instance.CurrentEmulation.TryGetMachineByName(machines[i], out var machine))
            {
                throw new InvalidOperationException($"no motor board {machines[i]}");
            }
            return buses[i] = machine.SystemBus;
        }

        private long lastTick;
        private bool enabled;
        private bool enableHigh;
        private double now;
        // the sync before: a stall edge in the mode write's quantum is stamped with it or the next, by delivery order
        private double lastSync = -1;
        private double firstEnable = double.NaN;

        private readonly string[] machines;
        private readonly PlantMotor[] motors;
        private readonly IBusController[] buses = new IBusController[2];
        private readonly double[] lastEdge = new double[2];
        // a board's TIM3 takes mcu's step changes at the next quantum, so d waits until the last change is a sync old
        private readonly double[] lastStep = new double[2];
        private readonly long[] gaps = new long[2];
        private readonly int[] mode = { -1, -1 };  // no read: each board's first read is logged too
        private readonly double[,] maxError = new double[2, 2];
        private readonly double[,] maxAt = { { double.NaN, double.NaN }, { double.NaN, double.NaN } };
        private readonly long[,] reads = new long[2, 2];
        private readonly TimeSourceBase source;

        private static readonly string[] Labels = { "z", "z1" };

        private const int Enable = 4;
        private const int StallZ = 5;
        private const ulong ErrorAddress = 0x20000124;
        private const ulong ModeAddress = 0x20001eca;
        private const ulong Tim3Ctlr1Address = 0x40000400;
        private const ulong Tim3CcerAddress = 0x40000420;
        private const double TickNanoseconds = 35000;
    }
}
