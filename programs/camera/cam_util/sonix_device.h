// What SonixCamera.c needs from the open camera: registers, sensor, flash. All names were chosen here; stock is stripped.
#ifndef SONIX_DEVICE_H
#define SONIX_DEVICE_H

#include "SonixCamera.h"

extern int cameraOpen; // set by SonixCam_Init

// The addresses of the serial flash's registers, which differ between the families.
extern unsigned short flashModeRegister;
extern unsigned short flashSelectRegister;
extern unsigned short flashOutRegister;
extern unsigned short flashInRegister;
extern unsigned short flashGoRegister;

BOOL open_camera(char *path);
BOOL close_camera(void);
BOOL restart_camera(void);

int xu_get(unsigned char unit, unsigned char selector, unsigned short size, unsigned char *data);
int xu_set(unsigned char unit, unsigned char selector, unsigned short size, unsigned char *data);
BOOL xu_read(unsigned char *data, unsigned int size, unsigned char unit, unsigned char selector);
BOOL xu_write(unsigned char *data, unsigned int size, unsigned char unit, unsigned char selector);

BOOL read_register(unsigned short addr, unsigned char *value);
BOOL write_register(unsigned short addr, unsigned char value);
BOOL set_register_bit(int addr, unsigned char bit);
BOOL clear_register_bit(int addr, unsigned char bit);
DSP_ROM_TYPE get_chip(unsigned char *id, int *family);
BOOL get_chip_name(char *name); // 8 bytes: "276R0", the version, the package and one more

BOOL sensor_read(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned short *value, unsigned char len, int fast);
BOOL sensor_write(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned short value, unsigned char len, int fast);
int i2c_read(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned char *data, unsigned char len, int fast);
int i2c_write(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned char *data, unsigned char len, int fast);

int has_large_blocks(void);
BOOL prepare_large_blocks(void);
BOOL start_large_read(int addr, int size, int block);
BOOL start_large_write(int addr, int size, int block);
BOOL read_large_block(int addr, unsigned char *data, unsigned char size);
BOOL write_large_block(int addr, unsigned char *data, unsigned char size);
BOOL read_flash_large(int addr, unsigned char *data, int size);
BOOL write_flash_large(int addr, unsigned char *data, int size);
BOOL read_flash_block(int addr, unsigned char *data, unsigned char size);
BOOL write_flash_block(int addr, unsigned char *data, unsigned char size);
BOOL read_flash(int addr, unsigned char *data, int size);
BOOL write_flash(int addr, unsigned char *data, int size);

BOOL get_flash_type(SERIAL_FLASH_TYPE *type, BOOL check);
BOOL unprotect_flash(SERIAL_FLASH_TYPE type);
BOOL erase_flash(SERIAL_FLASH_TYPE type);
BOOL erase_flash_sector(int addr, SERIAL_FLASH_TYPE type);
BOOL erase_flash_block(int addr, SERIAL_FLASH_TYPE type);
BOOL wait_flash_command(void);
BOOL wait_flash_idle(void);

// Where the parameter table with the USB texts, its end and the part with the plain texts lie.
BOOL find_params_in_image(unsigned char *image, int *table, int *end, int *texts);
BOOL find_params(int *table, int *end, int *texts);
BOOL read_param_text(unsigned char *text, unsigned int size, unsigned int offset, int inTable);

#endif
