/* armcc's own error numbers, on which upstream's sys/errno.h builds the rest for armcc. GPLv3. */
#ifndef PORT_ERRNO_H
#define PORT_ERRNO_H

#define EDOM 1
#define ERANGE 2
#define ESIGNUM 3
#define EILSEQ 4
#define EINVAL 5
#define ENOMEM 6

int *__aeabi_errno_addr(void);
#define errno (*__aeabi_errno_addr())

#endif
