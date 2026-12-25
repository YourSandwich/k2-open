// The host PTY terminal of a board behind rs485_bus.py. Each chunk the relay forwards comes behind a
// header (an idle flag, a 16-bit length; rs485_bus.py) and reaches the UART in one time-domain event, so
// its bytes go on the line back to back. A chunk with the idle flag starts no earlier than two frame times
// after the previous chunk's last byte: one idle frame between frames, as a line has between senders (CH32
// RM 18.2), and one more so the UART's IDLE has fired before the next start bit. Renode 1.17's
// UartPtyTerminal reads one byte per read() (AntShell StreamIOSource.Read), posts one event per byte
// (BackendTerminal.WriteToUART), and a host byte enters at the machine's current virtual time, so a
// stalled reader or emulation thread could split one frame or fuse two.
using System;
using System.Collections.Generic;
using System.IO;
using System.Threading;
using Antmicro.Renode.Core;
using Antmicro.Renode.Peripherals;
using Antmicro.Renode.Peripherals.UART;
using Antmicro.Renode.Time;
using Antmicro.Renode.Utilities;

namespace Antmicro.Renode.Backends.Terminals
{
    public static class BlockPtyTerminalExtensions
    {
        public static void CreateBlockPtyTerminal(this Emulation emulation, string name, string link)
        {
            emulation.ExternalsManager.AddExternal(new BlockPtyTerminal(link), name);
        }
    }

    public class BlockPtyTerminal : BackendTerminal, IDisposable
    {
        public BlockPtyTerminal(string link)
        {
            this.link = link;
            pty = new PtyUnixStream();
            File.CreateSymbolicLink(link, pty.SlaveName);
            new Thread(ReadLoop) { IsBackground = true, Name = "BlockPtyTerminal " + link }.Start();
        }

        public override void AttachTo(IUART uart)
        {
            base.AttachTo(uart);
            machine = uart.GetMachine();
            this.uart = uart;
        }

        public override void WriteChar(byte value)
        {
            pty.WriteByte(value);
        }

        public void Dispose()
        {
            disposed = true;
            File.Delete(link);
            pty.Dispose();
        }

        private void ReadLoop()
        {
            var buffer = new byte[4096];
            var held = new List<byte>();
            while(!disposed)
            {
                int count;
                try
                {
                    count = pty.Read(buffer, 0, buffer.Length);
                }
                catch(IOException)
                {
                    // no slave side open (EIO): wait for the next opener
                    Thread.Sleep(50);
                    continue;
                }
                held.AddRange(new ArraySegment<byte>(buffer, 0, count));
                var chunks = new List<(bool Idle, byte[] Bytes)>();
                while(held.Count >= 3 && held.Count >= 3 + (held[1] | held[2] << 8))
                {
                    var length = held[1] | held[2] << 8;
                    chunks.Add((held[0] != 0, held.GetRange(3, length).ToArray()));
                    held.RemoveRange(0, 3 + length);
                }
                if(uart != null && chunks.Count > 0)
                {
                    machine.HandleTimeDomainEvent(Deliver, chunks, TimeDomainsManager.Instance.GetEffectiveVirtualTimeStamp());
                }
            }
        }

        private void Deliver(List<(bool Idle, byte[] Bytes)> chunks)
        {
            foreach(var (idle, bytes) in chunks)
            {
                var now = machine.LocalTimeSource.ElapsedVirtualTime;
                if(uart.BaudRate == 0)
                {
                    Write(bytes);
                    continue;
                }
                var frame = TimeInterval.FromMicroseconds(10UL * 1000000 / uart.BaudRate);
                var start = idle && lineFree > now ? lineFree : now;
                lineEnd = (lineEnd > start ? lineEnd : start) + TimeInterval.FromTicks(frame.Ticks * (ulong)bytes.Length);
                lineFree = lineEnd + frame + frame;
                if(start == now)
                {
                    Write(bytes);
                }
                else
                {
                    machine.ScheduleAction(start - now, _ => Write(bytes));
                }
            }
        }

        private void Write(byte[] bytes)
        {
            foreach(var value in bytes)
            {
                uart.WriteChar(value);
            }
        }

        private readonly string link;
        private readonly PtyUnixStream pty;
        private volatile bool disposed;
        private TimeInterval lineEnd;
        private TimeInterval lineFree;
        private IMachine machine;
        private IUART uart;
    }
}
