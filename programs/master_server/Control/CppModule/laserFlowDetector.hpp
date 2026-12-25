/* The flow detector that measures with the laser: only a frame in master-server 1.1.8.0. Its stock file is unknown (it
 * logs nothing); the class name is stock's own (type info 0x1feb00), the other names are ours. GPLv3. */
#ifndef LASER_FLOW_DETECTOR_HPP
#define LASER_FLOW_DETECTOR_HPP

#include "ai_server.hpp"
#include "flow_detector.hpp"

struct _AiControlPrefer;

/* Its nine other calls do nothing and give 0. The first three have the parameters of AppFuncModule.c's AiFlowDetect
 * functions of these names; what the rest were meant for is not to be seen. */
class LaserFlowDetector : public FlowDetector {
public:
    LaserFlowDetector();                /* 0x17e340 */
    ~LaserFlowDetector();               /* 0x17e3b8, deleting 0x17e404 */
    int flowDetectTestStep1();          /* 0x17e438 */
    int flowDetectTestStep2(int round); /* 0x17e45c */
    int flowDetectQuick(struct _AiControlPrefer *prefer, bool showStages, double *result); /* 0x17e484 */
    int unused4();                                                                         /* 0x17e4b8 */
    int unused5();                                                                         /* 0x17e4dc */
    int unused6();                                                                         /* 0x17e500 */
    int unused7();                                                                         /* 0x17e524 */
    int unused8();                                                                         /* 0x17e548 */
    int unused9();                                                                         /* 0x17e56c */

private:
    AiServer aiServer;
    int laserExposure = 800; /* our reading: AppFuncModule.c sets the laser's exposure and gain before it scans */
    int laserGain = 80;
};

#endif
