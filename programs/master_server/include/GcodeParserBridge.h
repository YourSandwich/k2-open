/* The C handle over gcode_parser.cpp's reader: part of master-server 1.1.8.0's untagged C++ bridge object, by stock
 * entry. Names are ours (stock is stripped). GPLv3. */
#ifndef GCODEPARSERBRIDGE_H
#define GCODEPARSERBRIDGE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GcodeParserHandle {
    void *parser;
    void (*destroy)(struct GcodeParserHandle *handle);
    int (*parse)(struct GcodeParserHandle *handle, const char *path, int mode);
    void (*readMulticolorMethod)(struct GcodeParserHandle *handle, int *method);
    int (*getMulticolorMethod)(struct GcodeParserHandle *handle);
} GcodeParserHandle;

GcodeParserHandle *GcodeParserCreate(void); /* 0x17f128 */

#ifdef __cplusplus
}
#endif

#endif
