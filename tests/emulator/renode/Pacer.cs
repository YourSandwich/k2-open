// Holds the emulation's virtual time to at most ratio of host time (K2_BOOT_PACE, tests/emulator/time.md). The master
// time source calls its SyncHook once per quantum with every machine stopped (TimeSourceBase.ExecuteSyncPhase); there
// the handler sleeps until host time reaches the previous due time plus the virtual time since, divided by ratio.
// Behind that due time it does not sleep and takes now as the new due time, so a slow phase is never caught up
// afterwards:
// the virtual rate stays at most ratio throughout. Every virtual second it logs how many syncs were behind.
// Registered on a GPIO port only to live and be disposed with its machine: it has no bus address.
using System;
using System.Diagnostics;
using System.Threading;
using Antmicro.Renode.Core;
using Antmicro.Renode.Exceptions;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.Miscellaneous
{
    public class Pacer : IGPIOReceiver, IDisposable
    {
        public Pacer(double ratio)
        {
            if(!(ratio > 0 && ratio <= 1))
            {
                throw new ConstructionException($"Pacer ratio {ratio} is not in (0, 1]");
            }
            this.ratio = ratio;
            source = EmulationManager.Instance.CurrentEmulation.MasterTimeSource;
            source.SyncHook += OnSync;
        }

        public void OnGPIO(int number, bool value)
        {
        }

        public void Reset()
        {
        }

        public void Dispose()
        {
            source.SyncHook -= OnSync;
            this.Log(LogLevel.Info, "ratio {0}: {1} syncs, {2} slept for {3:F1} s in all, {4} behind; {5:F3} virtual s "
                + "over {6:F3} host s", ratio, syncs, slept, sleptSeconds, behind, lastVirtual - firstVirtual,
                host.Elapsed.TotalSeconds - firstHost);
        }

        private void OnSync(TimeInterval virtualTime)
        {
            var now = host.Elapsed.TotalSeconds;
            var virtualSeconds = virtualTime.Ticks / 1e9;
            if(syncs++ == 0)
            {
                due = firstHost = now;
                lastVirtual = firstVirtual = reported = virtualSeconds;
                return;
            }
            due += (virtualSeconds - lastVirtual) / ratio;
            lastVirtual = virtualSeconds;
            var ahead = due - now;
            if(ahead > MinimumSleep)
            {
                Thread.Sleep(TimeSpan.FromSeconds(ahead));
                slept++;
                sleptSeconds += host.Elapsed.TotalSeconds - now;
            }
            else if(ahead < 0)
            {
                due = now;
                behind++;
                windowBehind++;
            }
            windowSyncs++;
            if(virtualSeconds - reported >= 1)
            {
                this.Log(LogLevel.Info, "virtual {0:F1} s, host {1:F1} s: {2} of {3} syncs behind", virtualSeconds,
                    now - firstHost, windowBehind, windowSyncs);
                reported = virtualSeconds;
                windowBehind = windowSyncs = 0;
            }
        }

        private double due;
        private double firstHost;
        private double firstVirtual;
        private double lastVirtual;
        private double reported;
        private double sleptSeconds;
        private ulong syncs;
        private ulong slept;
        private ulong behind;
        private ulong windowSyncs;
        private ulong windowBehind;
        private readonly double ratio;
        private readonly TimeSourceBase source;
        private readonly Stopwatch host = Stopwatch.StartNew();

        // Thread.Sleep's granularity: shorter leads wait for the next sync
        private const double MinimumSleep = 0.001;
    }
}
