/* What the print start asks master-server 1.1.8.0's Control/powerLossPrepare.cpp. Names are ours (stock is stripped).
 * GPLv3. */
#ifndef POWERLOSSPREPARE_H
#define POWERLOSSPREPARE_H

#ifdef __cplusplus
extern "C" {
#endif

/* 0x12d3c8: 1 when every colour of the print still has its CFS, -1 when one has not, 0 when no CFS is in use. */
int PowerLossCheckMaterials(const char *filePath, const char *fileInfoPath, const char *tnDataPath,
                            const char *materialPath);

#ifdef __cplusplus
}
#endif

#endif
