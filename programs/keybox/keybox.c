/* keybox command line of stock /usr/bin/keybox 1.1.7.0 (main 0x109cc, usage 0x10cdc): reads, writes and lists
 * the eMMC secure storage items through the sunxi secure storage library. */
#include <stdio.h>
#include <string.h>

#include "sunxi_secure_storage.h"

void usage(void)
{
	puts("-r <name> <data>: read key from sst");
	puts("-w <name> <data>: write key to sst");
	puts("-l  : list");
	puts("-h  : help");
}

int main(int argc, char **argv)
{
	if (argc <= 1)
		return -1;
	if (strncmp(argv[1], "-r", 2) == 0) {
		char value[256];
		int len;

		if (argv[2] == NULL)
			return 0;
		if (sunxi_secure_storage_support() != 0)
			return 0;
		if (sunxi_secure_storage_init() != 0)
			return 0;
		memset(value, 0, sizeof(value));
		if (sunxi_secure_object_read(argv[2], value, sizeof(value), &len) < 0)
			printf("[sst] Read %s fail\n", argv[2]);
		else
			printf("[sst] %s = %s\n", argv[2], value);
		if (sunxi_secure_storage_exit(0) < 0) {
			puts("Secure storage exit fail");
			return -1;
		}
		return 0;
	} else if (strncmp(argv[1], "-w", 2) == 0) {
		unsigned char i;

		if (argv[2] == NULL || argv[3] == NULL)
			return 0;
		const char *writable[] = {
			"model", "board", "pcba_test", "machine_sn", "struct_ver", "stress_test",
			"server_opt", "deploy_setting", "server_local", "server_config", NULL,
		};
		for (i = 0; writable[i] != NULL; i++) {
			if (strlen(argv[2]) == strlen(writable[i]) && strncmp(argv[2], writable[i], strlen(argv[2])) == 0)
				break;
		}
		if (writable[i] == NULL) {
			printf("%s is invalid\n", argv[2]);
			return -1;
		}
		if (secure_data_write(argv[2], argv[3], strnlen(argv[3], 128)) < 0) {
			printf("Write %s fail\n", argv[2]);
			return -1;
		}
		return 0;
	} else if (strncmp(argv[1], "-l", 2) == 0) {
		sunxi_secure_object_list();
		return 0;
	} else if (strncmp(argv[1], "-h", 2) == 0) {
		usage();
	}
	return 0;
}
