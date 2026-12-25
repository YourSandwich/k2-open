/* The C library's printf and sprintf for the app's shell pages: the console device behind the kernel's formatter. Stock links armlib's
 * with the d, x, c and s conversions only (0x080031e4), which rt_vsnprintf has. GPLv3. */
#include <rtthread.h>

#define LINE_MAX 256

int printf(const char *format, ...)
{
    char line[LINE_MAX];
    va_list args;
    int length;
    rt_device_t console = rt_console_get_device();

    va_start(args, format);
    length = rt_vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (console != RT_NULL)
        rt_device_write(console, 0, line, length < LINE_MAX ? length : LINE_MAX - 1);
    return length;
}

int sprintf(char *out, const char *format, ...)
{
    va_list args;
    int length;

    va_start(args, format);
    length = rt_vsprintf(out, format, args);
    va_end(args);
    return length;
}
