/* Interfaces between the units of the keybox reference (stock /usr/bin/keybox 1.1.7.0). Names are ours
 * except the five sunxi_secure_* functions stock prints through __func__; offsets and constants are stock's. */
#ifndef SUNXI_SECURE_STORAGE_H
#define SUNXI_SECURE_STORAGE_H

#define SECURE_STORAGE_MAGIC 0x17253948
#define SECURE_ITEM_ID_MAX 0x20
#define SECURE_BLOCK_SIZE 0x1000
#define COPY0_OFFSET(id) (((id) + 0x300) * 0x2000)
#define COPY1_OFFSET(id) ((((id) + 0x300) * 16 + 8) * 0x200)

int sunxi_secure_storage_read(const char *item_name, char *buffer, int buffer_len, int *data_len);
int sunxi_secure_storage_write(const char *item_name, char *buffer, int length);
int sunxi_secure_storage_probe(const char *item_name);
int sunxi_secure_object_erase(void);
int sunxi_secure_object_list(void);
int sunxi_secure_object_read(const char *item_name, char *buffer, int buffer_len, int *data_len);
int sunxi_secure_object_write(const char *item_name, char *buffer, int length);
int sunxi_secure_storage_init(void);
int sunxi_secure_storage_exit(int mode);
int sunxi_secure_storage_support(void);

int sst_nand_read(int id, char *buf, int len);
int sst_nand_write(int id, char *buf, int len);
int sst_emmc_read_copy0(int id, char *buf, int len);
int sst_emmc_read_copy1(int id, char *buf, int len);
int sst_emmc_write(int id, char *buf, int len);
int secure_data_write(const char *item_name, const char *data, int len);
int secure_data_read(const char *item_name, char *buffer, int buffer_len, int *data_len);

unsigned int crc32(unsigned int crc, const void *buf, unsigned int len);

#endif
