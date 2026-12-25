/* What a flow detector of any kind needs: the test gcode of a file, moves, klippy's answers. master-server 1.1.8.0's
 * Control/CppModule/flow_detector.cpp; only LaserFlowDetector derives from it, and stock never makes one. The class
 * names are stock's (its type info), other names are ours. GPLv3. */
#ifndef FLOW_DETECTOR_HPP
#define FLOW_DETECTOR_HPP

#include <cstdio>
#include <string>

extern "C" {
#include "AppModeSdPrint.h"
#include "ConfigAnl.h"
}

/* From the comments of the test's gcode file; the same record as AppFuncModule.c's. */
struct FlowDetectInfo {
    float startX;
    float startY;
    float endX;
    float endY;
    double interval;
    int hole18;
    int hole1c;
    int pointCount;
    float photoStartX;
    float photoStartY;
    float xInterval;
    float yInterval;
};

class FlowDetector {
public:
    FlowDetector();                                           /* 0x17f834 */
    virtual ~FlowDetector();                                  /* 0x17f874, deleting 0x17f8a8 */
    CmdSyncRecv_t syncRecv();                                 /* 0x17f8dc: mtype 0 without an answer */
    int syncWait();                                           /* 0x17f99c */
    void syncFlush();                                         /* 0x17fa0c */
    void gcodeScript(const std::string &script);              /* 0x17fab0 */
    void trimLineEnd(char *line);                             /* 0x17fb20 */
    int readFlowDetectInfo(FILE *file, FlowDetectInfo *info); /* 0x17fbcc: -1 at the file's end, its only way out */
    ConfigAnlLaserOffset readLaserOffset();                   /* 0x1800a4 */
    void detectMoveXy(float x, float y, float speed);         /* 0x180508 */
    void detectMoveZ(float z, float speed);                   /* 0x180618 */
    int sendDrawFlowLineGcode(FILE *file);                    /* 0x18070c */
    int getFlowLineGcodeFromFile(FILE *file);                 /* 0x180778: sends the whole file as one command */
    bool replyHasError(const char *reply);                    /* 0x180b90 */

protected:
    bool app_fun_module_run_ = false; /* its log names it; nothing sets it */
};

#endif
