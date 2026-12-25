// The camera library of SONiX as cam_util 1.1.8.0 holds it: reads and writes a USB camera's registers, sensor and flash.
// The names of the functions, types and members are those of the header that Orbbec publishes under Apache-2.0
// (docs/origins.md). SensorRegisterRead, SensorRegisterWrite, InitByNumber and the two GetFwVersionFrom... are not in it and were chosen here.
#ifndef SONIX_CAMERA_H
#define SONIX_CAMERA_H

typedef int BOOL;
typedef long LONG;

#define TRUE 1
#define FALSE 0

typedef enum {
    SFT_UNKNOW,
    SFT_MXIC,
    SFT_ST,
    SFT_SST,
    SFT_ATMEL_AT25F,
    SFT_ATMEL_AT25FS,
    SFT_ATMEL_AT45DB,
    SFT_WINBOND,
    SFT_PMC,
    SFT_MXIC_LIKE,
    SFT_AMIC,
    SFT_EON,
    SF_ESMT,
    SFT_GIGA,
    SFT_FENTECH,
    SFT_15, // stock knows four types more than the header
    SFT_16,
    SFT_17,
    SFT_18
} SERIAL_FLASH_TYPE;

typedef enum { DRT_Unknow, DRT_32K, DRT_64K, DRT_128K, DRT_256K } DSP_ROM_TYPE;

// The USB texts to write into a firmware image: length and text of each, none where the text is NULL.
typedef struct {
    unsigned int SerialNumberLength;
    unsigned int ProductLength;
    unsigned int ManufactureLength;
    unsigned int VidPidLength;
    unsigned int InterfaceLength;
    unsigned int String3Length;
    char *pSerialNumber;
    char *pProduct;
    char *pManufacture;
    char *pVidPid;
    char *pString3;
    char *pInterface;
} ChangeParamInfo;

typedef void (*SonixCam_SetProgress)(void *ptrClass, float fProcess);

// Each returns FALSE when no camera is open.
BOOL SonixCam_Init(char *path);
BOOL SonixCam_InitByNumber(int number);
BOOL SonixCam_UnInit(void);
BOOL SonixCam_RestartDevice(void);

BOOL SonixCam_AsicRegisterRead(unsigned short addr, unsigned char *pData, long len);
BOOL SonixCam_AsicRegisterWrite(unsigned short addr, unsigned char *pData, long len);
BOOL SonixCam_XuRead(unsigned char *pData, unsigned int length, unsigned char unitID, unsigned char cs);
BOOL SonixCam_XuWrite(unsigned char *pData, unsigned int length, unsigned char unitID, unsigned char cs);

BOOL SonixCam_SensorRegisterRead(unsigned char slaveId, unsigned short addr, unsigned short addrLen, unsigned char *pData, int len, BOOL pollSCL);
BOOL SonixCam_SensorRegisterWrite(unsigned char slaveId, unsigned short addr, unsigned short addrLen, unsigned char *pData, int len, BOOL pollSCL);
BOOL SonixCam_SensorRegisterCustomRead(unsigned char slaveId, unsigned short addr, unsigned short addrLen, unsigned char *pData, int len, BOOL pollSCL);
BOOL SonixCam_SensorRegisterCustomWrite(unsigned char slaveId, unsigned short addr, unsigned short addrLen, unsigned char *pData, int len, BOOL pollSCL);

BOOL SonixCam_GetSerialFlashType(SERIAL_FLASH_TYPE *sft, BOOL check);
BOOL SonixCam_GetAsicRomType(DSP_ROM_TYPE *romType, unsigned char *chipID);
BOOL SonixCam_SerialFlashRead(long addr, unsigned char *pData, long len);
BOOL SonixCam_SerialFlashCustomRead(long addr, unsigned char *pData, long len);
BOOL SonixCam_SerialFlashWrite(long addr, unsigned char *pData, long len);
BOOL SonixCam_SerialFlashSectorWrite(long addr, unsigned char *pData, long len, SERIAL_FLASH_TYPE sft);
BOOL SonixCam_SerialFlashSectorCustomWrite(long addr, unsigned char *pData, long len, SERIAL_FLASH_TYPE sft);
BOOL SonixCam_DisableSerialFlashWriteProtect(SERIAL_FLASH_TYPE sft);
BOOL SonixCam_EraseSerialFlash(SERIAL_FLASH_TYPE sft);
BOOL SonixCam_EraseSectorFlash(long addr, SERIAL_FLASH_TYPE sft);
BOOL SonixCam_EraseBlockFlash(long addr, SERIAL_FLASH_TYPE sft);

BOOL SonixCam_GetFwVersion(unsigned char *pData, long len, BOOL bNormalExport);
BOOL SonixCam_GetFwVersionFromFile(unsigned char *pFW, unsigned char *pData, long len, BOOL bNormalExport);
BOOL SonixCam_GetFwVersionEx(DSP_ROM_TYPE romType, unsigned char *pData, long len, BOOL bNormalExport);
BOOL SonixCam_GetFwVersionFromChip(unsigned char *pData, long len, BOOL bNormalExport);
BOOL SonixCam_GetManufacturer(unsigned char *pData, long len);
BOOL SonixCam_GetProduct(unsigned char *pData, long len);
BOOL SonixCam_GetVidPid(unsigned char *pData, long len);
BOOL SonixCam_GetString3(unsigned char *pData, long len);
BOOL SonixCam_GetInterface(unsigned char *pData, long len);
BOOL SonixCam_GetSerialNumber(unsigned char *pData, long len);

BOOL SonixCam_BurnerFW(unsigned char *pFwBuffer, LONG lFwLength, SonixCam_SetProgress setProgress, void *ptrClass, SERIAL_FLASH_TYPE sft, BOOL bFullCheckFW);
BOOL SonixCam_CustomBurnerFW(ChangeParamInfo paramInfo, unsigned char *pFwBuffer, LONG lFwLength, SonixCam_SetProgress setProgress, void *ptrClass, SERIAL_FLASH_TYPE sft, BOOL bFullCheckFW);
BOOL SonixCam_WriteFwToFlash(unsigned char *pFwBuffer, LONG lFwLength, SonixCam_SetProgress setProgress, void *ptrClass, BOOL bFullCheckFW);
BOOL SonixCam_ExportFW(unsigned char *pFwBuffer, LONG lFwLength, SonixCam_SetProgress setProgress, void *ptrClass);
BOOL SonixCam_SetParamTableFormFWFile(unsigned char *pFW, long lFwLength, ChangeParamInfo paramInfo, SonixCam_SetProgress setProgress, void *ptrClass, SERIAL_FLASH_TYPE sft, char *pLogFilePath, BOOL bFullCheckFW);

#endif
