/* The processor's emulation has no set_robust_list, so LMDB in Moonraker cannot open its database. One Moonraker needs no
 * robust locks: preloaded into Moonraker alone. GPLv3. */
#include <pthread.h>

int pthread_mutexattr_setrobust(pthread_mutexattr_t *attributes, int kind)
{
    (void)attributes;
    (void)kind;
    return 0;
}
