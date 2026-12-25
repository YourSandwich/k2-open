/* The state of a print (layers, time, file, status) in an ini file, meant for the screen; nothing in stock calls it.
 * master-server 1.1.8.0's Base/SaveFile/PrintStatusIniFile.c (0x3df58-0x3e578), 1:1 reference. GPLv3. */
#include "PrintStatusIniFile.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "FileManager.h"
#include "FileSystem.h"
#include "IniFile.h"
#include "SystemCmd.h"
#include "logc.h"

static IniTool *tool;
static IniFile *file;
static IniStructure *ini;

bool PrintStatusIniFileOpen(void)
{
    FileSystem *files = FileSystemCreate();
    bool ret = true;
    if (access(FileManagerGetPrinterUIPath(), F_OK) != 0) {
        char cmd[300] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", FileManagerGetPrinterUIPath());
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Base/SaveFile/PrintStatusIniFile.c:29", "system fail! res = %s\n", output);
            return false;
        }
    }
    char *path = FileManagerGetPrintStatusPath();
    tool = IniToolCreate();
    if (tool == NULL) {
        return false;
    }
    file = tool->open(path);
    if (file == NULL) {
        return false;
    }
    ini = tool->create();
    if (ini == NULL) {
        return false;
    }
    if (files->exists(path)) {
        ret = tool->read(file, ini);
    }
    FileSystemDestroy(files);
    return ret;
}

void PrintStatusIniFileClose(void)
{
    if (tool != NULL) {
        if (file != NULL) {
            tool->close(file);
        }
        if (ini != NULL) {
            tool->destroy(ini);
        }
        IniToolDestroy(tool);
    }
}

int PrintStatusIniFileGetLayers(void)
{
    char *text = tool->get(ini, "General", "curPrintLayers");
    if (text != NULL) {
        int layers = atoi(text);
        free(text);
        return layers;
    }
    return -1;
}

bool PrintStatusIniFileSetLayers(int layers)
{
    char text[32];
    snprintf(text, sizeof(text), "%d", layers);
    tool->set(ini, "General", "curPrintLayers", text);
    return true;
}

char *PrintStatusIniFileGetPrintTime(void)
{
    return tool->get(ini, "General", "curPrintTime");
}

bool PrintStatusIniFileSetPrintTime(const char *time)
{
    tool->set(ini, "General", "curPrintTime", time);
    return true;
}

char *PrintStatusIniFileGetPath(void)
{
    return tool->get(ini, "General", "printFilePath");
}

bool PrintStatusIniFileSetPath(const char *path)
{
    tool->set(ini, "General", "printFilePath", path);
    return true;
}

int PrintStatusIniFileGetStatus(void)
{
    char *text = tool->get(ini, "General", "printStatus");
    if (text != NULL) {
        int status = atoi(text);
        free(text);
        return status;
    }
    return 0;
}

bool PrintStatusIniFileSetStatus(unsigned int status)
{
    char text[32];
    snprintf(text, sizeof(text), "%d", (int)status);
    tool->set(ini, "General", "printStatus", text);
    return true;
}

bool PrintStatusIniFileSave(void)
{
    return tool->write(file, ini, true);
}
