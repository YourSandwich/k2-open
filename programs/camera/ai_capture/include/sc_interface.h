/* The memory calls of Allwinner's video decoder, by their place in the table. The assertions' lines are those of Allwinner's header.
   Licence: see docs/origins.md. */
#ifndef SC_INTERFACE_H
#define SC_INTERFACE_H

#include <assert.h>
#include <stddef.h>

struct ScMemOpsS {
    int (*open)(void);
    void *unknown4;
    void (*close)(void);
    void *unknownc[4];
    void (*flush_cache)(void *address, int length);
};

struct ScMemOpsS *MemAdapterGetOpsS(void);

static inline int CdcMemOpen(struct ScMemOpsS *memops)
{
#line 76
    assert(memops != NULL);
    return memops->open();
}

static inline void CdcMemClose(struct ScMemOpsS *memops)
{
#line 88
    assert(memops != NULL);
    memops->close();
}

static inline void CdcMemFlushCache(struct ScMemOpsS *memops, void *address, int length)
{
#line 112
    assert(memops != NULL);
    memops->flush_cache(address, length);
}

#endif
