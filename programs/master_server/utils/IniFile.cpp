/* The mINI library for the C files: a table of functions around its file and its sections. GPLv3. */
#include "IniFile.h"

#include <string.h>

#include "mini/ini.h"

struct IniFile {
    explicit IniFile(const char *path) : file(new mINI::INIFile(path))
    {
    }
    ~IniFile()
    {
        delete file;
    }

    mINI::INIFile *file;
};

static mINI::INIStructure &StructureOf(IniStructure *ini)
{
    return *reinterpret_cast<mINI::INIStructure *>(ini);
}

static IniFile *Open(const char *path)
{
    return new IniFile(path);
}

static void Close(IniFile *file)
{
    delete file;
}

static bool Read(IniFile *file, IniStructure *ini)
{
    return file->file->read(StructureOf(ini));
}

static bool Generate(IniFile *file, IniStructure *ini, bool pretty)
{
    return file->file->generate(StructureOf(ini), pretty);
}

static bool Write(IniFile *file, IniStructure *ini, bool pretty)
{
    return file->file->write(StructureOf(ini), pretty);
}

static char *Get(IniStructure *ini, const char *section, const char *key)
{
    return strdup(StructureOf(ini)[section][key].c_str());
}

static void Set(IniStructure *ini, const char *section, const char *key, const char *value)
{
    StructureOf(ini)[section][key] = value;
}

static IniStructure *Create(void)
{
    return reinterpret_cast<IniStructure *>(new mINI::INIStructure());
}

static void Destroy(IniStructure *ini)
{
    delete reinterpret_cast<mINI::INIStructure *>(ini);
}

IniTool *IniToolCreate(void)
{
    IniTool *tool = new IniTool;
    tool->open = Open;
    tool->close = Close;
    tool->read = Read;
    tool->generate = Generate;
    tool->write = Write;
    tool->get = Get;
    tool->set = Set;
    tool->create = Create;
    tool->destroy = Destroy;
    return tool;
}

void IniToolDestroy(IniTool *tool)
{
    delete tool;
}
