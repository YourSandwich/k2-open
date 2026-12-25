/* CFS Pro main board: the console on SEGGER's RTT, which a debugger reads through the chip's debug pins,
 * 0x08015624-0x080158c3 of cfs6_236. GPLv3. */
#include "hal.h"
#include "gd32f30x.h"
#include "SEGGER_RTT.h"

#define BLUE "\033[2;36m"
#define ARGUMENTS 8
#define NAME_WIDTH 12

struct console_line {
    uint16_t count;
    uint8_t echo;
    char text[32];
};

typedef int (*command_run)(int argc, char **argv);

extern const struct console_command console_commands_start[], console_commands_stop[];

static const struct console_command *console_begin;
static const struct console_command *console_end;
static struct console_line console_line;
static uint8_t console_polls;
struct console_line *console = &console_line;

static int help(int argc, char **argv)
{
    log_printf(0, BLUE "shell commands:\r\n");
    for (const struct console_command *command = console_begin; command < console_end; command++) {
        char name[NAME_WIDTH + 1];
        const char *text;
        int length;

        memset(name, ' ', NAME_WIDTH);
        text = command->name;
        length = strlen(text);
        if (length > NAME_WIDTH)
            length = NAME_WIDTH;
        memcpy(name, text, length);
        name[NAME_WIDTH] = '\0';
        log_printf(0, BLUE "%s - %s\r\n", name, command->usage);
    }
    return 0;
}
CONSOLE_COMMAND(help, "command line interface shell help.");

static int reboot(int argc, char **argv)
{
    __disable_irq();
    NVIC_SystemReset();
    return 0;
}
CONSOLE_COMMAND(reboot, "reset immediate");

static int version(int argc, char **argv)
{
    log_printf(0, BLUE "Version:%d.%d.%d %s %s %s\r\n", 2, 3, 6, "gd32f303xc", "Sep 23 2026", "17:59:31");
    return 0;
}
CONSOLE_COMMAND(version, "show device version information");

static int clear(int argc, char **argv)
{
    log_printf(0, BLUE "\033[2J\033[H");
    return 0;
}
CONSOLE_COMMAND(clear, "clear the terminal screen");

static int hello(int argc, char **argv)
{
    log_printf(0, BLUE "Hello,command line interface!\r\n");
    return 0;
}
CONSOLE_COMMAND(hello, "hello test");

/* Cuts the line at its blanks. */
static int console_split(char *text, uint8_t length, char **argv)
{
    char **slot = argv;
    uint8_t argc = 0, at = 0;

    while (at < length) {
        while ((*text == ' ' || *text == '\t') && at < length) {
            *text++ = '\0';
            at++;
        }
        if (at >= length)
            break;
        *slot = text;
        while (*text != ' ' && *text != '\t' && at < length) {
            text++;
            at++;
        }
        slot++;
        argc++;
        if (argc >= ARGUMENTS)
            break;
    }
    return argc;
}

static command_run console_find(const char *name)
{
    int size = strlen(name);

    for (const struct console_command *command = console_begin; command < console_end; command++) {
        if (strncmp(command->name, name, size) == 0 && command->name[size] == '\0')
            return command->run;
    }
    return NULL;
}

int console_run(char *text, uint16_t length)
{
    char *argv[ARGUMENTS] = {0};
    int argc = console_split(text, length, argv);
    command_run run;

    if (argc == 0)
        return -1;
    run = console_find(argv[0]);
    if (run == NULL)
        return -1;
    run(argc, argv);
    return 0;
}

int console_init(void)
{
    console_begin = console_commands_start;
    console_end = console_commands_stop;
    log_printf(0, BLUE "begin:%x end:%x\r\n", console_begin, console_end);
    return help(0, NULL);
}

void console_poll(void)
{
    int key;

    console->echo = 1;
    if (++console_polls >= 100) {
        console_polls = 0;
        console->count = 0;
    }
    for (;;) {
        if (!SEGGER_RTT_HasKey())
            break;
        key = SEGGER_RTT_GetKey();
        if (key < 0)
            break;
        if (key == 0 || key == 0xFF) {
            console->count = 0;
            continue;
        }
        if (key == '\r' || key == '\n') {
            if (SEGGER_RTT_HasKey())
                SEGGER_RTT_GetKey();
            if (console->echo)
                SEGGER_RTT_PutChar(0, '\n');
            console->text[console->count] = '\0';
            console_run(console->text, console->count);
            log_printf(0, BLUE "\033[0m/>");
            memset(console->text, 0, sizeof(console->text));
            console->count = 0;
            continue;
        }
        if (console->count >= sizeof(console->text) - 1)
            console->count = 0;
        console->text[console->count++] = key;
        if (console->echo)
            SEGGER_RTT_PutChar(0, key);
    }
}
