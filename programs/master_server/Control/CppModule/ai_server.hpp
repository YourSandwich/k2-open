/* The AI server's requests, one call each over its local socket: JSON {"control": NAME, ...} ended by a byte 3, the
 * answer {"control", "result": {"code", ...}} the same way. master-server 1.1.8.0's Control/CppModule/ai_server.cpp.
 * Only LaserFlowDetector holds one, and stock never makes that. Names are ours (stock is stripped). GPLv3. */
#ifndef AI_SERVER_HPP
#define AI_SERVER_HPP

#include <string>

#include <json/json.h>

extern "C" {
#include "ConfigAnl.h"
}

struct LaserConfidence {
    float confidence;
    float x;
    float y;
};

/* Every request gives 0, or -1 when sending, the answer or its "code" failed. */
class AiServer {
public:
    AiServer();                                        /* 0x1352e0 */
    ~AiServer();                                       /* 0x135310 */
    void savePointCloud(const Json::Value &points);    /* 0x135350: a file of its time in /tmp/pointCloud */
    int connectServer();                               /* 0x1355a8: the socket, or -1 */
    int sendRequest(const Json::Value &request);       /* 0x135798 */
    int recvReply(char *buf, int size, int timeoutMs); /* 0x1358ac: -1 for no answer, -2 for a full buffer */
    int openFlow();                                    /* 0x135a44 */
    int closeFlow();                                   /* 0x135f08 */
    int getPointCloud(char *points, int timeoutMs);    /* 0x1363cc: appends the text to points; 0 for any answer */
    int getFlowDetection(float *width1, float *width2, float *width3); /* 0x136abc */
    /* 0x1371dc: the answer's own result, -1 without one */
    int getFirstFloorDetect(const Json::Value &layer1, const std::string &layer3, const Json::Value &layer2);
    /* 0x137888 */
    int getFirstFloorDetectNew(const std::string &scan1Path, const std::string &scan2Path, const std::string &gcodePath,
                               int *level);
    /* 0x137f6c: bestLine holds 64 bytes */
    int getSelectLine(unsigned int count, const float *line1, const float *line2, const float *line3, char *bestLine);
    /* 0x1387a4 */
    int getFlowDetectionNew(const std::string &flowTablePath, const std::string &flowLinePath, double *bestLine);
    /* 0x138edc */
    int getLaserAutoTestResult(const std::string &scan1Path, const std::string &scan2Path, int *testResult);
    int setLaserExposure(int exposure);                         /* 0x139554 */
    int getLaserExposure(int *exposure);                        /* 0x139a50 */
    int setLaserGain(int gain);                                 /* 0x139fa4 */
    int getLaserGain(int *gain);                                /* 0x13a4a0 */
    int getLaserVersion(char *version);                         /* 0x13a9ec: version holds 256 bytes */
    int setLaserCoor(int coor);                                 /* 0x13afc4 */
    int setTakeOverModel(int model);                            /* 0x13b4c0 */
    int switchLaser(bool on);                                   /* 0x13b9bc */
    int switchFillLight(bool on);                               /* 0x13beb0 */
    int createIrImage(int type, int resolution, int *fileSize); /* 0x13c3a4 */
    int getIrImage(const char *path, int size);                 /* 0x13c9c8: the server writes the file */
    int setLaserCaliStep(int step);                             /* 0x13cf5c */
    int setPointCloudLevel(int level);                          /* 0x13d494 */
    /* 0x13d9cc, 0x13e0cc: x and y only */
    int getLaserOffset(const Json::Value &scanPoint, const char *gcodePoint, ConfigAnlLaserOffset *offset);
    int getLaserOffsetTwoPoint(const Json::Value &cloudExp1000, const Json::Value &cloudExp2000,
                               ConfigAnlLaserOffset *offset);
    /* 0x13e7b8 */
    int getLaserOffsetFine(const Json::Value &tablePoint, const Json::Value &scanPoint, double localCx, double localCy,
                           LaserConfidence *offset);
    int getLaserOffsetByFile(const char *scanPath, const char *tablePath, double *x, double *y); /* 0x13f010 */
    int getLevelValue(const Json::Value &pointCloud, double *value);                             /* 0x13f76c */

private:
    int fd;
};

#endif
