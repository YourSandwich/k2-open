/* The usage records key500 to key583: the calls of master-server 1.1.8.0's untagged C++ file from 0x12f5b8, by stock entry.
 * Names are ours, parameters are named after the JSON fields they fill. GPLv3. */
#ifndef DATATRACKINGKEYS_H
#define DATATRACKINGKEYS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum TrackingResult {
    TRACKING_RESULT_SUCCESS,
    TRACKING_RESULT_FAILED,
    TRACKING_RESULT_CANCELED,
    TRACKING_RESULT_INTERRUPTED,
    TRACKING_RESULT_PARTIAL,
    TRACKING_RESULT_SKIPPED
} TrackingResult;

typedef enum TrackingSource {
    TRACKING_SOURCE_CREALITY_CLOUD,
    TRACKING_SOURCE_CREALITY_PRINT,
    TRACKING_SOURCE_USB,
    TRACKING_SOURCE_TF_CARD,
    TRACKING_SOURCE_LOCAL_STORAGE
} TrackingSource;

typedef enum TrackingConnection {
    TRACKING_CONNECTION_CONNECTING,
    TRACKING_CONNECTION_SUCCESS,
    TRACKING_CONNECTION_FAILED,
    TRACKING_CONNECTION_REMOVED
} TrackingConnection;

typedef enum TrackingCompartment {
    TRACKING_COMPARTMENT_LEFT,
    TRACKING_COMPARTMENT_RIGHT,
    TRACKING_COMPARTMENT_BOTH
} TrackingCompartment;

typedef enum TrackingDryMode {
    TRACKING_DRY_MODE_WHILE_PRINTING,
    TRACKING_DRY_MODE_DEEP_DRY,
    TRACKING_DRY_MODE_AUTO_DEHUMIDIFICATION,
    TRACKING_DRY_MODE_OFF
} TrackingDryMode;

typedef enum TrackingDryPhase {
    TRACKING_DRY_PHASE_HEATING,
    TRACKING_DRY_PHASE_HOLDING,
    TRACKING_DRY_PHASE_COOLING,
    TRACKING_DRY_PHASE_IDLE
} TrackingDryPhase;

typedef enum TrackingNetwork {
    TRACKING_NETWORK_WIFI,
    TRACKING_NETWORK_HOTSPOT,
    TRACKING_NETWORK_OFFLINE
} TrackingNetwork;

typedef enum TrackingAction { TRACKING_ACTION_LOAD, TRACKING_ACTION_UNLOAD, TRACKING_ACTION_AUTO_FEED } TrackingAction;

void DataTrackingKey500(const char *const *cfsSn, int cfsSnCount);                         /* 0x12f780 */
void DataTrackingKey501(const char *selectedLanguage, const char *previousLanguage);       /* 0x12f804 */
void DataTrackingKey502(void);                                                             /* 0x12f89c */
const char *DataTrackingNetworkText(TrackingNetwork type);                                 /* 0x12f8f4 */
void DataTrackingKey503(TrackingNetwork networkType);                                      /* 0x12f958 */
void DataTrackingKey504(const char *ip);                                                   /* 0x12f9d8 */
void DataTrackingKey505(const char *failReason, const char *failStage);                    /* 0x12fa54 */
void DataTrackingKey506(const char *cxcloudUser, const char *state, const char *timeZone); /* 0x12faec */
void DataTrackingKey507(bool isUpdateAvailable, int64_t startTimestamp, int64_t finishTimestamp,
                        const char *updateMethod); /* 0x12fbc8 */
void DataTrackingKey508(const char *triggerType);  /* 0x12fca8 */
void DataTrackingKey509(uint64_t totalTestDuration, int passedItems, int failedItems,
                        TrackingResult testResult);                                                    /* 0x12fd1c */
void DataTrackingKey510(const char *selfTestItem, TrackingResult testResult, int64_t testDuration);    /* 0x12fe1c */
void DataTrackingKey511(TrackingResult printResult, int64_t completeDuration, int64_t startTimestamp); /* 0x12fef0 */
void DataTrackingKey512OfJob(void);                                                                    /* 0x13006c */
void DataTrackingKey512(bool isMultiColor, TrackingSource fileSource, int nozzleCount, const char *const *usedNozzleIds,
                        int usedNozzleIdsCount, int usedChannelCount, int cfsBoxUsed, const char *fileName,
                        int64_t fileSize);                                              /* 0x1301e8 */
void DataTrackingKey513(int preparationSteps, int nozzleTempTarget, int bedTempTarget); /* 0x130384 */
void DataTrackingKey514(TrackingResult testResult, int64_t preheatingDuration, int64_t levelingDuration,
                        int64_t cleaningDuration, int64_t totalPreparationDuration, int64_t completeTimestamp,
                        const char *failedStep); /* 0x130444 */
void DataTrackingKey515(int nozzleTempStart, int bedTempStart, float firstLayerHeight,
                        int firstLayerSpeed); /* 0x130568 */
void DataTrackingKey516(int64_t firstLayerDuration, int nozzleTempAvg, int bedTempAvg, TrackingResult testResult,
                        int64_t completeTimestamp); /* 0x130670 */
void DataTrackingKey517(int progressPercent, int currentLayer, int totalLayers, int64_t elapsedTime,
                        int64_t remainingTime, int nozzleTempCurrent, int bedTempCurrent, int printSpeedCurrent,
                        float filamentUsedTotal, int64_t updateTimestamp, float xPosition, float yPosition,
                        float zPosition, const char *positionError); /* 0x130764 */
void DataTrackingKey518(int oldToolheadId, int newToolheadId, int64_t switchDuration, TrackingResult testResult,
                        const char *switchReason, const char *oldCfsBoxSn, int oldChannelId, const char *newCfsBoxSn,
                        int newChannelId, int64_t startTimestamp, int64_t completeTimestamp); /* 0x130908 */
void DataTrackingKey519(int oldChannelId, int newChannelId, const char *filamentType, const char *filamentColor,
                        int changeDurationMs, TrackingResult testResult, const char *changeMethod, int isPreemptive,
                        float filamentWaste); /* 0x130ab4 */
void DataTrackingKey520(int64_t printDuration, int64_t completeTimestamp, TrackingResult result, int progressAtEnd,
                        int layerAtEnd, float filamentUsed, int isMultiColor, int64_t startTimestamp,
                        float filamentTotalEstimated); /* 0x130c30 */
void DataTrackingKey521(int ratingOverall, int64_t submissionTimestamp, bool isSkipped, int64_t reviewTimestamp,
                        const char *ratingDimensions, const char *feedbackText); /* 0x130da4 */
void DataTrackingKey522(const char *onlineStatus, const char *reportDate, int dailyPrintCount,
                        int64_t dailyPrintDuration, int64_t totalRuntime, int cfsConnected, int64_t lastPrintTimestamp,
                        const char *latestPrintId); /* 0x130ea4 */
void DataTrackingKey523(const char *pauseReason, int64_t pauseTimestamp, float progressAtPause,
                        int layerAtPause);                                                         /* 0x130fe8 */
void DataTrackingKey524(int64_t resumeTimestamp, int64_t pauseDuration, const char *resumeResult); /* 0x1310c8 */
void DataTrackingKey525(int64_t pauseDuration, const char *resumeResult);                          /* 0x131184 */
void DataTrackingKey526(const char *targetComponent, int fromTemp, int toTemp, int64_t adjustTimestamp,
                        float progressAtAdjust); /* 0x13122c */
void DataTrackingKey527(bool isMultiColor, int64_t startTimestamp, int64_t completeTimestamp, int64_t printDuration,
                        int filamentUsed, int filamentTotalEstimated, int filamentWeightTotal,
                        int totalLayersPrinted); /* 0x131328 */
void DataTrackingKey528(const char *terminateReason, bool isMultiColor, int64_t startTimestamp,
                        int64_t completeTimestamp, int64_t printDuration, int filamentUsed, int filamentTotalEstimated,
                        int filamentWeightTotal, int totalLayersPrinted); /* 0x131440 */
void DataTrackingKey529(const char *warningType, const char *warningDescription, int64_t warningTimestamp,
                        const char *warningLevel); /* 0x131580 */
void DataTrackingKey530(const char *actionType, int fromValue, int toValue, int64_t adjustTimestamp,
                        float progressAtAdjust); /* 0x131674 */
void DataTrackingKey531(const char *cxcloudUser, const char *calibrationType, const char *result,
                        float averageDeviation, float maxDeviation, int64_t calibrationDuration,
                        int precisionQualified); /* 0x131770 */
void DataTrackingKey532(const char *cxcloudUser, const char *calibrationType, const char *result, float targetTension,
                        float actualTension, int64_t calibrationDuration); /* 0x1318a0 */
void DataTrackingKey533(const char *cxcloudUser, const char *calibrationType, const char *result, int curCount,
                        float cutSuccessRate, int64_t calibrationDuration); /* 0x1319b0 */
void DataTrackingKey534(const char *cxcloudUser, const char *calibrationType, const char *result, float vibrationBefore,
                        float vibrationAfter, int64_t calibrationDuration); /* 0x131ad0 */
void DataTrackingKey535(const char *cxcloudUser, const char *result, float offsetX, float offsetY, float offsetZ,
                        int64_t calibrationDuration); /* 0x131be0 */
void DataTrackingKey536(const char *cxcloudUser, const char *resetOption, const char *resetResult,
                        int64_t resetDuration); /* 0x131ce0 */
void DataTrackingKey537(const char *cxcloudUser, const char *tuningType, float targetTempNozzle, float targetTempBed,
                        const char *tuningResult, int64_t tuningDuration, const char *triggerSource, float kpValue,
                        float kiValue, float kdValue); /* 0x131dc0 */
void DataTrackingKey538(const char *cxcloudUser, const char *axis, const char *direction, float moveDistance,
                        const char *moveMode, const char *entrySource, float currentPositionX, float currentPositionY,
                        float currentPositionZ); /* 0x131f40 */
void DataTrackingKey539(const char *autoResult, const char *autoAction, int retryCount,
                        int64_t handlingDuration); /* 0x1320c0 */
void DataTrackingKey540(const char *manualResult, const char *manualAction, int64_t handlingDuration,
                        const char *entrySource); /* 0x13218c */
void DataTrackingKey541(const char *cxcloudUser, const char *faultType, const char *faultDescription,
                        bool hasScreenshot, bool hasLogAttached, const char *submitMethod,
                        const char *submitResult); /* 0x13226c */
void DataTrackingKey542(const char *recoveryStatus, const char *recoverySource, int64_t recoveryDuration,
                        const char *confirmMethod, const char *deviceStatus); /* 0x1323bc */
void DataTrackingKey543(const char *cxcloudUser, const char *exportTarget, const char *logType,
                        const char *exportResult, const char *entrySource, int fileCount, float totalSizeMb,
                        int64_t exportDuration, int clearAfterExport); /* 0x1324c4 */
void DataTrackingKey544(const char *cxcloudUser, const char *documentType, const char *documentId,
                        const char *entrySource, const char *documentTitle, int64_t viewingDuration,
                        const char *linkedFaultType); /* 0x132670 */
void DataTrackingKey545(const char *cxcloudUser, const char *action, const char *entrySource, int64_t joinTimestamp,
                        const char *previousStatus); /* 0x1327cc */
void DataTrackingKey546(const char *cxcloudUser, bool isEnabled, const char *toggleSource, const char *cameraId,
                        const char *cameraStatus, int chamberLightOn); /* 0x1328d4 */
void DataTrackingKey547(const char *cxcloudUser, const char *sensitivityMode, const char *previousMode,
                        const char *changeSource); /* 0x1329f8 */
void DataTrackingKey548(const char *printId, const char *cameraId, const char *triggerSource, const char *detectionType,
                        const char *cameraResolution, int cameraFps, int chamberLightOn); /* 0x132af0 */
void DataTrackingKey549(const char *printId, const char *detectionResult, const char *const *abnormalTypes,
                        int abnormalTypesCount, float confidenceScore, int detectionLayer, int64_t detectionDuration,
                        const char *cameraId, const char *snapshotId, int chamberLightOn); /* 0x132c48 */
void DataTrackingKey550(const char *printId, const char *abnormalType, const char *userAction, int64_t reactionDuration,
                        const char *actionSource, int chamberLightOn); /* 0x132de0 */
void DataTrackingKey551(const char *faultType, const char *cameraId, int64_t recoveryDuration,
                        const char *recoveryAction, int64_t recoveryTimestamp); /* 0x132f08 */
void DataTrackingKey552(const char *currentVersion, const char *availableVersion,
                        int64_t receivedTimestamp); /* 0x132ffc */
void DataTrackingKey553(const char *testResult, const char *currentVersion, const char *newVersion,
                        const char *updateMethod, int64_t updateDuration, int64_t startTimestamp,
                        int64_t completeTimestamp, bool isManual); /* 0x1330b4 */
void DataTrackingKey554(const char *currentVersion, const char *rollbackVersion, const char *testResult,
                        int64_t rollbackDuration, int64_t startTimestamp, int64_t completeTimestamp); /* 0x133200 */
void DataTrackingKey555(int64_t sleepTimestamp);                                                      /* 0x133308 */
void DataTrackingKey556(const char *wakeupReason, int64_t wakeupTimestamp);                           /* 0x133368 */
void DataTrackingKey557(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, const char *const *cfsFirmwareVersion, int cfsFirmwareVersionCount,
                        const char *dryingFirmwareVersion, TrackingConnection connectionStatus,
                        int64_t connectionDurationMs, int64_t installTimestamp, int64_t removeTimestamp,
                        int cascadePosition); /* 0x133468 */
void DataTrackingKey558(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, int slotId, const char *actionType, TrackingResult testResult,
                        const char *filamentType, const char *filamentColor, const char *identificationMethod,
                        TrackingResult feedStatus, int64_t feedCompletedTime); /* 0x133674 */
void DataTrackingKey559(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, int channelId, const char *triggerType, const char *printId,
                        const char *filamentId, const char *filamentBrand, const char *filamentName,
                        const char *filamentType, const char *filamentColor, float remainingWeight, float usedWeight,
                        float usedLengthMm, int usageCount, bool isRfid); /* 0x133870 */
void DataTrackingKey560(const char *const *cfsBoxSn, int cfsBoxSnCount, int channelId, int threshold,
                        int remainingPercent, float remainingWeightG, const char *filamentType,
                        const char *filamentColor, const char *latestPrintId); /* 0x133acc */
void DataTrackingKey561(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, TrackingCompartment dryingCompartment, TrackingDryMode dryingMode,
                        int dryingTemperatureC, int targetHumidityPercent, int dryingDurationMin,
                        const char *desiccantStatus, int currentTempC, int currentHumidityPercent,
                        int64_t setTimestamp); /* 0x133d60 */
void DataTrackingKey562(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, TrackingCompartment dryingCompartment, TrackingDryMode dryingMode,
                        TrackingDryPhase dryingPhase, int currentTempC, int targetTempC, int targetHumidityPercent,
                        int currentHumidityPercent, int elapsedMin, int remainingMin, bool isHeaterActive,
                        int reportIntervalMin); /* 0x133f54 */
void DataTrackingKey563(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, TrackingCompartment dryingCompartment, TrackingDryMode dryingMode,
                        TrackingResult testResult, int totalDurationMin, float avgTempC, float maxTempC,
                        int initialHumidityPercent, int finalHumidityPercent, int humidityReductionPercent,
                        int pauseCount, int totalPauseDurationMin, int powerConsumptionWh,
                        int64_t completeTimestamp); /* 0x134168 */
void DataTrackingKey564(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, bool isAutoRefillEnabled, const char *refillPriority,
                        int64_t setTimestamp); /* 0x1343d4 */
void DataTrackingKey565(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, int sourceChannelId, int targetChannelId, const char *filamentType,
                        const char *filamentColor, const char *testResult, const char *failReason, int refillDurationMs,
                        const char *printId, int64_t triggerTimestamp); /* 0x1344d8 */
void DataTrackingKey566(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, const char *dryingCompartment, const char *dryingMode,
                        const char *dryingPhase, const char *action, int currentTempC, int currentHumidityPercent,
                        int elapsedMin, int pauseCount, int64_t actionTimestamp);               /* 0x1346ac */
void DataTrackingKey581(const char *action, int64_t actionTimestamp, const char *dialogSource); /* 0x134884 */
void DataTrackingKey582(const char *result, int64_t formatDurationMs, const char *errorCode, const char *errorMessage,
                        int lastFormatIntervalMinutes, int64_t formatTimestamp); /* 0x134938 */
void DataTrackingKey583(int64_t viewTimestamp, bool cardPresent, const char *pageEntry,
                        const char *sessionId); /* 0x134a38 */

#ifdef __cplusplus
}
#endif

#endif
