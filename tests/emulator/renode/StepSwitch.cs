// One of the main board's Z photoelectric switches (z_align, notes/z_align_mcu_firmware.md) as a harness
// input. It reads clear, high (config_z_align_add zes_untrig=1), until its motor has stepped TriggerSteps towards it,
// counted from boot, and triggered, low, from there on. Input 0 is the motor's step pin, a step per rising edge; input
// 1 its dir pin, read at every step: high moves towards the switch (zd_up=0 is the level that moves away, printer.cfg
// [z_align]). The firmware toggles dir rather than writing it, and other code drives the same pins, so no direction is
// assumed.
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class StepSwitch : IGPIOReceiver, System.IDisposable
    {
        public StepSwitch()
        {
            Switch = new GPIO();
            Reset();
        }

        public GPIO Switch { get; }

        public long TriggerSteps
        {
            get => trigger;
            set
            {
                trigger = value;
                Update();
            }
        }

        public void Reset()
        {
            steps = 0;
            towards = false;
            Update();
        }

        public void OnGPIO(int number, bool value)
        {
            if(number == 1)
            {
                towards = value;
            }
            else if(value)
            {
                steps += towards ? 1 : -1;
                Update();
            }
        }

        // the machine is disposed at the end of a run
        public void Dispose()
        {
            this.Log(LogLevel.Info, "{0} steps from boot, triggering at {1}", steps, trigger);
        }

        private void Update()
        {
            Switch.Set(steps < trigger);
        }

        private long steps;
        private long trigger;
        private bool towards;
    }
}
