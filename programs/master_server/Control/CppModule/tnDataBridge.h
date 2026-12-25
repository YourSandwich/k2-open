/* The C interface of the slot data parser and the material database, for AiDetectModule.c: part of master-server's
 * untagged C++ bridge object (stock file name unknown; this part 1.1.8.0 0x17e60c-0x17efc0, 1.1.7.0
 * 0x177c2c-0x1785e0). Factory names as the detect piece's contracts; other names ours. GPLv3. */
#ifndef TNDATABRIDGE_H
#define TNDATABRIDGE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SlotDataC {
    char *vender;
    char *remainLength;
    char *colorValue;
    char *materialType;
    char *materialName;
    double pressureAdvance;
} SlotDataC;

typedef struct MaterialDatabaseHandle {
    void *database;
    void (*destroy)(struct MaterialDatabaseHandle *handle);
    char *(*getMaterialType)(struct MaterialDatabaseHandle *handle, const char *id);
    char *(*getMaterialName)(struct MaterialDatabaseHandle *handle, const char *id);
    double (*getPressureAdvance)(struct MaterialDatabaseHandle *handle, const char *id);
    double (*getPressureAdvanceByType)(struct MaterialDatabaseHandle *handle, const char *type);
    void (*dump)(struct MaterialDatabaseHandle *handle);
} MaterialDatabaseHandle;

typedef struct TnDataHandle {
    void *parser;
    void (*destroy)(struct TnDataHandle *handle);
    SlotDataC (*getSlotData)(struct TnDataHandle *handle, const char *tCommand);
    char *(*getMappedKey)(struct TnDataHandle *handle, const char *tCommand);
    char *(*keyToTCommand)(struct TnDataHandle *handle, const char *key);
    void (*dump)(struct TnDataHandle *handle);
} TnDataHandle;

MaterialDatabaseHandle *new_material(const char *path);
TnDataHandle *new_pa_file(const char *path, const char *databasePath);

#ifdef __cplusplus
}
#endif

#endif
