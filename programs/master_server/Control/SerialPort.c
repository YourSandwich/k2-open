/* The serial gcode port of master-server 1.1.7.0 and 1.1.8.0 (Control/SerialPort.c), 1:1 reference: a 115200 8N1 port
 * and a netlink uevent listener that reopens it. Stock's build left the device name empty, and no caller starts any
 * of it. */
#include "SerialPort.h"

#include <fcntl.h>
#include <linux/netlink.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <termios.h>
#include <unistd.h>

#include "logc.h"

#define SERIAL_PORT_DEVICE ""

static int serialFd = -1;

static int SerialPortSetOpt(int fd, int speed, int bits, int parity, int stop)
{
    struct termios newtio, oldtio;

    if (tcgetattr(fd, &oldtio) != 0) {
        logcImpl(3, "Control/SerialPort.c:63", "Setup Serial fail 1!\n");
        return -1;
    }
    bzero(&newtio, sizeof(newtio));
    newtio.c_cflag |= CLOCAL | CREAD;
    newtio.c_cflag &= ~CSIZE;
    switch (bits) {
    case 7:
        newtio.c_cflag |= CS7;
        break;
    case 8:
        newtio.c_cflag |= CS8;
        break;
    default:
        logcImpl(2, "Control/SerialPort.c:80", "Unsupported data size\n");
        return -1;
    }
    switch (parity) {
    case 'O':
    case 'o':
        newtio.c_cflag |= PARENB;
        newtio.c_cflag |= PARODD;
        newtio.c_iflag |= INPCK | ISTRIP;
        break;
    case 'E':
    case 'e':
        newtio.c_iflag |= INPCK | ISTRIP;
        newtio.c_cflag |= PARENB;
        newtio.c_cflag &= ~PARODD;
        break;
    case 'N':
    case 'n':
        newtio.c_cflag &= ~PARENB;
        break;
    default:
        logcImpl(2, "Control/SerialPort.c:103", "Unsupported parity\n");
        return -1;
    }
    switch (stop) {
    case 1:
        newtio.c_cflag &= ~CSTOPB;
        break;
    case 2:
        newtio.c_cflag |= CSTOPB;
        break;
    default:
        logcImpl(2, "Control/SerialPort.c:116", "Unsupported stop bits\n");
        return -1;
    }
    switch (speed) {
    case 2400:
        cfsetispeed(&newtio, B2400);
        cfsetospeed(&newtio, B2400);
        break;
    case 4800:
        cfsetispeed(&newtio, B4800);
        cfsetospeed(&newtio, B4800);
        break;
    case 9600:
        cfsetispeed(&newtio, B9600);
        cfsetospeed(&newtio, B9600);
        break;
    case 19200:
        cfsetispeed(&newtio, B19200);
        cfsetospeed(&newtio, B19200);
        break;
    case 38400:
        cfsetispeed(&newtio, B38400);
        cfsetospeed(&newtio, B38400);
        break;
    case 57600:
        cfsetispeed(&newtio, B57600);
        cfsetospeed(&newtio, B57600);
        break;
    case 115200:
        cfsetispeed(&newtio, B115200);
        cfsetospeed(&newtio, B115200);
        break;
    case 230400:
        cfsetispeed(&newtio, B230400);
        cfsetospeed(&newtio, B230400);
        break;
    default:
        logcImpl(2, "Control/SerialPort.c:155", "\tSorry, Unsupported baud rate, set default 9600!\n");
        cfsetispeed(&newtio, B9600);
        cfsetospeed(&newtio, B9600);
        break;
    }
    newtio.c_cc[VTIME] = 1;
    newtio.c_cc[VMIN] = 1;
    tcflush(fd, TCIFLUSH);
    if (tcsetattr(fd, TCSANOW, &newtio) != 0) {
        logcImpl(3, "Control/SerialPort.c:167", "Setup Serial fail 2!\n");
        return -1;
    }
    logcImpl(1, "Control/SerialPort.c:171", "Serial set done!");
    return 0;
}

ssize_t SerialPortRead(void *buf, ssize_t *len)
{
    fd_set fds;
    struct timeval timeout;
    ssize_t n;
    int ret;

    if (serialFd < 0) {
        logcImpl(3, "Control/SerialPort.c:186", "The device cannot be used, name = %s\n", SERIAL_PORT_DEVICE);
        sleep(2);
        return -1;
    }
    timeout.tv_sec = 10;
    timeout.tv_usec = 0;
    FD_ZERO(&fds);
    FD_SET(serialFd, &fds);
    ret = select(serialFd + 1, &fds, NULL, NULL, &timeout);
    if (ret != 0) {
        n = read(serialFd, buf, 0x400);
        *len = n;
        return n;
    }
    return -1;
}

ssize_t SerialPortWrite(const void *buf, ssize_t len)
{
    ssize_t n;

    if (serialFd < 0) {
        logcImpl(3, "Control/SerialPort.c:226", "The device cannot be used, name = %s\n", SERIAL_PORT_DEVICE);
        return -1;
    }
    n = 0;
    n = write(serialFd, buf, len);
    if (n == len)
        return n;
    logcImpl(2, "Control/SerialPort.c:239", "write device error\n");
    tcflush(serialFd, TCOFLUSH);
    return -1;
}

int SerialPortGetFd(void)
{
    return serialFd;
}

int SerialPortOpen(void)
{
    serialFd = open(SERIAL_PORT_DEVICE, O_RDWR | O_NOCTTY | O_NDELAY);
    if (serialFd < 0) {
        logcImpl(3, "Control/SerialPort.c:263", "device open fail, name = %s\n", SERIAL_PORT_DEVICE);
        return -1;
    }
    if (fcntl(serialFd, F_SETFL, 0) < 0)
        logcImpl(3, "Control/SerialPort.c:269", "fcntl failed!\n");
    else
        logcImpl(1, "Control/SerialPort.c:273", "fcntl=%d", fcntl(serialFd, F_SETFL, 0));
    if (isatty(serialFd) == 0) {
        logcImpl(3, "Control/SerialPort.c:277", "standard input is not a terminal device\n");
        close(serialFd);
        serialFd = -1;
        return -1;
    }
    logcImpl(1, "Control/SerialPort.c:284", "is a tty success!, name = %s\n", SERIAL_PORT_DEVICE);
    logcImpl(1, "Control/SerialPort.c:286", "fd-open=%d", serialFd);
    if (SerialPortSetOpt(serialFd, 115200, 8, 'N', 1) == -1) {
        fprintf(stderr, "Set opt Error\n");
        close(serialFd);
        serialFd = -1;
        exit(1);
    }
    tcflush(serialFd, TCIOFLUSH);
    fcntl(serialFd, F_SETFL, 0);
    logcImpl(1, "Control/SerialPort.c:300", "Serial Port Init success!");
    return 0;
}

static int SerialPortReopen(void)
{
    if (serialFd != -1) {
        close(serialFd);
        serialFd = -1;
    }
    SerialPortOpen();
    return 0;
}

static int SerialPortNetlinkSocket(void)
{
    int size = 0x800;
    int on = 1;
    struct sockaddr_nl addr = {0};
    int fd, ret;

    addr.nl_family = AF_NETLINK;
    addr.nl_pid = getpid();
    addr.nl_groups = 0x111;
    fd = socket(AF_NETLINK, SOCK_DGRAM, NETLINK_KOBJECT_UEVENT);
    if (fd == -1)
        return -1;
    if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &size, sizeof(size)) < 0) {
        logcImpl(3, "Control/SerialPort.c:345", "setsockopet error\n");
        return -1;
    }
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) < 0) {
        logcImpl(3, "Control/SerialPort.c:350", "setsockopet error\n");
        return -1;
    }
    ret = bind(fd, (struct sockaddr *)&addr, sizeof(addr));
    if (ret < 0)
        return -2;
    return fd;
}

static void SerialPortParseUevent(const char *message)
{
    char name[100] = "/tty";

    /* Stock's literal NULL, kept for byte identity: strcat faults on the first uevent, and -Wnonnull refuses it. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wnonnull"
    strcat(name, NULL);
#pragma GCC diagnostic pop
    if (memcmp(message, "add@", 4) == 0) {
        if (memcmp(message + strlen(message) - strlen(name), name, strlen(name)) == 0) {
            logcImpl(1, "Control/SerialPort.c:377", "Found U Disk %s\n", name);
            usleep(100000);
            SerialPortReopen();
        }
    } else if (memcmp(message, "remove@", 7) == 0) {
        if (memcmp(message + strlen(message) - strlen(name), name, strlen(name)) == 0) {
            logcImpl(1, "Control/SerialPort.c:387", "remove U Disk %s\n", name);
            close(serialFd);
            serialFd = -1;
        }
    }
}

int SerialPortUsbListener(void)
{
    char buf[0x1000];
    ssize_t n;
    int fd = SerialPortNetlinkSocket();

    while (fd > 0) {
        memset(buf, 0, sizeof(buf));
        n = recv(fd, buf, sizeof(buf), 0);
        if (n > 0)
            SerialPortParseUevent(buf);
        usleep(10000);
    }
    logcImpl(3, "Control/SerialPort.c:412", "Create Netlink failed\n");
    return 0;
}
