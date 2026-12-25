/* /dev/sst_storage back ends and the secure_data_* entry points of stock keybox 1.1.7.0 (stock 0x13b58-0x147e4).
 * A unit of its own in stock: its string literals repeat ones of sunxi_secure_storage.c instead of sharing them. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "sunxi_secure_storage.h"

#define SST_READ 0x5601
#define SST_WRITE 0x5602

struct sst_request {
	int id;
	char *buf;
	unsigned int len;
	unsigned int offset;
};

int sst_nand_read(int id, char *buf, int len)
{
	int fd;
	struct sst_request *req;
	int ret;

	if (buf == NULL) {
		puts("-buf NULL");
		return -1;
	}
	if (id > SECURE_ITEM_ID_MAX) {
		printf("out of range id %x\n", id);
		return -1;
	}
	fd = open("/dev/sst_storage", O_RDONLY);
	if (fd < 0) {
		printf("Failed to open %s: %s", "/dev/sst_storage", strerror(errno));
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
	req->offset = 0;
	ret = ioctl(fd, SST_READ, req);
	if (ret < 0) {
		printf("Nand secblk read fail: ret=%d %s\n", ret, strerror(errno));
		free(req);
		close(fd);
		return -1;
	}
	fsync(fd);
	free(req);
	close(fd);
	return 0;
}

int sst_nand_write(int id, char *buf, int len)
{
	int fd;
	struct sst_request *req;
	int ret;

	if (buf == NULL) {
		puts("- buf NULL");
		return -1;
	}
	if (id > SECURE_ITEM_ID_MAX) {
		printf("out of range id %x\n", id);
		return -1;
	}
	fd = open("/dev/sst_storage", O_RDONLY);
	if (fd < 0) {
		printf("Failed to open %s: %s", "/dev/sst_storage", strerror(errno));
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
	req->offset = 0;
	ret = ioctl(fd, SST_WRITE, req);
	if (ret < 0) {
		printf("Nand secblk write fail: ret=%d %s\n", ret, strerror(errno));
		free(req);
		close(fd);
		return -1;
	}
	fsync(fd);
	free(req);
	close(fd);
	return 0;
}

int sst_emmc_read_copy0(int id, char *buf, int len)
{
	int ret;
	int offset;
	struct sst_request *req;
	int fd;

	if (buf == NULL) {
		puts("-buf NULL");
		return -1;
	}
	if (id > SECURE_ITEM_ID_MAX) {
		printf("out of range id %x\n", id);
		return -1;
	}
	fd = open("/dev/sst_storage", O_RDONLY);
	if (fd < 0) {
		printf("Failed to open %s: %s", "/dev/sst_storage", strerror(errno));
		return -1;
	}
	req = malloc(sizeof(*req));
	if (req == NULL) {
		puts("Out of memory");
		close(fd);
		return -1;
	}
	offset = COPY0_OFFSET(id);
	req->id = id;
	req->buf = buf;
	req->len = len;
	req->offset = offset;
	ret = ioctl(fd, SST_READ, req);
	if (ret < 0) {
		puts("sd secblk read fail");
		free(req);
		close(fd);
		return -1;
	}
	fsync(fd);
	free(req);
	close(fd);
	return 0;
}

int sst_emmc_read_copy1(int id, char *buf, int len)
{
	int ret;
	int offset;
	struct sst_request *req;
	int fd;

	if (buf == NULL) {
		puts("-buf NULL");
		return -1;
	}
	if (id > SECURE_ITEM_ID_MAX) {
		printf("out of range id %x\n", id);
		return -1;
	}
	fd = open("/dev/sst_storage", O_RDONLY);
	if (fd < 0) {
		printf("Failed to open %s: %s", "/dev/sst_storage", strerror(errno));
		return -1;
	}
	req = malloc(sizeof(*req));
	if (req == NULL) {
		puts("Out of memory");
		close(fd);
		return -1;
	}
	offset = COPY1_OFFSET(id);
	req->id = id;
	req->buf = buf;
	req->len = len;
	req->offset = offset;
	ret = ioctl(fd, SST_READ, req);
	if (ret < 0) {
		puts("sd secblk read fail");
		free(req);
		close(fd);
		return -1;
	}
	fsync(fd);
	free(req);
	close(fd);
	return 0;
}

/* Stock prints "sd ioctl read fail" for both failed writes. */
int sst_emmc_write(int id, char *buf, int len)
{
	int ret;
	int offset;
	struct sst_request *req;
	int fd;

	if (buf == NULL) {
		puts("-buf NULL");
		return -1;
	}
	if (id > SECURE_ITEM_ID_MAX) {
		printf("out of range id %x\n", id);
		return -1;
	}
	fd = open("/dev/sst_storage", O_RDONLY);
	if (fd < 0) {
		printf("Failed to open %s: %s", "/dev/sst_storage", strerror(errno));
		return -1;
	}
	req = malloc(sizeof(*req));
	if (req == NULL) {
		puts("Out of memory");
		close(fd);
		return -1;
	}
	offset = COPY0_OFFSET(id);
	req->id = id;
	req->buf = buf;
	req->len = len;
	req->offset = offset;
	ret = ioctl(fd, SST_WRITE, req);
	if (ret < 0) {
		puts("sd ioctl read fail");
		free(req);
		close(fd);
		return -1;
	}
	offset = COPY1_OFFSET(id);
	req->id = id;
	req->buf = buf;
	req->len = len;
	req->offset = offset;
	ret = ioctl(fd, SST_WRITE, req);
	if (ret < 0) {
		puts("sd ioctl read fail");
		free(req);
		close(fd);
		return -1;
	}
	fsync(fd);
	free(req);
	close(fd);
	return 0;
}

/* Returns 0 without writing when storage support fails: only "Don't support secure storage" is printed. */
int secure_data_write(const char *item_name, const char *data, int len)
{
	int ret;
	char buffer[SECURE_BLOCK_SIZE];

	if (item_name == NULL || data == NULL) {
		printf("[secure_data_write] err: item_name or buffer is null");
		return -1;
	}
	if (len > SECURE_BLOCK_SIZE) {
		printf("[secure_data_write] err: key length bigger than 4KB, %d", len);
		return -1;
	}
	memset(buffer, 0, sizeof(buffer));
	strncpy(buffer, data, len);
	ret = sunxi_secure_storage_support();
	if (ret == 0) {
		if (sunxi_secure_storage_init() < 0) {
			puts("[secure_data_write]:Secure storage init fail");
			return -1;
		}
		if (sunxi_secure_object_write(item_name, buffer, len) < 0) {
			puts("[secure_data_write]: Secure storage write fail");
			sunxi_secure_storage_exit(0);
			return -1;
		}
		if (sunxi_secure_storage_exit(0) < 0) {
			puts("[secure_data_write]:Secure storage exit fail");
			return -1;
		}
	}
	return 0;
}

int secure_data_read(const char *item_name, char *buffer, int buffer_len, int *data_len)
{
	int ret;

	ret = sunxi_secure_storage_support();
	if (ret != 0)
		goto out;
	if (sunxi_secure_storage_init() < 0) {
		puts("[secure_data_read]:Secure storage init fail");
		goto out;
	}
	if (sunxi_secure_object_read(item_name, buffer, buffer_len, data_len) < 0) {
		puts("[secure_data_read]: Secure storage read fail");
		sunxi_secure_storage_exit(0);
		goto out;
	}
	if (sunxi_secure_storage_exit(0) < 0) {
		puts("[secure_data_read]:Secure storage exit fail");
		goto out;
	}
	return 0;
out:
	return ret;
}
