// Miscellaneous.DWT with a CYCCNT read that skips the stock read's cost (K2_BOOT_CYCCNT). The stock read
// (DWT <CreateRegisters>b__4_3) syncs the CPU's time and reads the cycle counter's LimitTimer.Value, which is
// BaseClockSource.GetClockEntry: it commits the clock source's lazy update to that one entry, moves the time elapsed
// since the last full update into every other entry's unaccounted time and may recompute the limits. This read takes
// the same lock and computes the value that commit would give, without committing: the entry's Value plus the
// integer part of (elapsed + its unaccounted time) * Ratio + ValueResiduum, as HandleDirectionAscendingPositiveRatio
// adds it. The counter's limit is 2^64-1 (DWT .ctor), so the wrap that handler also checks is never reached.
// fast false, the default, is the diagnostic: every read returns the stock value and counts and logs a read where the
// two differ. It computes both in one hold of the lock: other threads advance the clock source between reads.
// The members it reflects are private, read from this Renode build's IL, so any other build refuses.
using System;
using System.Collections.Generic;
using System.Linq.Expressions;
using System.Reflection;
using System.Threading;
using Antmicro.Renode.Core;
using Antmicro.Renode.Exceptions;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Timers;
using Antmicro.Renode.Time;
using Antmicro.Renode.Utilities;

namespace Antmicro.Renode.Peripherals.Miscellaneous
{
    public class PureReadDWT : DWT, IDisposable
    {
        public PureReadDWT(IMachine machine, uint frequency, bool fast = false) : base(machine, frequency)
        {
            this.fast = fast;
            Require(Assembly.GetEntryAssembly()?.GetName().Version?.ToString(3) == "1.17.0", "Renode 1.17.0");
            Require(typeof(BaseClockSource).Assembly.GetCustomAttribute<AssemblyInformationalVersionAttribute>()
                ?.InformationalVersion == Infrastructure, $"Infrastructure.dll {Infrastructure}");
            counter = Field<LimitTimer>(typeof(DWT), "cycleCounter", this);
            source = Field<IClockSource>(typeof(LimitTimer), "clockSource", counter) as BaseClockSource;
            Require(counter.GetType() == typeof(LimitTimer) && source?.GetType() == typeof(BaseClockSource),
                "a plain LimitTimer on a plain BaseClockSource");
            var onLimitReached = typeof(LimitTimer).GetMethod("OnLimitReached", BindingFlags.Instance | BindingFlags.NonPublic);
            Require(onLimitReached != null, "LimitTimer.OnLimitReached");
            handler = (Action)Delegate.CreateDelegate(typeof(Action), counter, onLimitReached);
            entries = Field<List<ClockEntry>>(typeof(BaseClockSource), "clockEntries", source);
            unaccounted = Field<List<TimeInterval>>(typeof(BaseClockSource), "unaccountedTimes", source);
            sync = Field<object>(typeof(BaseClockSource), "sync", source);
            inProgress = Field<ThreadLocal<bool>>(typeof(BaseClockSource), "updateAlreadyInProgress", source);
            var elapsedField = typeof(BaseClockSource).GetField("elapsed", BindingFlags.Instance | BindingFlags.NonPublic);
            Require(elapsedField?.FieldType == typeof(TimeInterval), "BaseClockSource.elapsed");
            var parameter = Expression.Parameter(typeof(BaseClockSource));
            elapsed = Expression.Lambda<Func<BaseClockSource, TimeInterval>>(Expression.Field(parameter, elapsedField), parameter).Compile();
            lock(sync)
            {
                index = entries.FindIndex(e => e.Handler == handler);
                Require(index >= 0 && entries[index].Direction == Direction.Ascending && entries[index].Period == ulong.MaxValue,
                    "the cycle counter's clock entry, ascending to 2^64-1");
            }
        }

        public override uint ReadDoubleWord(long offset)
        {
            if(offset != CycleCounterOffset)
            {
                return base.ReadDoubleWord(offset);
            }
            if(machine.SystemBus.TryGetCurrentCPU(out var cpu))
            {
                cpu.SyncTime();
            }
            reads++;
            uint pure, stock = 0;
            ClockEntry entry;
            TimeInterval pending;
            lock(sync)
            {
                pure = (uint)PureValue(out entry, out pending);
                if(!fast)
                {
                    stock = (uint)counter.Value;
                }
            }
            if(pending.Ticks != 0)
            {
                lazy++;
            }
            if(fast)
            {
                return pure;
            }
            if(pure != stock)
            {
                mismatches++;
                this.Log(LogLevel.Warning, "CYCCNT mismatch at {0}: stock 0x{1:X8}, pure 0x{2:X8}; entry Value {3}, "
                    + "ValueResiduum {4}/{5}, Enabled {6}, {7} ticks pending",
                    TimeDomainsManager.Instance.GetEffectiveVirtualTimeStamp().TimeElapsed, stock, pure, entry.Value,
                    entry.ValueResiduum.Numerator, entry.ValueResiduum.Denominator, entry.Enabled, pending.Ticks);
            }
            return stock;
        }

        // the machine is disposed at the end of a run
        public void Dispose()
        {
            this.Log(LogLevel.Info, "{0}: {1} CYCCNT reads, {2} with time pending, {3} mismatches",
                fast ? "fast" : "diagnostic", reads, lazy, mismatches);
        }

        // under sync
        private ulong PureValue(out ClockEntry entry, out TimeInterval pending)
        {
            if(index >= entries.Count || entries[index].Handler != handler)
            {
                index = entries.FindIndex(e => e.Handler == handler);
            }
            entry = entries[index];
            pending = TimeInterval.Empty;
            // GetClockEntry returns the entry as it stands in both cases
            if(!entry.Enabled || inProgress.Value)
            {
                return entry.Value;
            }
            pending = elapsed(source) + unaccounted[index];
            return entry.Value + (pending.Ticks * entry.Ratio + entry.ValueResiduum).Integer;
        }

        private static T Field<T>(Type type, string name, object owner)
        {
            var field = type.GetField(name, BindingFlags.Instance | BindingFlags.NonPublic);
            Require(field?.FieldType == typeof(T), $"{type.Name}.{name}");
            return (T)field.GetValue(owner);
        }

        private static void Require(bool resolved, string what)
        {
            if(!resolved)
            {
                throw new ConstructionException($"PureReadDWT needs {what}, read from the IL of Renode 1.17.0 "
                    + $"(Infrastructure.dll {Infrastructure}); this Renode differs, so it refuses to load");
            }
        }

        private ulong reads;
        private ulong lazy;
        private readonly bool fast;
        private ulong mismatches;
        private int index;
        private readonly LimitTimer counter;
        private readonly BaseClockSource source;
        private readonly Action handler;
        private readonly List<ClockEntry> entries;
        private readonly List<TimeInterval> unaccounted;
        private readonly object sync;
        private readonly ThreadLocal<bool> inProgress;
        private readonly Func<BaseClockSource, TimeInterval> elapsed;

        private const long CycleCounterOffset = 0x4;
        private const string Infrastructure = "1.0.0+cd4b002aac2398994c4a61a34a8b31b5700facf2";
    }
}
