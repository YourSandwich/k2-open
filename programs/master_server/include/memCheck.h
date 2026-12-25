/* The watch on the program's own memory: master-server 1.1.8.0's utils/memCheck.c, the call other parts use. Names
 * are ours (stock is stripped). GPLv3. */
#ifndef MEMCHECK_H
#define MEMCHECK_H

#ifdef __cplusplus
extern "C" {
#endif

/* 0x1aeb48: a thread that logs the memory in use every so many seconds; above the limit it calls exceeded and ends the
 * program. */
void MemCheckStart(int seconds, int limitKb, void (*exceeded)(void));

#ifdef __cplusplus
}
#endif

#endif
