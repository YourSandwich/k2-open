/* master-server 1.1.8.0's ConfigFile/FileManager.c, 1:1 reference: the table of 186 paths and shell command templates
 * that FileManagerInit fills at start (Main.c), the three work dirs, the locked write and read of a whole file, a
 * file's size and one getter per slot. Built optimised and fortified as stock (tests/master_server/build.sh). */
#include "FileManager.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "SystemCmd.h"
#include "logc.h"

static pthread_mutex_t fileManagerLock;
static char defaultSystemConfigPath[256];
static char defaultSystemVersionPath[256];
static char defaultCxswParamsPath[256];
static char defaultUserPrintReferPath[256];
static char defaultFileIconPath[256];
static char defaultFilePreviewPath[256];
static char defaultFilePrintPhotoPath[256];
static char defaultFolderIconPath[256];
static char defaultErrorCodeMapPath[256];
static char defaultAudioPath[256];
static char defaultAutoPressureAdvanceTestpadvancePath[256];
static char defaultAutoPressureAdvanceMultiPath[256];
static char defaultAutoPressureAdvanceTestpadvanceProductTestPath[256];
static char defaultAutoEmPath[256];
static char defaultLaserTestLinePath[256];
static char defaultAutoLaserTestPath[256];
static char defaultLaserOffsetCorrectionPath[256];
static char defaultLaserOffsetCorrection02mmPath[256];
static char defaultLineWidthHeightPath[256];
static char defaultSourceHanSansCNNormalPath[256];
static char defaultUIResourceK1Path[256];
static char defaultUIResourceK1MaxPath[256];
static char defaultDefDataPath[256];
static char defaultDefDataMaterialPath[256];
static char varLogMessagesPath[256];
static char overlayUpperPath[256];
static char cloudPath[256];
static char configPath[256];
static char boxPath[256];
static char remainMaterialDataPath[256];
static char logPath[256];
static char logConfigPath[256];
static char printerDataLogsPath[256];
static char aiImagePath[256];
static char layersImagePath[256];
static char printerUIPath[256];
static char printStatusPath[256];
static char mainCapturePath[256];
static char aiImageCapturePath[256];
static char upgradePath[256];
static char upgradeInfoPath[256];
static char timelapseMainOutputPath[256];
static char delayImagePath[256];
static char delayImageInfoPath[256];
static char delayImageCoverPath[256];
static char delayImageVideoPath[256];
static char faultCodePath[256];
static char faultCodeInfoPath[256];
static char systemConfigPath[256];
static char systemVersionPath[256];
static char userDataNotDeletedPath[256];
static char cxswParamsPath[256];
static char tbInfoPath[256];
static char cloudPrinterInfoPath[256];
static char iotprintInfoPath[256];
static char userInfoPath[256];
static char userPrintReferPath[256];
static char httpdConfPath[256];
static char historyPath[256];
static char printHistoryRecordPath[256];
static char historyHumbnailPath[256];
static char boxConfigPath[256];
static char boxLocalMcolorMatchPath[256];
static char localColorMatchInfoPath[256];
static char boxUdiskMcolorMatchPath[256];
static char udiskColorMatchInfoPath[256];
static char materialBoxInfoPath[256];
static char materialModifyInfoPath[256];
static char materialBoxConfigPath[256];
static char materialDatabasePath[256];
static char tnDataPath[256];
static char boxUsrMaterialPath[256];
static char usrMaterialPath[256];
static char tmpCrealityPath[256];
static char tmpMonitorExecuteRunPath[256];
static char tmpFactoryTestPath[256];
static char tmpMachineTestPath[256];
static char tmpMachineBeltTestPath[256];
static char tmpGcodeFileInfoPath[256];
static char tmpHumbnailPath[256];
static char tmpOriginalPath[256];
static char tmpReadmeSystemInfoPath[256];
static char tmpTempImagePath[256];
static char tmpCurrentPrintImagePath[256];
static char localGcodePath[256];
static char localGcodeFileInfoPath[256];
static char localGcodeHumbnailPath[256];
static char localGcodeOriginalPath[256];
static char udiskGcodePath[256];
static char udiskGcodeFileInfoPath[256];
static char udiskGcodeHumbnailPath[256];
static char udiskGcodeOriginalPath[256];
static char dotUdiskGcodePath[256];
static char mntExUDISKPath[256];
static char mntSDCARDPath[256];
static char tmpBindQrcodePath[256];
static char tmpUserServiceQrcodePath[256];
static char crealityPath[256];
static char userdataPath[256];
static char debugModePath[256];
static char stopErrorPath[256];
static char userAgreeRootPath[256];
static char configPrinterInfoPath[256];
static char guiConfigPath[256];
static char printFileNamePath[256];
static char printerDataConfigPath[256];
static char printerCfgPath[256];
static char factoryPrinterCfgPath[256];
static char printerDataGcodesPath[256];
static char mcuBinPath[256];
static char userAvatarPath[256];
static char currentWorkInfoPath[256];
static char laserOffsetInfoPath[256];
static char zPosPath[256];
static char deviceStructureConfigPath[256];
static char camDetectConfigPath[256];
static char printParaConfigPath[256];
static char structHeatMorphInfoPath[256];
static char mntUDISKPath[256];
static char machineProductionInfoPath[256];
static char multiColorDataPath[256];
static char materialOptionPath[256];
static char materialDryInfoPath[256];
static char camVersionPath[256];
static char mntExUDISKCustomServerConfigPath[256];
static char produceInfoPath[256];
static char machineTestInfoPath[256];
static char exportLog7zPath[256];
static char crealityTmpPath[256];
static char crealityTmpPointCloudPath[256];
static char pointCloudScanTablePointPath[256];
static char pointCloudScanFirstLayerPointPath[256];
static char pointCloudGcodeReductionPointPath[256];
static char pointCloudLaserOffsetCorrectionPointPath[256];
static char pointCloudLaserOffsetCorrectionTablePcPath[256];
static char pointCloudLaserOffsetCorrectionScanPcPath[256];
static char pointCloudLaserOffsetCorrectionPointExp1000Path[256];
static char pointCloudLaserOffsetCorrectionPointExp2000Path[256];
static char pointCloudLaserOffsetTablePointPath[256];
static char pointCloudScanFlowTablePointPath[256];
static char pointCloudScanFlowLinePointPath[256];
static char pointCloudScanLinePointPath[256];
static char pointCloudLaserAutoTestTablePointPath[256];
static char pointCloudLaserAutoTestLinePointPath[256];
static char pointCloudLineHightTablePcPath[256];
static char pointCloudLineHightLinePcPath[256];
static char otaGetCurrentVersionScript[256];
static char otaLocalUpdateScript[256];
static char otaGetBoardNameScript[256];
static char audioSettingScript[256];
static char brightnessScript[256];
static char ffmpegCmd[256];
static char getSnCmd[256];
static char getMacCmd[256];
static char getModelCmd[256];
static char timezoneScript[256];
static char aplayCmd[256];
static char webrtcRestartCmd[256];
static char reportCmd[256];
static char zipLogsPasswordCmd[256];
static char zipLogsCmd[256];
static char getMachineSnCmd[256];
static char clearMachineSnCmd[256];
static char getStructureVersionCmd[256];
static char clearStructureVersionCmd[256];
static char getCustomerIdCmd[256];
static char clearCustomerIdCmd[256];
static char tmpUvcFifoPath[256];
static char tmpKlippyClientPath[256];
static char tmpKlippyUdsPath[256];
static char tmpAiClentUdsPath[256];
static char tmpAiServerUdsPath[256];
static char swdUpdateCmd[256];
static char swdUpdateProgressCmd[256];
static char klipperRestartCmd[256];
static char wipePartCmd[256];
static char wipeAllCmd[256];
static char screenOffCmd[256];
static char screenOnCmd[256];
static char chamberCamPowerOnCmd[256];
static char chamberCamPowerOffCmd[256];
static char chamberCamPowerRestartCmd[256];
static char swupdateLogPath[256];
static char certServerKeyPath[256];
static char certServerCrtPath[256];
static char certCacertPath[256];

#define SLOT(name) name, sizeof(name)

int FileManagerInit(void)
{
    pthread_mutex_init(&fileManagerLock, NULL);
    snprintf(SLOT(defaultSystemConfigPath), "%s/%s", "/etc/sysConfig", "system_config.json");
    snprintf(SLOT(defaultSystemVersionPath), "%s/%s", "/etc/sysConfig", "system_version.json");
    snprintf(SLOT(defaultCxswParamsPath), "%s/%s", "/etc/sysConfig", "cxsw_params.json");
    snprintf(SLOT(defaultUserPrintReferPath), "%s/%s", "/etc/sysConfig", "user_print_refer.json");
    snprintf(SLOT(defaultFileIconPath), "%s/%s", "/etc/sysConfig", "defData/file_icon.png");
    snprintf(SLOT(defaultFilePreviewPath), "%s/%s", "/etc/sysConfig", "defData/file_preview.png");
    snprintf(SLOT(defaultFilePrintPhotoPath), "%s/%s", "/etc/sysConfig", "defData/file_print_photo.png");
    snprintf(SLOT(defaultFolderIconPath), "%s/%s", "/etc/sysConfig", "defData/folder_icon.png");
    snprintf(SLOT(defaultErrorCodeMapPath), "%s/%s", "/etc/sysConfig", "defData/error_code_map.json");
    snprintf(SLOT(defaultAudioPath), "%s/%s", "/etc/sysConfig", "audio");
    snprintf(SLOT(defaultAutoPressureAdvanceTestpadvancePath), "%s/%s", "/etc/sysConfig",
             "defData/Auto_pressure_advance_testpadvance.gcode");
    snprintf(SLOT(defaultAutoPressureAdvanceMultiPath), "%s/%s", "/etc/sysConfig",
             "defData/Auto_pressure_advance_multi.gcode");
    snprintf(SLOT(defaultAutoPressureAdvanceTestpadvanceProductTestPath), "%s/%s", "/etc/sysConfig",
             "defData/Auto_pressure_advance_testpadvance_product_test.gcode");
    snprintf(SLOT(defaultAutoEmPath), "%s/%s", "/etc/sysConfig", "defData/Auto_Em.gcode");
    snprintf(SLOT(defaultLaserTestLinePath), "%s/%s", "/etc/sysConfig", "defData/laser_test_line.gcode");
    snprintf(SLOT(defaultAutoLaserTestPath), "%s/%s", "/etc/sysConfig", "defData/auto_laser_test.gcode");
    snprintf(SLOT(defaultLaserOffsetCorrectionPath), "%s/%s", "/etc/sysConfig",
             "defData/laser_offset_correction.gcode");
    snprintf(SLOT(defaultLaserOffsetCorrection02mmPath), "%s/%s", "/etc/sysConfig",
             "defData/laser_offset_correction_0.2mm.gcode");
    snprintf(SLOT(defaultLineWidthHeightPath), "%s/%s", "/etc/sysConfig", "defData/line_width_height.gcode");
    snprintf(SLOT(defaultSourceHanSansCNNormalPath), "%s/%s", "/etc/sysConfig", "defData/SourceHanSansCN-Normal.otf");
    snprintf(SLOT(defaultUIResourceK1Path), "%s/%s", "/etc/sysConfig", "UIResource/K1/");
    snprintf(SLOT(defaultUIResourceK1MaxPath), "%s/%s", "/etc/sysConfig", "UIResource/K1_Max/");
    snprintf(SLOT(defaultDefDataPath), "%s/%s", "/etc/sysConfig", "defData");
    snprintf(SLOT(defaultDefDataMaterialPath), "%s/%s", "/etc/sysConfig", "defData/material");
    strcpy(varLogMessagesPath, "/var/log/messages");
    strcpy(overlayUpperPath, "/overlay/upper");
    snprintf(SLOT(cloudPath), "%s/%s", "/mnt/UDISK", "creality/userdata/cloud");
    snprintf(SLOT(configPath), "%s/%s", "/mnt/UDISK", "creality/userdata/config");
    snprintf(SLOT(boxPath), "%s/%s", "/mnt/UDISK", "creality/userdata/box");
    snprintf(SLOT(remainMaterialDataPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box",
             "remain_material_data.json");
    snprintf(SLOT(logPath), "%s/%s/", "/mnt/UDISK", "creality/userdata/log");
    snprintf(SLOT(logConfigPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/log", "log_config.json");
    snprintf(SLOT(printerDataLogsPath), "%s/%s/", "/mnt/UDISK", "printer_data/logs");
    snprintf(SLOT(aiImagePath), "%s/%s", "/mnt/UDISK", "ai_image");
    snprintf(SLOT(layersImagePath), "%s/%s", "/mnt/UDISK", "layers_image");
    snprintf(SLOT(printerUIPath), "%s/%s", "/usr/bin", "PrinterUI");
    snprintf(SLOT(printStatusPath), "%s/%s", "/usr/bin", "PrinterUI/printStatus.ini");
    snprintf(SLOT(mainCapturePath), "%s/%s/%s%s", "/mnt/UDISK", "ai_image", "main_capture", ".bmp");
    snprintf(SLOT(aiImageCapturePath), "%s/%s", "/mnt/UDISK", "ai_image");
    snprintf(SLOT(upgradePath), "%s/%s/", "/mnt/UDISK", "creality/upgrade");
    snprintf(SLOT(upgradeInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/upgrade", "upgrade_info.json");
    snprintf(SLOT(timelapseMainOutputPath), "%s/%s", "/mnt/UDISK", "timelapse/main_output.h264");
    snprintf(SLOT(delayImagePath), "%s/%s", "/mnt/UDISK", "creality/userdata/delay_image");
    snprintf(SLOT(delayImageInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/delay_image",
             "delay_image_info.json");
    snprintf(SLOT(delayImageCoverPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/delay_image", "cover");
    snprintf(SLOT(delayImageVideoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/delay_image", "video");
    snprintf(SLOT(faultCodePath), "%s/%s", "/mnt/UDISK", "creality/userdata/fault_code");
    snprintf(SLOT(faultCodeInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/fault_code", "fault_code_info.json");
    snprintf(SLOT(systemConfigPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "system_config.json");
    snprintf(SLOT(systemVersionPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "system_version.json");
    snprintf(SLOT(userDataNotDeletedPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config",
             "user_data_not_deleted.json");
    snprintf(SLOT(cxswParamsPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/cloud", "cxsw_params.json");
    snprintf(SLOT(tbInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/cloud", "tb_info.json");
    snprintf(SLOT(cloudPrinterInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/cloud", "printer_info.json");
    snprintf(SLOT(iotprintInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/cloud", "iotprint_info.json");
    snprintf(SLOT(userInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/cloud", "user_info.json");
    snprintf(SLOT(userPrintReferPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "user_print_refer.json");
    snprintf(SLOT(httpdConfPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "httpd.conf");
    snprintf(SLOT(historyPath), "%s/%s", "/mnt/UDISK", "creality/userdata/history");
    snprintf(SLOT(printHistoryRecordPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/history",
             "print_history_record.json");
    snprintf(SLOT(historyHumbnailPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/history", "humbnail");
    snprintf(SLOT(boxConfigPath), "%s/%s", "/mnt/UDISK", "creality/userdata/box");
    snprintf(SLOT(boxLocalMcolorMatchPath), "%s/%s", "/mnt/UDISK", "creality/userdata/box/local_mcolor_match");
    snprintf(SLOT(localColorMatchInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box/local_mcolor_match",
             "local_color_match_info.json");
    snprintf(SLOT(boxUdiskMcolorMatchPath), "%s/%s", "/mnt/UDISK", "creality/userdata/box/udisk_mcolor_match");
    snprintf(SLOT(udiskColorMatchInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box/udisk_mcolor_match",
             "udisk_color_match_info.json");
    snprintf(SLOT(materialBoxInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box", "material_box_info.json");
    snprintf(SLOT(materialModifyInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box",
             "material_modify_info.json");
    snprintf(SLOT(materialBoxConfigPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box",
             "material_box_config.json");
    snprintf(SLOT(materialDatabasePath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box", "material_database.json");
    snprintf(SLOT(tnDataPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box", "tn_data.json");
    snprintf(SLOT(boxUsrMaterialPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box", "usrMaterial");
    snprintf(SLOT(usrMaterialPath), "%s/%s/%s/%s", "/mnt/UDISK", "creality/userdata/box", "usrMaterial",
             "usrMaterial.json");
    strcpy(tmpCrealityPath, "/tmp/creality");
    snprintf(SLOT(tmpMonitorExecuteRunPath), "%s/%s", "/tmp/creality", "monitor_execute_run");
    snprintf(SLOT(tmpFactoryTestPath), "%s/%s", "/tmp/creality", "factory_test");
    snprintf(SLOT(tmpMachineTestPath), "%s/%s", "/tmp/creality", "machine_test");
    snprintf(SLOT(tmpMachineBeltTestPath), "%s/%s", "/tmp/creality", "machine_belt_test");
    snprintf(SLOT(tmpGcodeFileInfoPath), "%s/%s", "/tmp/creality", "gcode_file_info.json");
    snprintf(SLOT(tmpHumbnailPath), "%s/%s", "/tmp/creality", "humbnail");
    snprintf(SLOT(tmpOriginalPath), "%s/%s", "/tmp/creality", "original");
    snprintf(SLOT(tmpReadmeSystemInfoPath), "%s/%s", "/tmp/creality", "readme_system_info.json");
    snprintf(SLOT(tmpTempImagePath), "%s/%s/%s", "/tmp/creality", "original", "temp_image.png");
    snprintf(SLOT(tmpCurrentPrintImagePath), "%s/%s/%s", "/tmp/creality", "original", "current_print_image.png");
    snprintf(SLOT(localGcodePath), "%s/%s/%s", "/mnt/UDISK", "creality", "local_gcode");
    snprintf(SLOT(localGcodeFileInfoPath), "%s/%s/%s/%s", "/mnt/UDISK", "creality", "local_gcode",
             "local_gcode_file_info.json");
    snprintf(SLOT(localGcodeHumbnailPath), "%s/%s/%s/%s", "/mnt/UDISK", "creality", "local_gcode", "humbnail");
    snprintf(SLOT(localGcodeOriginalPath), "%s/%s/%s/%s", "/mnt/UDISK", "creality", "local_gcode", "original");
    snprintf(SLOT(udiskGcodePath), "%s/%s/%s", "/mnt/UDISK", "creality", "udisk_gcode");
    snprintf(SLOT(udiskGcodeFileInfoPath), "%s/%s/%s/%s", "/mnt/UDISK", "creality", "udisk_gcode",
             "udisk_gcode_file_info.json");
    snprintf(SLOT(udiskGcodeHumbnailPath), "%s/%s/%s/%s", "/mnt/UDISK", "creality", "udisk_gcode", "humbnail");
    snprintf(SLOT(udiskGcodeOriginalPath), "%s/%s/%s/%s", "/mnt/UDISK", "creality", "udisk_gcode", "original");
    snprintf(SLOT(dotUdiskGcodePath), "%s/%s/%s", "/mnt/UDISK", "creality", ".udisk_gcode");
    strcpy(mntExUDISKPath, "/mnt/exUDISK");
    strcpy(mntSDCARDPath, "/mnt/SDCARD");
    snprintf(SLOT(tmpBindQrcodePath), "%s/%s", "/tmp/creality", "bind_qrcode.png");
    snprintf(SLOT(tmpUserServiceQrcodePath), "%s/%s", "/tmp/creality", "user_service_qrcode.png");
    snprintf(SLOT(crealityPath), "%s/%s/", "/mnt/UDISK", "creality");
    snprintf(SLOT(userdataPath), "%s/%s/", "/mnt/UDISK", "creality/userdata");
    snprintf(SLOT(debugModePath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata", "debug_mode");
    snprintf(SLOT(stopErrorPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata", "stop_error");
    snprintf(SLOT(userAgreeRootPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata", "user_agree_root");
    snprintf(SLOT(configPrinterInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "printer_info.json");
    snprintf(SLOT(guiConfigPath), "%s/%s", "/mnt/UDISK", "creality/gui/config");
    snprintf(SLOT(printFileNamePath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "print_file_name.json");
    snprintf(SLOT(printerDataConfigPath), "%s/%s", "/mnt/UDISK", "printer_data/config");
    snprintf(SLOT(printerCfgPath), "%s/%s/%s", "/mnt/UDISK", "printer_data/config", "printer.cfg");
    snprintf(SLOT(factoryPrinterCfgPath), "%s/%s/%s", "/mnt/UDISK", "printer_data/config", "factory_printer.cfg");
    snprintf(SLOT(printerDataGcodesPath), "%s/%s", "/mnt/UDISK", "printer_data/gcodes");
    snprintf(SLOT(mcuBinPath), "%s/%s", "/mnt/UDISK", "mcu.bin");
    snprintf(SLOT(userAvatarPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "user_avatar.png");
    snprintf(SLOT(currentWorkInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "current_work_info.json");
    snprintf(SLOT(laserOffsetInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "laser_offset_info.json");
    snprintf(SLOT(zPosPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "z_pos.json");
    snprintf(SLOT(deviceStructureConfigPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config",
             "device_structure_config.json");
    snprintf(SLOT(camDetectConfigPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "cam_detect_config.json");
    snprintf(SLOT(printParaConfigPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "print_para_config.json");
    snprintf(SLOT(structHeatMorphInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config",
             "struct_heat_morph_info.json");
    strcpy(mntUDISKPath, "/mnt/UDISK");
    snprintf(SLOT(machineProductionInfoPath), "%s/%s", "/mnt/UDISK", "machine_production_info");
    snprintf(SLOT(multiColorDataPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box", "multiColorData.json");
    snprintf(SLOT(materialOptionPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box", "material_option.json");
    snprintf(SLOT(materialDryInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/box", "material_dry_info.json");
    snprintf(SLOT(camVersionPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/config", "cam_version.json");
    snprintf(SLOT(mntExUDISKCustomServerConfigPath), "%s/%s", "/mnt/exUDISK", "custom_server_config");
    snprintf(SLOT(produceInfoPath), "%s/%s", "/mnt/UDISK", "creality/produceInfo");
    snprintf(SLOT(machineTestInfoPath), "%s/%s/%s", "/mnt/UDISK", "creality/produceInfo", "machine_test_info.json");
    snprintf(SLOT(exportLog7zPath), "%s/%s/%s", "/mnt/UDISK", "creality/userdata/log", "export_log_7z.temp");
    snprintf(SLOT(crealityTmpPath), "%s/%s/", "/mnt/UDISK", "creality/tmp");
    snprintf(SLOT(crealityTmpPointCloudPath), "%s/%s/", "/mnt/UDISK", "creality/tmp/pointCloud");
    snprintf(SLOT(pointCloudScanTablePointPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "scan_table_point.temp");
    snprintf(SLOT(pointCloudScanFirstLayerPointPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "scan_first_layer_point.temp");
    snprintf(SLOT(pointCloudGcodeReductionPointPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "gcode_reduction_point.temp");
    snprintf(SLOT(pointCloudLaserOffsetCorrectionPointPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "laser_offset_correction_point.temp");
    snprintf(SLOT(pointCloudLaserOffsetCorrectionTablePcPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "laser_offset_correction_table_pc.temp");
    snprintf(SLOT(pointCloudLaserOffsetCorrectionScanPcPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "laser_offset_correction_scan_pc.temp");
    snprintf(SLOT(pointCloudLaserOffsetCorrectionPointExp1000Path), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "laser_offset_correction_point_exp1000.temp");
    snprintf(SLOT(pointCloudLaserOffsetCorrectionPointExp2000Path), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "laser_offset_correction_point_exp2000.temp");
    snprintf(SLOT(pointCloudLaserOffsetTablePointPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "laser_offset_table_point.temp");
    snprintf(SLOT(pointCloudScanFlowTablePointPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "scan_flow_table_point.temp");
    snprintf(SLOT(pointCloudScanFlowLinePointPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "scan_flow_line_point.temp");
    snprintf(SLOT(pointCloudScanLinePointPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "scan_line_point.temp");
    snprintf(SLOT(pointCloudLaserAutoTestTablePointPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "laser_auto_test_table_point.temp");
    snprintf(SLOT(pointCloudLaserAutoTestLinePointPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "laser_auto_test_line_point.temp");
    snprintf(SLOT(pointCloudLineHightTablePcPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "line_hight_table_pc.tmp");
    snprintf(SLOT(pointCloudLineHightLinePcPath), "%s/%s/%s", "/mnt/UDISK", "creality/tmp/pointCloud",
             "line_hight_line_pc.tmp");
    snprintf(SLOT(otaGetCurrentVersionScript), "%s/%s", "/etc/ota_bin", "get_ota_current_version.sh");
    snprintf(SLOT(otaLocalUpdateScript), "%s/%s", "/etc/ota_bin", "local_ota_update.sh");
    snprintf(SLOT(otaGetBoardNameScript), "%s/%s", "/etc/ota_bin", "get_ota_board_name.sh");
    strcpy(audioSettingScript, "audio_setting.sh");
    strcpy(brightnessScript, "brightness.sh");
    strcpy(ffmpegCmd, "/usr/bin/ffmpeg -framerate %d -i %s -vcodec copy -y -f mp4 %s");
    strcpy(getSnCmd, "/usr/bin/get_sn_mac.sh sn");
    strcpy(getMacCmd, "/usr/bin/get_sn_mac.sh mac");
    strcpy(getModelCmd, "/usr/bin/get_sn_mac.sh model");
    strcpy(audioSettingScript, "audio_setting.sh");
    strcpy(brightnessScript, "brightness.sh");
    strcpy(timezoneScript, "timezone.sh");
    strcpy(aplayCmd, "aplay %s");
    strcpy(webrtcRestartCmd, "SERVER_NUM=%d /etc/init.d/webrtc restart");
    strcpy(reportCmd, "/usr/bin/report.sh %s");
    strcpy(zipLogsPasswordCmd, "/usr/bin/7z a -bsp1 -bso0 -mmt1 -mx=1 -mhe=on -p'%s' %s %s %s %s %s %s %s %s %s %s %s");
    strcpy(zipLogsCmd, "/usr/bin/7z a -bsp1 -bso0 -mmt1 -mx=1 -mhe=on %s %s %s %s %s %s %s %s %s %s %s");
    strcpy(getMachineSnCmd, "/usr/bin/get_sn_mac.sh machine_sn");
    strcpy(clearMachineSnCmd, "/usr/bin/clear_sn_mac.sh machine_sn %s");
    strcpy(getStructureVersionCmd, "/usr/bin/get_sn_mac.sh structure_version");
    strcpy(clearStructureVersionCmd, "/usr/bin/clear_sn_mac.sh structure_version %d");
    strcpy(getCustomerIdCmd, "/usr/bin/get_sn_mac.sh customer_id");
    strcpy(clearCustomerIdCmd, "/usr/bin/clear_sn_mac.sh customer_id %d");
    strcpy(tmpUvcFifoPath, "/tmp/uvc_fifo");
    strcpy(tmpKlippyClientPath, "/tmp/klippy_client");
    strcpy(tmpKlippyUdsPath, "/tmp/klippy_uds");
    strcpy(tmpAiClentUdsPath, "/tmp/ai_clent_uds");
    strcpy(tmpAiServerUdsPath, "/tmp/ai_server_uds");
    strcpy(swdUpdateCmd, "echo 1 > /sys/devices/platform/swd/swd_update");
    strcpy(swdUpdateProgressCmd, "cat /sys/devices/platform/swd/update_progress");
    strcpy(klipperRestartCmd, "/etc/init.d/klipper restart");
    strcpy(wipePartCmd, "echo \"part\" | nc -U /var/run/wipe.sock");
    strcpy(wipeAllCmd, "echo \"all\" | nc -U /var/run/wipe.sock");
    strcpy(screenOffCmd, "screen.sh off");
    strcpy(screenOnCmd, "screen.sh on");
    strcpy(chamberCamPowerOnCmd, "/usr/bin/chamber_cam_power.sh on");
    strcpy(chamberCamPowerOffCmd, "/usr/bin/chamber_cam_power.sh off");
    strcpy(chamberCamPowerRestartCmd, "/usr/bin/chamber_cam_power.sh restart");
    snprintf(SLOT(swupdateLogPath), "%s/%s", "/mnt/UDISK", "swupdate.log");
    snprintf(SLOT(certServerKeyPath), "%s/%s", "/usr/share/cert", "server.key");
    snprintf(SLOT(certServerCrtPath), "%s/%s", "/usr/share/cert", "server.crt");
    snprintf(SLOT(certCacertPath), "%s/%s", "/usr/share/cert", "cacert.pem");
    return 0;
}

#undef SLOT

int FileManagerMakeWorkDirs(void)
{
    char cmd[300];
    char out[1024];

    if (access(crealityTmpPointCloudPath, F_OK) != 0) {
        memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", crealityTmpPointCloudPath);
        memset(out, 0, sizeof(out));
        if (SystemCmdGetOutput(cmd, out, sizeof(out)) == 0)
            logcImpl(2, "ConfigFile/FileManager.c:474", "system fail! res = %s\n", out);
    }
    if (access(tmpCrealityPath, F_OK) != 0) {
        memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", tmpCrealityPath);
        memset(out, 0, sizeof(out));
        if (SystemCmdGetOutput(cmd, out, sizeof(out)) == 0)
            logcImpl(2, "ConfigFile/FileManager.c:484", "system fail! res = %s\n", out);
    }
    if (access(guiConfigPath, F_OK) != 0) {
        memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", guiConfigPath);
        memset(out, 0, sizeof(out));
        if (SystemCmdGetOutput(cmd, out, sizeof(out)) == 0)
            logcImpl(2, "ConfigFile/FileManager.c:495", "system fail! res = %s\n", out);
    }
    return 0;
}

unsigned int FileManagerWriteFile(const char *path, const char *data, int size)
{
    FILE *fp;
    unsigned int done;
    size_t n;

    pthread_mutex_lock(&fileManagerLock);
    fp = fopen(path, "wb");
    if (fp == NULL) {
        logcImpl(2, "ConfigFile/FileManager.c:515", "open '%s' file fail\n", path);
        pthread_mutex_unlock(&fileManagerLock);
        return (unsigned int)-1;
    }
    done = 0;
    n = size > 1023 ? 1024 : (size_t)size;
    while ((n = fwrite(data + done, 1, n, fp)) != 0) {
        done += n;
        if (done >= (unsigned int)size)
            break;
        n = size - done;
        if (n > 1023)
            n = 1024;
    }
    fflush(fp);
    fsync(fileno(fp));
    fclose(fp);
    pthread_mutex_unlock(&fileManagerLock);
    return done;
}

unsigned int FileManagerReadFile(const char *path, char *buf, unsigned int size)
{
    FILE *fp;
    char chunk[1024];
    size_t n;
    unsigned int total;

    pthread_mutex_lock(&fileManagerLock);
    fp = fopen(path, "rb");
    if (fp == NULL) {
        logcImpl(2, "ConfigFile/FileManager.c:557", "open '%s' file fail\n", path);
        pthread_mutex_unlock(&fileManagerLock);
        return (unsigned int)-1;
    }
    total = 0;
    while ((n = fread(chunk, 1, sizeof(chunk), fp)) != 0) {
        if (total + n >= size) {
            memcpy(buf + total, chunk, size - 1 - total);
            total = size - 1;
            break;
        }
        memcpy(buf + total, chunk, n);
        memset(chunk, 0, sizeof(chunk));
        total += n;
    }
    buf[total] = '\0';
    fclose(fp);
    pthread_mutex_unlock(&fileManagerLock);
    return total;
}

int FileManagerGetFileSize(const char *path)
{
    struct stat st;

    if (path == NULL)
        return 0;
    stat(path, &st);
    return st.st_size;
}

char *FileManagerGetDefaultSystemConfigPath(void)
{
    return defaultSystemConfigPath;
}

char *FileManagerGetDefaultSystemVersionPath(void)
{
    return defaultSystemVersionPath;
}

char *FileManagerGetDefaultCxswParamsPath(void)
{
    return defaultCxswParamsPath;
}

char *FileManagerGetDefaultUserPrintReferPath(void)
{
    return defaultUserPrintReferPath;
}

char *FileManagerGetDefaultFileIconPath(void)
{
    return defaultFileIconPath;
}

char *FileManagerGetDefaultFilePreviewPath(void)
{
    return defaultFilePreviewPath;
}

char *FileManagerGetDefaultFilePrintPhotoPath(void)
{
    return defaultFilePrintPhotoPath;
}

char *FileManagerGetDefaultFolderIconPath(void)
{
    return defaultFolderIconPath;
}

char *FileManagerGetDefaultErrorCodeMapPath(void)
{
    return defaultErrorCodeMapPath;
}

char *FileManagerGetDefaultAudioPath(void)
{
    return defaultAudioPath;
}

char *FileManagerGetVarLogMessagesPath(void)
{
    return varLogMessagesPath;
}

char *FileManagerGetOverlayUpperPath(void)
{
    return overlayUpperPath;
}

char *FileManagerGetSystemConfigPath(void)
{
    return systemConfigPath;
}

char *FileManagerGetSystemVersionPath(void)
{
    return systemVersionPath;
}

char *FileManagerGetUserDataNotDeletedPath(void)
{
    return userDataNotDeletedPath;
}

char *FileManagerGetCxswParamsPath(void)
{
    return cxswParamsPath;
}

char *FileManagerGetTbInfoPath(void)
{
    return tbInfoPath;
}

char *FileManagerGetCloudPrinterInfoPath(void)
{
    return cloudPrinterInfoPath;
}

char *FileManagerGetUserInfoPath(void)
{
    return userInfoPath;
}

char *FileManagerGetIotprintInfoPath(void)
{
    return iotprintInfoPath;
}

char *FileManagerGetUserPrintReferPath(void)
{
    return userPrintReferPath;
}

char *FileManagerGetHttpdConfPath(void)
{
    return httpdConfPath;
}

char *FileManagerGetHistoryPath(void)
{
    return historyPath;
}

char *FileManagerGetPrintHistoryRecordPath(void)
{
    return printHistoryRecordPath;
}

char *FileManagerGetHistoryHumbnailPath(void)
{
    return historyHumbnailPath;
}

char *FileManagerGetCloudPath(void)
{
    return cloudPath;
}

char *FileManagerGetConfigPath(void)
{
    return configPath;
}

char *FileManagerGetBoxPath(void)
{
    return boxPath;
}

char *FileManagerGetRemainMaterialDataPath(void)
{
    return remainMaterialDataPath;
}

char *FileManagerGetLogPath(void)
{
    return logPath;
}

char *FileManagerGetLogConfigPath(void)
{
    return logConfigPath;
}

char *FileManagerGetPrinterDataLogsPath(void)
{
    return printerDataLogsPath;
}

char *FileManagerGetAiImagePath(void)
{
    return aiImagePath;
}

char *FileManagerGetLayersImagePath(void)
{
    return layersImagePath;
}

char *FileManagerGetPrinterUIPath(void)
{
    return printerUIPath;
}

char *FileManagerGetPrintStatusPath(void)
{
    return printStatusPath;
}

char *FileManagerGetMainCapturePath(void)
{
    return mainCapturePath;
}

char *FileManagerGetAiImageCapturePath(void)
{
    return aiImageCapturePath;
}

char *FileManagerGetUpgradePath(void)
{
    return upgradePath;
}

char *FileManagerGetUpgradeInfoPath(void)
{
    return upgradeInfoPath;
}

char *FileManagerGetTimelapseMainOutputPath(void)
{
    return timelapseMainOutputPath;
}

char *FileManagerGetDelayImagePath(void)
{
    return delayImagePath;
}

char *FileManagerGetDelayImageInfoPath(void)
{
    return delayImageInfoPath;
}

char *FileManagerGetDelayImageCoverPath(void)
{
    return delayImageCoverPath;
}

char *FileManagerGetDelayImageVideoPath(void)
{
    return delayImageVideoPath;
}

char *FileManagerGetFaultCodePath(void)
{
    return faultCodePath;
}

char *FileManagerGetFaultCodeInfoPath(void)
{
    return faultCodeInfoPath;
}

char *FileManagerGetBoxConfigPath(void)
{
    return boxConfigPath;
}

char *FileManagerGetBoxLocalMcolorMatchPath(void)
{
    return boxLocalMcolorMatchPath;
}

char *FileManagerGetLocalColorMatchInfoPath(void)
{
    return localColorMatchInfoPath;
}

char *FileManagerGetBoxUdiskMcolorMatchPath(void)
{
    return boxUdiskMcolorMatchPath;
}

char *FileManagerGetUdiskColorMatchInfoPath(void)
{
    return udiskColorMatchInfoPath;
}

char *FileManagerGetMaterialBoxInfoPath(void)
{
    return materialBoxInfoPath;
}

char *FileManagerGetMaterialModifyInfoPath(void)
{
    return materialModifyInfoPath;
}

char *FileManagerGetMaterialBoxConfigPath(void)
{
    return materialBoxConfigPath;
}

char *FileManagerGetMaterialDatabasePath(void)
{
    return materialDatabasePath;
}

char *FileManagerGetTnDataPath(void)
{
    return tnDataPath;
}

char *FileManagerGetBoxUsrMaterialPath(void)
{
    return boxUsrMaterialPath;
}

char *FileManagerGetUsrMaterialPath(void)
{
    return usrMaterialPath;
}

char *FileManagerGetTmpCrealityPath(void)
{
    return tmpCrealityPath;
}

char *FileManagerGetTmpMonitorExecuteRunPath(void)
{
    return tmpMonitorExecuteRunPath;
}

char *FileManagerGetTmpGcodeFileInfoPath(void)
{
    return tmpGcodeFileInfoPath;
}

char *FileManagerGetTmpHumbnailPath(void)
{
    return tmpHumbnailPath;
}

char *FileManagerGetTmpOriginalPath(void)
{
    return tmpOriginalPath;
}

char *FileManagerGetTmpReadmeSystemInfoPath(void)
{
    return tmpReadmeSystemInfoPath;
}

char *FileManagerGetTmpTempImagePath(void)
{
    return tmpTempImagePath;
}

char *FileManagerGetTmpCurrentPrintImagePath(void)
{
    return tmpCurrentPrintImagePath;
}

char *FileManagerGetLocalGcodePath(void)
{
    return localGcodePath;
}

char *FileManagerGetLocalGcodeFileInfoPath(void)
{
    return localGcodeFileInfoPath;
}

char *FileManagerGetLocalGcodeHumbnailPath(void)
{
    return localGcodeHumbnailPath;
}

char *FileManagerGetLocalGcodeOriginalPath(void)
{
    return localGcodeOriginalPath;
}

char *FileManagerGetUdiskGcodePath(void)
{
    return udiskGcodePath;
}

char *FileManagerGetUdiskGcodeFileInfoPath(void)
{
    return udiskGcodeFileInfoPath;
}

char *FileManagerGetUdiskGcodeHumbnailPath(void)
{
    return udiskGcodeHumbnailPath;
}

char *FileManagerGetUdiskGcodeOriginalPath(void)
{
    return udiskGcodeOriginalPath;
}

char *FileManagerGetDotUdiskGcodePath(void)
{
    return dotUdiskGcodePath;
}

char *FileManagerGetMntExUDISKPath(void)
{
    return mntExUDISKPath;
}

char *FileManagerGetMntSDCARDPath(void)
{
    return mntSDCARDPath;
}

char *FileManagerGetTmpBindQrcodePath(void)
{
    return tmpBindQrcodePath;
}

char *FileManagerGetTmpUserServiceQrcodePath(void)
{
    return tmpUserServiceQrcodePath;
}

char *FileManagerGetCrealityPath(void)
{
    return crealityPath;
}

char *FileManagerGetUserdataPath(void)
{
    return userdataPath;
}

char *FileManagerGetDebugModePath(void)
{
    return debugModePath;
}

char *FileManagerGetStopErrorPath(void)
{
    return stopErrorPath;
}

char *FileManagerGetUserAgreeRootPath(void)
{
    return userAgreeRootPath;
}

char *FileManagerGetTmpFactoryTestPath(void)
{
    return tmpFactoryTestPath;
}

char *FileManagerGetTmpMachineTestPath(void)
{
    return tmpMachineTestPath;
}

char *FileManagerGetTmpMachineBeltTestPath(void)
{
    return tmpMachineBeltTestPath;
}

char *FileManagerGetConfigPrinterInfoPath(void)
{
    return configPrinterInfoPath;
}

char *FileManagerGetGuiConfigPath(void)
{
    return guiConfigPath;
}

char *FileManagerGetPrintFileNamePath(void)
{
    return printFileNamePath;
}

char *FileManagerGetPrinterDataConfigPath(void)
{
    return printerDataConfigPath;
}

char *FileManagerGetPrinterCfgPath(void)
{
    return printerCfgPath;
}

char *FileManagerGetFactoryPrinterCfgPath(void)
{
    return factoryPrinterCfgPath;
}

char *FileManagerGetPrinterDataGcodesPath(void)
{
    return printerDataGcodesPath;
}

char *FileManagerGetMcuBinPath(void)
{
    return mcuBinPath;
}

char *FileManagerGetDefaultAutoPressureAdvanceTestpadvancePath(void)
{
    return defaultAutoPressureAdvanceTestpadvancePath;
}

char *FileManagerGetDefaultAutoPressureAdvanceMultiPath(void)
{
    return defaultAutoPressureAdvanceMultiPath;
}

char *FileManagerGetDefaultAutoPressureAdvanceTestpadvanceProductTestPath(void)
{
    return defaultAutoPressureAdvanceTestpadvanceProductTestPath;
}

char *FileManagerGetDefaultAutoEmPath(void)
{
    return defaultAutoEmPath;
}

char *FileManagerGetUserAvatarPath(void)
{
    return userAvatarPath;
}

char *FileManagerGetCurrentWorkInfoPath(void)
{
    return currentWorkInfoPath;
}

char *FileManagerGetLaserOffsetInfoPath(void)
{
    return laserOffsetInfoPath;
}

char *FileManagerGetZPosPath(void)
{
    return zPosPath;
}

char *FileManagerGetDeviceStructureConfigPath(void)
{
    return deviceStructureConfigPath;
}

char *FileManagerGetCamDetectConfigPath(void)
{
    return camDetectConfigPath;
}

char *FileManagerGetPrintParaConfigPath(void)
{
    return printParaConfigPath;
}

char *FileManagerGetStructHeatMorphInfoPath(void)
{
    return structHeatMorphInfoPath;
}

char *FileManagerGetMntUDISKPath(void)
{
    return mntUDISKPath;
}

char *FileManagerGetMachineProductionInfoPath(void)
{
    return machineProductionInfoPath;
}

char *FileManagerGetDefaultLaserTestLinePath(void)
{
    return defaultLaserTestLinePath;
}

char *FileManagerGetDefaultAutoLaserTestPath(void)
{
    return defaultAutoLaserTestPath;
}

char *FileManagerGetDefaultLaserOffsetCorrectionPath(void)
{
    return defaultLaserOffsetCorrectionPath;
}

char *FileManagerGetDefaultLaserOffsetCorrection02mmPath(void)
{
    return defaultLaserOffsetCorrection02mmPath;
}

char *FileManagerGetDefaultLineWidthHeightPath(void)
{
    return defaultLineWidthHeightPath;
}

char *FileManagerGetDefaultSourceHanSansCNNormalPath(void)
{
    return defaultSourceHanSansCNNormalPath;
}

char *FileManagerGetDefaultUIResourceK1Path(void)
{
    return defaultUIResourceK1Path;
}

char *FileManagerGetDefaultUIResourceK1MaxPath(void)
{
    return defaultUIResourceK1MaxPath;
}

char *FileManagerGetDefaultDefDataPath(void)
{
    return defaultDefDataPath;
}

char *FileManagerGetDefaultDefDataMaterialPath(void)
{
    return defaultDefDataMaterialPath;
}

char *FileManagerGetMultiColorDataPath(void)
{
    return multiColorDataPath;
}

char *FileManagerGetMaterialOptionPath(void)
{
    return materialOptionPath;
}

char *FileManagerGetMaterialDryInfoPath(void)
{
    return materialDryInfoPath;
}

const char *FileManagerGet485McuVersionPath(void)
{
    return "/tmp/.485_mcu_version";
}

const char *FileManagerGetMcuVersionPath(void)
{
    return "/tmp/.mcu_version";
}

char *FileManagerGetCamVersionPath(void)
{
    return camVersionPath;
}

char *FileManagerGetMntExUDISKCustomServerConfigPath(void)
{
    return mntExUDISKCustomServerConfigPath;
}

char *FileManagerGetProduceInfoPath(void)
{
    return produceInfoPath;
}

char *FileManagerGetMachineTestInfoPath(void)
{
    return machineTestInfoPath;
}

char *FileManagerGetExportLog7zPath(void)
{
    return exportLog7zPath;
}

char *FileManagerGetCrealityTmpPath(void)
{
    return crealityTmpPath;
}

char *FileManagerGetCrealityTmpPointCloudPath(void)
{
    return crealityTmpPointCloudPath;
}

char *FileManagerGetPointCloudScanTablePointPath(void)
{
    return pointCloudScanTablePointPath;
}

char *FileManagerGetPointCloudScanFirstLayerPointPath(void)
{
    return pointCloudScanFirstLayerPointPath;
}

char *FileManagerGetPointCloudGcodeReductionPointPath(void)
{
    return pointCloudGcodeReductionPointPath;
}

char *FileManagerGetPointCloudLaserOffsetCorrectionPointPath(void)
{
    return pointCloudLaserOffsetCorrectionPointPath;
}

char *FileManagerGetPointCloudLaserOffsetCorrectionTablePcPath(void)
{
    return pointCloudLaserOffsetCorrectionTablePcPath;
}

char *FileManagerGetPointCloudLaserOffsetCorrectionScanPcPath(void)
{
    return pointCloudLaserOffsetCorrectionScanPcPath;
}

char *FileManagerGetPointCloudLaserOffsetCorrectionPointExp1000Path(void)
{
    return pointCloudLaserOffsetCorrectionPointExp1000Path;
}

char *FileManagerGetPointCloudLaserOffsetCorrectionPointExp2000Path(void)
{
    return pointCloudLaserOffsetCorrectionPointExp2000Path;
}

char *FileManagerGetPointCloudLaserOffsetTablePointPath(void)
{
    return pointCloudLaserOffsetTablePointPath;
}

char *FileManagerGetPointCloudScanFlowTablePointPath(void)
{
    return pointCloudScanFlowTablePointPath;
}

char *FileManagerGetPointCloudScanFlowLinePointPath(void)
{
    return pointCloudScanFlowLinePointPath;
}

char *FileManagerGetPointCloudScanLinePointPath(void)
{
    return pointCloudScanLinePointPath;
}

char *FileManagerGetPointCloudLaserAutoTestTablePointPath(void)
{
    return pointCloudLaserAutoTestTablePointPath;
}

char *FileManagerGetPointCloudLaserAutoTestLinePointPath(void)
{
    return pointCloudLaserAutoTestLinePointPath;
}

char *FileManagerGetPointCloudLineHightTablePcPath(void)
{
    return pointCloudLineHightTablePcPath;
}

char *FileManagerGetPointCloudLineHightLinePcPath(void)
{
    return pointCloudLineHightLinePcPath;
}

char *FileManagerGetOtaGetCurrentVersionScript(void)
{
    return otaGetCurrentVersionScript;
}

char *FileManagerGetOtaLocalUpdateScript(void)
{
    return otaLocalUpdateScript;
}

char *FileManagerGetOtaGetBoardNameScript(void)
{
    return otaGetBoardNameScript;
}

char *FileManagerGetGetSnCmd(void)
{
    return getSnCmd;
}

char *FileManagerGetGetMacCmd(void)
{
    return getMacCmd;
}

char *FileManagerGetGetModelCmd(void)
{
    return getModelCmd;
}

char *FileManagerGetAudioSettingScript(void)
{
    return audioSettingScript;
}

char *FileManagerGetBrightnessScript(void)
{
    return brightnessScript;
}

char *FileManagerGetTimezoneScript(void)
{
    return timezoneScript;
}

char *FileManagerGetAplayCmd(void)
{
    return aplayCmd;
}

char *FileManagerGetFfmpegCmd(void)
{
    return ffmpegCmd;
}

char *FileManagerGetWebrtcRestartCmd(void)
{
    return webrtcRestartCmd;
}

char *FileManagerGetReportCmd(void)
{
    return reportCmd;
}

char *FileManagerGetZipLogsPasswordCmd(void)
{
    return zipLogsPasswordCmd;
}

char *FileManagerGetZipLogsCmd(void)
{
    return zipLogsCmd;
}

char *FileManagerGetGetMachineSnCmd(void)
{
    return getMachineSnCmd;
}

char *FileManagerGetClearMachineSnCmd(void)
{
    return clearMachineSnCmd;
}

char *FileManagerGetGetStructureVersionCmd(void)
{
    return getStructureVersionCmd;
}

char *FileManagerGetClearStructureVersionCmd(void)
{
    return clearStructureVersionCmd;
}

char *FileManagerGetGetCustomerIdCmd(void)
{
    return getCustomerIdCmd;
}

char *FileManagerGetClearCustomerIdCmd(void)
{
    return clearCustomerIdCmd;
}

char *FileManagerGetTmpUvcFifoPath(void)
{
    return tmpUvcFifoPath;
}

char *FileManagerGetTmpKlippyClientPath(void)
{
    return tmpKlippyClientPath;
}

char *FileManagerGetTmpKlippyUdsPath(void)
{
    return tmpKlippyUdsPath;
}

char *FileManagerGetTmpAiClentUdsPath(void)
{
    return tmpAiClentUdsPath;
}

char *FileManagerGetTmpAiServerUdsPath(void)
{
    return tmpAiServerUdsPath;
}

char *FileManagerGetSwdUpdateCmd(void)
{
    return swdUpdateCmd;
}

char *FileManagerGetSwdUpdateProgressCmd(void)
{
    return swdUpdateProgressCmd;
}

char *FileManagerGetKlipperRestartCmd(void)
{
    return klipperRestartCmd;
}

char *FileManagerGetWipePartCmd(void)
{
    return wipePartCmd;
}

char *FileManagerGetWipeAllCmd(void)
{
    return wipeAllCmd;
}

char *FileManagerGetScreenOffCmd(void)
{
    return screenOffCmd;
}

char *FileManagerGetScreenOnCmd(void)
{
    return screenOnCmd;
}

char *FileManagerGetChamberCamPowerOnCmd(void)
{
    return chamberCamPowerOnCmd;
}

char *FileManagerGetChamberCamPowerOffCmd(void)
{
    return chamberCamPowerOffCmd;
}

char *FileManagerGetChamberCamPowerRestartCmd(void)
{
    return chamberCamPowerRestartCmd;
}

char *FileManagerGetSwupdateLogPath(void)
{
    return swupdateLogPath;
}

char *FileManagerGetCertServerKeyPath(void)
{
    return certServerKeyPath;
}

char *FileManagerGetCertServerCrtPath(void)
{
    return certServerCrtPath;
}

char *FileManagerGetCertCacertPath(void)
{
    return certCacertPath;
}
