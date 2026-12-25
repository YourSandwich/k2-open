// The toolhead's cutter lever (tests/emulator/models.md) on nozzle_mcu: its hall switch and its blade, both following the
// carriage X of the CoreXY plant on mcu (CoreXYPlant.cs), whose WallXMin is the lever's hard stop. The switch output,
// nozzle_mcu's PB9, reads high, the blade away from its rest, while X <= SwitchX; each crossing of BladeX towards the
// stop raises BladeCrossed with its virtual time in seconds, the cut that the filament model takes. Like the plant it
// runs at the master time source's sync, every machine stopped, after the plant's own sync, which subscribed first.
using System;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class CutterLever : IGPIOReceiver, IDisposable
    {
        public CutterLever(string plantMachine)
        {
            this.plantMachine = plantMachine;
            Switch = new GPIO();
            source = EmulationManager.Instance.CurrentEmulation.MasterTimeSource;
            source.SyncHook += OnSync;
        }

        public GPIO Switch { get; }

        // the carriage X at which the switch reads pressed and the blade crosses the filament, in mm: scenario inputs
        public double SwitchX { get; set; } = double.NegativeInfinity;
        public double BladeX { get; set; } = double.NegativeInfinity;

        public event Action<double> BladeCrossed;

        public void OnGPIO(int number, bool value)
        {
        }

        public void Reset()
        {
            Switch.Unset();
        }

        public void Dispose()
        {
            source.SyncHook -= OnSync;
            this.Log(LogLevel.Info, "{0} presses, {1} cuts", presses, cuts);
        }

        private void OnSync(TimeInterval virtualTime)
        {
            if(plant == null)
            {
                if(!EmulationManager.Instance.CurrentEmulation.TryGetMachineByName(plantMachine, out var machine)
                    || !machine.TryGetByName("sysbus.gpioPortB.plant", out plant))
                {
                    throw new InvalidOperationException($"no CoreXY plant on {plantMachine}");
                }
                beyondBlade = plant.X <= BladeX;
            }
            var seconds = virtualTime.Ticks / 1e9;
            var x = plant.X;
            var pressed = x <= SwitchX;
            if(pressed != Switch.IsSet)
            {
                Switch.Set(pressed);
                presses += pressed ? 1 : 0;
                this.Log(LogLevel.Info, "switch {0} at virtual {1:F6} s, X {2:F3}", pressed ? "pressed" : "released",
                    seconds, x);
            }
            var beyond = x <= BladeX;
            if(beyond && !beyondBlade)
            {
                cuts++;
                this.Log(LogLevel.Info, "blade crosses the filament at virtual {0:F6} s, X {1:F3}", seconds, x);
                BladeCrossed?.Invoke(seconds);
            }
            beyondBlade = beyond;
        }

        private CoreXYPlant plant;
        private bool beyondBlade;
        private long presses;
        private long cuts;

        private readonly string plantMachine;
        private readonly TimeSourceBase source;
    }
}
