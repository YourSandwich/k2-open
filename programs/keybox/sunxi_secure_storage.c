/* Secure storage library of stock keybox 1.1.7.0 (stock 0x10d14-0x13b54): the item map, secure object wrap and
 * unwrap, the raw eMMC and NAND back ends and the init/exit pair. Stock builds this unit -O0 -fPIC; the function
 * order is stock's address order. */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "sunxi_secure_storage.h"

#define WRITE_PROTECT_MAGIC 0x8ad3820f
#define NAND_SECBLK_READ 0x5614
#define NAND_SECBLK_WRITE 0x5615

/* Packed in stock: constant field stores compile to byte stores (0x12b88, 0x139ac). Fields 0x48 and 0x4c have
 * no reader; stock writes 0 and 1. */
struct secure_object {
	unsigned int magic;
	unsigned int id;
	char name[64];
	unsigned int field_48;
	unsigned int field_4c;
	unsigned int write_protect;
	unsigned int reserved[3];
	unsigned int actual_len;
	char data[0xc00];
	unsigned int crc;
} __attribute__((packed));

struct secure_map {
	char entries[0xff8];
	unsigned int magic;
	unsigned int crc;
} __attribute__((packed));

struct nand_secblk_request {
	int id;
	char *buf;
	unsigned int len;
};

static int storage_type = -1;
static char *emmc_dev = "/dev/mmcblk0";
static char *nand_dev = "/dev/nand0";
static char *mtd_dev = "/dev/mtd2";
static pthread_mutex_t storage_lock = PTHREAD_MUTEX_INITIALIZER;
static int storage_inited;
static int map_dirty;
static int sst_dev_present;
struct secure_map secure_storage_map;

static void map_dirty_set(void)
{
	map_dirty = 1;
}

static void map_dirty_clear(void)
{
	map_dirty = 0;
}

static int map_dirty_get(void)
{
	return map_dirty;
}

static int split_key_value(char *str, char **key, char **value)
{
	int pos;

	pos = strcspn(str, "=");
	if (pos < 0)
		return -1;
	str[pos] = '\0';
	*key = str;
	*value = str + pos + 1;
	return 0;
}

static int cmdline_value(const char *name, char *out, int len)
{
	char *token;
	FILE *fp;
	char line[0x400];
	char *key;
	char *value;

	fp = fopen("/proc/cmdline", "r");
	if (fp == NULL) {
		printf("can't open %s \n", "/proc/cmdline");
		return -1;
	}
	fgets(line, sizeof(line), fp);
	fclose(fp);
	token = NULL;
	key = NULL;
	value = NULL;
	token = strtok(line, " ");
	if (split_key_value(token, &key, &value) == 0 && strcmp(key, name) == 0)
		goto found;
	while ((token = strtok(NULL, " ")) != NULL) {
		if (split_key_value(token, &key, &value) == 0 && strcmp(key, name) == 0)
			goto found;
	}
	printf("No key named %s in cmdline.\n", name);
	return -1;
found:
	strncpy(out, value, len);
	return 0;
}

/* Stock's frame holds 20 bytes for the value (fp-24..fp-5) though it clears 16; root= copies 20. */
static int get_storage_type(void)
{
	char value[20];

	storage_type = -1;
	memset(value, 0, 16);
	if (cmdline_value("boot_type", value, 10) == 0) {
		storage_type = atoi(value);
		if (storage_type == 0 && value[0] != '0')
			storage_type = -1;
		if (storage_type == 5)
			storage_type = 0;
	} else if (cmdline_value("root", value, 20) == 0) {
		if (strncmp(value, "/dev/nand", 9) == 0)
			storage_type = 0;
		else if (strncmp(value, "/dev/ubi", 8) == 0)
			storage_type = 0;
		else if (strncmp(value, "/dev/mtdblock", 13) == 0)
			storage_type = 3;
		else if (strncmp(value, "/dev/mmcblk", 11) == 0)
			storage_type = 4;
	}
	return storage_type;
}

static int check_secure_object(char *buf)
{
	struct secure_object *obj;

	obj = (struct secure_object *)buf;
	if (obj->magic != SECURE_STORAGE_MAGIC) {
		printf("Input object magic fail [0x%x]\n", obj->magic);
		return -1;
	}
	if (obj->crc != crc32(0, obj, sizeof(*obj) - 4)) {
		printf("Input object crc fail [0x%x]\n", obj->crc);
		return -1;
	}
	return 0;
}

static int check_map(char *buf)
{
	struct secure_map *map;

	map = (struct secure_map *)buf;
	if (map->magic != SECURE_STORAGE_MAGIC) {
		puts("Item0 (Map) magic is bad");
		return 2;
	}
	if (map->crc != crc32(0, map, sizeof(*map) - 4)) {
		printf("Item0 (Map) crc is fail [0x%x]\n", map->crc);
		return -1;
	}
	return 0;
}

static int nand_secblk_read(int id, char *buf, int len)
{
	int ret;
	struct nand_secblk_request *req;
	int fd;
	char *dev;

	if (buf == NULL) {
		puts("-buf NULL");
		return -1;
	}
	if (id > SECURE_ITEM_ID_MAX) {
		printf("out of range id %x\n", id);
		return -1;
	}
	if (access(nand_dev, F_OK) != -1) {
		dev = nand_dev;
	} else if (access(mtd_dev, F_OK) != -1) {
		dev = mtd_dev;
	} else {
		puts("nand device not exist");
		return -1;
	}
	fd = open(dev, O_RDWR);
	if (fd < 0) {
		printf("Failed to open %s: %s", dev, strerror(errno));
		return -1;
	}
	req = malloc(sizeof(*req));
	if (req == NULL) {
		puts("Out of memory");
		close(fd);
		return -1;
	}
	req->id = id;
	req->buf = buf;
	req->len = len;
	ret = ioctl(fd, NAND_SECBLK_READ, req);
	if (ret < 0) {
		puts("Nand secblk read fail");
		free(req);
		close(fd);
		return -1;
	}
	free(req);
	close(fd);
	return 0;
}

static int nand_secblk_write(int id, char *buf, int len)
{
	int ret;
	struct nand_secblk_request *req;
	int fd;
	char *dev = NULL;

	if (buf == NULL) {
		puts("- buf NULL");
		return -1;
	}
	if (id > SECURE_ITEM_ID_MAX) {
		printf("out of range id %x\n", id);
		return -1;
	}
	if (access(nand_dev, F_OK) != -1) {
		dev = nand_dev;
	} else if (access(mtd_dev, F_OK) != -1) {
		dev = mtd_dev;
	} else {
		puts("nand device not exist");
		return -1;
	}
	fd = open(dev, O_RDWR);
	if (fd < 0) {
		printf("Failed to open %s: %s", dev, strerror(errno));
		return -1;
	}
	req = malloc(sizeof(*req));
	if (req == NULL) {
		puts("Out of memory");
		close(fd);
		return -1;
	}
	req->id = id;
	req->buf = buf;
	req->len = len;
	ret = ioctl(fd, NAND_SECBLK_WRITE, req);
	if (ret < 0) {
		puts("Nand secblk write fail");
		free(req);
		close(fd);
		return -1;
	}
	fsync(fd);
	free(req);
	close(fd);
	return 0;
}

static int emmc_read_copy0(int id, char *buf, int len)
{
	char *mem;
	char *aligned;
	int fd;
	int offset;
	int ret;

	if (buf == NULL) {
		puts("-buf NULL");
		return -1;
	}
	if (id > SECURE_ITEM_ID_MAX) {
		printf("out of range id %x\n", id);
		return -1;
	}
	mem = malloc(0x1040);
	if (mem == NULL) {
		puts("out of memory");
		return -1;
	}
	aligned = (char *)(((unsigned int)mem + 0x20) & ~0x1fU);
	fd = open(emmc_dev, O_RDWR);
	if (fd < 0) {
		printf("Failed to open %s: %s", emmc_dev, strerror(errno));
		free(mem);
		return -1;
	}
	offset = COPY0_OFFSET(id);
	ret = lseek(fd, offset, SEEK_SET);
	if (ret < 0) {
		printf("Failed to sleek %s, offset = %d\n", emmc_dev, offset);
		close(fd);
		free(mem);
		return -1;
	}
	ret = read(fd, aligned, len);
	if (ret != len) {
		printf("_sst_user_read: read request len 0x%x, actual read 0x%x\n", len, ret);
		free(mem);
		close(fd);
		return -1;
	}
	memcpy(buf, aligned, len);
	free(mem);
	close(fd);
	return 0;
}

static int emmc_read_copy1(int id, char *buf, int len)
{
	char *mem;
	char *aligned;
	int fd;
	int offset;
	int ret;

	if (buf == NULL) {
		puts("-buf NULL");
		return -1;
	}
	if (id > SECURE_ITEM_ID_MAX) {
		printf("out of range id %x\n", id);
		return -1;
	}
	mem = malloc(0x1040);
	if (mem == NULL) {
		puts("out of memory");
		return -1;
	}
	aligned = (char *)(((unsigned int)mem + 0x20) & ~0x1fU);
	fd = open(emmc_dev, O_RDWR);
	if (fd < 0) {
		printf("Failed to open %s: %s", emmc_dev, strerror(errno));
		free(mem);
		return -1;
	}
	offset = COPY1_OFFSET(id);
	ret = lseek(fd, offset, SEEK_SET);
	if (ret < 0) {
		printf("Failed to sleek %s, offset = %d\n", emmc_dev, offset);
		close(fd);
		free(mem);
		return -1;
	}
	ret = read(fd, aligned, len);
	if (ret != len) {
		printf("_sst_user_read: read request len 0x%x, actual read 0x%x\n", len, ret);
		free(mem);
		close(fd);
		return -1;
	}
	memcpy(buf, aligned, len);
	free(mem);
	close(fd);
	return 0;
}

static int emmc_write(int id, char *buf, int len)
{
	char *mem;
	char *aligned;
	int offset;
	int fd;
	int ret;

	if (buf == NULL) {
		puts("- buf NULL");
		return -1;
	}
	if (id > SECURE_ITEM_ID_MAX) {
		printf("out of range id %x\n", id);
		return -1;
	}
	mem = malloc(0x1040);
	if (mem == NULL) {
		puts("out of memory");
		return -1;
	}
	aligned = (char *)(((unsigned int)mem + 0x20) & ~0x1fU);
	memcpy(aligned, buf, len);
	offset = COPY0_OFFSET(id);
	fd = open(emmc_dev, O_RDWR);
	if (fd < 0) {
		printf("Failed to open %s: %s", emmc_dev, strerror(errno));
		free(mem);
		return -1;
	}
	ret = lseek(fd, offset, SEEK_SET);
	if (ret < 0) {
		printf("Failed to sleek %s, offset = %d\n", emmc_dev, offset);
		free(mem);
		close(fd);
		return -1;
	}
	ret = write(fd, aligned, len);
	if (ret != len) {
		printf("_sst_user_write: write request len 0x%x, actual write 0x%x\n", len, ret);
		free(mem);
		close(fd);
		return -1;
	}
	offset = COPY1_OFFSET(id);
	ret = lseek(fd, offset, SEEK_SET);
	if (ret < 0) {
		printf("Failed to sleek %s, offset = %d\n", emmc_dev, offset);
		free(mem);
		close(fd);
		return -1;
	}
	ret = write(fd, aligned, len);
	if (ret != len) {
		printf("_sst_user_write: write request len 0x%x, actual write 0x%x\n", len, ret);
		free(mem);
		close(fd);
		return -1;
	}
	fsync(fd);
	free(mem);
	close(fd);
	return 0;
}

static int read_item(int id, char *buf, int len)
{
	int ret;

	if (sst_dev_present != 0)
		ret = sst_emmc_read_copy0(id, buf, len);
	else
		ret = emmc_read_copy0(id, buf, len);
	if (ret == 0) {
		if (check_secure_object(buf) == 0)
			return 0;
		printf("the secure storage item%d copy0 is bad\n", id);
	}
	memset(buf, 0, len);
	if (sst_dev_present != 0)
		ret = sst_emmc_read_copy1(id, buf, len);
	else
		ret = emmc_read_copy1(id, buf, len);
	if (ret == 0) {
		if (check_secure_object(buf) == 0)
			return 0;
		printf("the secure storage item%d copy1 is bad\n", id);
	}
	return -1;
}

/* Returns 1 when copy1 had to stand in for copy0; copy0 is kept only when its magic was bad. */
static int read_map(int id, char *buf, int len)
{
	int ret;
	char *copy0;
	int copy0_magic_bad;

	copy0_magic_bad = 0;
	copy0 = malloc(len);
	if (copy0 == NULL) {
		puts("out of memory");
		return -1;
	}
	if (sst_dev_present != 0)
		ret = sst_emmc_read_copy0(id, buf, len);
	else
		ret = emmc_read_copy0(id, buf, len);
	if (ret == 0) {
		ret = check_map(buf);
		if (ret == 0) {
			free(copy0);
			return 0;
		}
		if (ret == 2) {
			memcpy(copy0, buf, len);
			copy0_magic_bad = 1;
		}
	}
	memset(buf, 0, len);
	if (sst_dev_present != 0)
		ret = sst_emmc_read_copy1(id, buf, len);
	else
		ret = emmc_read_copy1(id, buf, len);
	if (ret == 0) {
		ret = check_map(buf);
		if (ret == 0) {
			free(copy0);
			return 0;
		}
		if (ret == 2) {
			if (copy0_magic_bad != 0 && memcmp(copy0, buf, len) == 0) {
				free(copy0);
				return 0;
			}
			memset(buf, 0, len);
			memcpy(buf, copy0, len);
			free(copy0);
			return 1;
		}
		free(copy0);
		return 1;
	}
	puts("unknown error happen in item 0 read");
	free(copy0);
	return -1;
}

static int storage_read(int id, char *buf, int len)
{
	int ret;

	switch (storage_type) {
	case 0:
		if (sst_dev_present != 0)
			ret = sst_nand_read(id, buf, len);
		else
			ret = nand_secblk_read(id, buf, len);
		break;
	case 1:
	case 2:
		if (id == 0)
			ret = read_map(0, buf, len);
		else
			ret = read_item(id, buf, len);
		break;
	default:
		printf("Unknown no-volatile device: %d\n", storage_type);
		ret = -1;
		break;
	}
	return ret;
}

static int storage_write(int id, char *buf, int len)
{
	int ret;

	switch (storage_type) {
	case 0:
		if (sst_dev_present != 0)
			ret = sst_nand_write(id, buf, len);
		else
			ret = nand_secblk_write(id, buf, len);
		break;
	case 1:
	case 2:
		if (sst_dev_present != 0)
			ret = sst_emmc_write(id, buf, len);
		else
			ret = emmc_write(id, buf, len);
		break;
	default:
		printf("Unknown no-volatile device: %d\n", storage_type);
		ret = -1;
		break;
	}
	return ret;
}

static int sst_read(int id, char *buf, unsigned int len)
{
	return storage_read(id, buf, len);
}

static int sst_write(int id, char *buf, unsigned int len)
{
	return storage_write(id, buf, len);
}

static void probe_sst_device(void)
{
	int ret;

	ret = access("/dev/sst_storage", F_OK);
	if (ret < 0) {
		sst_dev_present = 0;
		return;
	}
	sst_dev_present = 1;
}

/* Map entries are "name:len" strings back to back, an empty string ends them. Returns the 1-based item id. */
static int map_find(char *map, const char *name, int *len)
{
	char *entry;
	int index;
	unsigned int i;
	unsigned int j;
	char entry_name[64];
	char entry_len[32];

	entry = map;
	index = 1;
	while (*entry != '\0') {
		memset(entry_name, 0, sizeof(entry_name));
		memset(entry_len, 0, sizeof(entry_len));
		for (i = 0; entry[i] != ':' && entry[i] != '\0' && entry + i - map < 0x1000 && i < 64; i++)
			entry_name[i] = entry[i];
		if (i >= 64)
			return -1;
		i++;
		for (j = 0; entry[i] != ' ' && entry[i] != '\0' && entry + i - map < 0x1000 && j < 32; i++, j++)
			entry_len[j] = entry[i];
		if (entry + i - map >= 0x1000 || j >= 32)
			return -1;
		if (strlen(name) == strlen(entry_name) && memcmp(name, entry_name, strlen(name)) == 0) {
			entry += strlen(name) + 1;
			*len = atol(entry_len);
			return index;
		}
		index++;
		entry += strlen(entry) + 1;
	}
	return -1;
}

static int map_find_or_add(char *map, const char *name, int len)
{
	char *entry;
	int index;
	int i;

	entry = map;
	index = 1;
	while (*entry != '\0' && entry - map < 0x1000) {
		for (i = 0; entry[i] != ':' && entry + i - map < 0x1000 && i < 64; i++)
			;
		if (entry + i - map >= 0x1000 || i >= 64) {
			memset(map, 0, 0x1000);
			entry = map;
			index = 1;
			break;
		}
		printf("name in map %s\n", entry);
		if (memcmp(entry, name, i) == 0)
			return index;
		index++;
		entry += strlen(entry) + 1;
	}
	if (index >= 32)
		return -1;
	sprintf(entry, "%s:%d", name, len);
	return index;
}

static int unwrap_secure_object(char *buf, unsigned int len, char *out, int *out_len)
{
	struct secure_object *obj;

	if (len != sizeof(*obj)) {
		printf("Input length not equal secure object size 0x%x\n", len);
		return -1;
	}
	obj = (struct secure_object *)buf;
	if (obj->magic != SECURE_STORAGE_MAGIC) {
		printf("Input object magic fail [0x%x]\n", obj->magic);
		return -1;
	}
	if (obj->crc != crc32(0, obj, sizeof(*obj) - 4)) {
		printf("Input object crc fail [0x%x]\n", obj->crc);
		return -1;
	}
	memcpy(out, obj->data, obj->actual_len);
	*out_len = obj->actual_len;
	return 0;
}

static int wrap_secure_object(char *in, const char *name, unsigned int len, char *out, int *out_len)
{
	struct secure_object *obj;

	if (len > sizeof(obj->data)) {
		puts("Input length larger then secure object payload size");
		return -1;
	}
	obj = (struct secure_object *)out;
	*out_len = sizeof(*obj);
	obj->magic = SECURE_STORAGE_MAGIC;
	strncpy(obj->name, name, sizeof(obj->name));
	obj->field_48 = 0;
	obj->field_4c = 1;
	obj->id = 0;
	obj->write_protect = 0;
	memset(obj->reserved, 0, 4);
	obj->actual_len = len;
	memcpy(obj->data, in, len);
	obj->crc = crc32(0, obj, sizeof(*obj) - 4);
	return 0;
}

int sunxi_secure_storage_read(const char *item_name, char *buffer, int buffer_len, int *data_len)
{
	char *block;
	int index;
	int ret;
	int len;

	if (storage_inited == 0) {
		printf("%s err: secure storage has not been inited\n", __func__);
		return -1;
	}
	block = malloc(SECURE_BLOCK_SIZE);
	if (block == NULL) {
		printf("%s out of memory", __func__);
		return -1;
	}
	index = map_find(secure_storage_map.entries, item_name, &len);
	if (index < 0) {
		printf("no item name %s in the map\n", item_name);
		free(block);
		return -1;
	}
	memset(buffer, 0, buffer_len);
	ret = sst_read(index, block, SECURE_BLOCK_SIZE);
	if (ret != 0) {
		printf("read secure storage block %d name %s err\n", index, item_name);
		free(block);
		return -1;
	}
	if (len > buffer_len)
		memcpy(buffer, block, buffer_len);
	else
		memcpy(buffer, block, len);
	*data_len = len;
	free(block);
	return 0;
}

int sunxi_secure_storage_write(const char *item_name, char *buffer, int length)
{
	int ret;
	int index;

	if (storage_inited == 0) {
		printf("%s err: secure storage has not been inited\n", __func__);
		return -1;
	}
	index = map_find_or_add(secure_storage_map.entries, item_name, length);
	if (index < 0) {
		printf("write secure storage block %d name %s overrage\n", index, item_name);
		return -1;
	}
	ret = sst_write(index, buffer, SECURE_BLOCK_SIZE);
	if (ret != 0) {
		printf("write secure storage block %d name %s err\n", index, item_name);
		return -1;
	}
	map_dirty_set();
	printf("write secure storage: %d ok\n", index);
	return 0;
}

int sunxi_secure_storage_probe(const char *item_name)
{
	int index;
	int len;

	if (storage_inited == 0) {
		printf("%s err: secure storage has not been inited\n", __func__);
		return -1;
	}
	index = map_find(secure_storage_map.entries, item_name, &len);
	if (index < 0) {
		printf("no item name %s in the map\n", item_name);
		return -1;
	}
	return 0;
}

int sunxi_secure_object_erase(void)
{
	if (sunxi_secure_storage_init() != 0) {
		printf("%s secure storage init err\n", __func__);
		return -1;
	}
	memset(&secure_storage_map, 0, sizeof(secure_storage_map));
	map_dirty_set();
	if (sunxi_secure_storage_exit(0) != 0) {
		printf("%s secure storage exit err\n", __func__);
		return -1;
	}
	return 0;
}

int sunxi_secure_object_list(void)
{
	int index;
	char *entry;
	unsigned int i;
	unsigned int j;
	char *map;
	unsigned int len;
	int ret;
	char value[SECURE_BLOCK_SIZE];
	char entry_name[64];
	char entry_len[32];
	int value_len;

	index = 1;
	if (sunxi_secure_storage_init() != 0) {
		printf("%s secure storage init err\n", __func__);
		return -1;
	}
	puts("\n[secure storage]");
	map = secure_storage_map.entries;
	for (entry = map; *entry != '\0'; entry += strlen(entry) + 1) {
		memset(entry_name, 0, sizeof(entry_name));
		memset(entry_len, 0, sizeof(entry_len));
		for (i = 0; entry[i] != ':' && entry[i] != '\0' && entry + i - map < 0x1000 && i < 64; i++)
			entry_name[i] = entry[i];
		if (i >= 64)
			return -1;
		i++;
		for (j = 0; entry[i] != ' ' && entry[i] != '\0' && entry + i - map < 0x1000 && j < 32; i++, j++)
			entry_len[j] = entry[i];
		if (entry + i - map >= 0x1000 || j >= 32)
			return -1;
		len = atoi(entry_len);
		(void)len; /* stock stores the parsed length and never reads it */
		memset(value, 0, sizeof(value));
		ret = sunxi_secure_object_read(entry_name, value, sizeof(value), &value_len);
		if (ret < 0) {
			printf("get secure storage index %d err\n", index);
			return -1;
		}
		printf("%d: %s = %s\n", index, entry_name, value);
		index++;
	}
	if (index == 1)
		puts("no key!!");
	if (sunxi_secure_storage_exit(0) != 0) {
		printf("%s secure storage exit err\n", __func__);
		return -1;
	}
	return 0;
}

int sunxi_secure_object_read(const char *item_name, char *buffer, int buffer_len, int *data_len)
{
	int ret;
	char block[SECURE_BLOCK_SIZE];
	int block_len;

	(void)buffer_len; /* stock ignores it: unwrap copies the stored length into buffer */
	memset(block, 0, sizeof(block));
	ret = sunxi_secure_storage_read(item_name, block, sizeof(block), &block_len);
	if (ret != 0) {
		puts("sunxi storage read fail");
		return -1;
	}
	return unwrap_secure_object(block, block_len, buffer, data_len);
}

/* The write-protect test reads the stored payload, not the stored header (stock 0x13658). */
int sunxi_secure_object_write(const char *item_name, char *buffer, int length)
{
	struct secure_object *stored;
	int ret;
	char block[SECURE_BLOCK_SIZE];
	int block_len;

	if (sunxi_secure_storage_probe(item_name) == 0) {
		sunxi_secure_object_read(item_name, block, sizeof(block), &block_len);
		stored = (struct secure_object *)block;
		if (stored->magic == SECURE_STORAGE_MAGIC && stored->write_protect == WRITE_PROTECT_MAGIC) {
			puts("Can't write a write_protect secure item");
			return -1;
		}
		printf("secure object name[%s] already in device\n", item_name);
	}
	memset(block, 0, sizeof(block));
	block_len = 0;
	ret = wrap_secure_object(buffer, item_name, length, block, &block_len);
	if (ret < 0 || block_len > SECURE_BLOCK_SIZE) {
		puts("wrap fail before secure storage write");
		return -1;
	}
	return sunxi_secure_storage_write(item_name, block, block_len);
}

/* Takes the lock; sunxi_secure_storage_exit releases it. */
int sunxi_secure_storage_init(void)
{
	int ret;

	pthread_mutex_lock(&storage_lock);
	if (storage_inited == 0) {
		get_storage_type();
		probe_sst_device();
		ret = sst_read(0, (char *)&secure_storage_map, SECURE_BLOCK_SIZE);
		if (ret == -1) {
			puts("get secure storage map err");
			pthread_mutex_unlock(&storage_lock);
			return -1;
		}
		ret = check_map((char *)&secure_storage_map);
		if (ret == -1)
			memset(&secure_storage_map, 0, sizeof(secure_storage_map));
		else if (ret == 2 && (secure_storage_map.entries[0] == (char)0xff || secure_storage_map.entries[0] == 0))
			memset(&secure_storage_map, 0, sizeof(secure_storage_map));
	}
	storage_inited = 1;
	return 0;
}

int sunxi_secure_storage_exit(int mode)
{
	int ret;

	if (storage_inited == 0) {
		puts("err: secure storage has not been inited");
		return -1;
	}
	if (mode != 0 || map_dirty_get() != 0) {
		secure_storage_map.magic = SECURE_STORAGE_MAGIC;
		secure_storage_map.crc = crc32(0, &secure_storage_map, sizeof(secure_storage_map) - 4);
		ret = sst_write(0, (char *)&secure_storage_map, SECURE_BLOCK_SIZE);
		if (ret < 0) {
			puts("write secure storage map");
			pthread_mutex_unlock(&storage_lock);
			return -1;
		}
	}
	storage_inited = 0;
	map_dirty_clear();
	pthread_mutex_unlock(&storage_lock);
	return 0;
}

int sunxi_secure_storage_support(void)
{
	if (sunxi_secure_storage_init() < 0) {
		printf("Don't support secure storage");
		return -1;
	}
	sunxi_secure_storage_exit(0);
	return 0;
}
