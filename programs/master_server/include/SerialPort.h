/* master-server's Control/SerialPort.c: the serial gcode port and its uevent listener, as PrintControl.c calls them
 * (0xa24f8 opens it and starts SerialRecv and CUSBListener; the gcode send writes). Names are ours (stock is
 * stripped). */
#ifndef SERIALPORT_H
#define SERIALPORT_H

#include <stddef.h>
#include <sys/types.h>

ssize_t SerialPortRead(void *buf, ssize_t *len);
ssize_t SerialPortWrite(const void *buf, ssize_t len);
int SerialPortGetFd(void);
int SerialPortOpen(void);
int SerialPortUsbListener(void);

#endif
