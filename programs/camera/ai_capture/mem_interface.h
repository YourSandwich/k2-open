/* Memory that the graphics unit can read too, from Allwinner's allocator (libuapi.so). Licence: see docs/origins.md. */
#ifndef MEM_INTERFACE_H
#define MEM_INTERFACE_H

int mem_init(void);
int mem_exit(void);
void *mem_palloc(int length);
void mem_pfree(void *address, int length);
unsigned long mem_va2pa(void *address);
void *mem_pa2va(void *address);
void *mem_fd2va(int fd);
int mem_va2fd(void *address);
void mem_flush_cache(void *address, int length);

#endif
