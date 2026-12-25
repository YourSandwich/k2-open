/* The name Cura writes into a gcode file; its other comments are read by CrealityParser.c. GPLv3. */
#include "AiMode.h"
#include "GcodeParser.h"

static char *names[] = {"Cura_SteamEngine"};

char *CuraMatch(char *line)
{
    return GcodeFindName(line, names, 1);
}
