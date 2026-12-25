/* faketime_wait_check.sh's probe: how many real ms a timed wait takes whose deadline is <ms> faked ms past the
 * process's own clock (libfaketime's when it is preloaded, as CPython's deadlines are), for sem_timedwait on a
 * CLOCK_REALTIME deadline (CPython 3.9's lock acquire) and pthread_cond_timedwait on a CLOCK_REALTIME and a
 * CLOCK_MONOTONIC condvar (its GIL), each called through the default lookup for 1 real s. Real time comes from an svc
 * clock_gettime, which libfaketime cannot intercept. Prints the clocks once, as a comment, then one line per wait:
 * <name> <waits> <real ms per wait>.
 * usage: faketime_wait_probe <ms> */
#define _GNU_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void real_now(clockid_t clk, struct timespec *ts)
{
    register long r0 asm("r0") = clk;
    register long r1 asm("r1") = (long)ts;
    register long r7 asm("r7") = 263; /* __NR_clock_gettime, ARM EABI */
    asm volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r7) : "memory");
}

static double secs(const struct timespec *t)
{
    return t->tv_sec + t->tv_nsec / 1e9;
}

static struct timespec later(clockid_t clk, double ms)
{
    struct timespec t;
    long long ns;

    clock_gettime(clk, &t);
    ns = t.tv_sec * 1000000000LL + t.tv_nsec + (long long)(ms * 1e6);
    t.tv_sec = ns / 1000000000LL;
    t.tv_nsec = ns % 1000000000LL;
    return t;
}

int main(int argc, char **argv)
{
    static const char *const names[] = {"sem_timedwait_realtime", "cond_timedwait_realtime",
                                        "cond_timedwait_monotonic"};
    double ms = argc > 1 ? atof(argv[1]) : 1.0;
    struct timespec fake_mono, mono, fake_rt, rt;
    pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    pthread_cond_t cond_rt, cond_mono;
    pthread_condattr_t attr;
    sem_t sem;

    clock_gettime(CLOCK_MONOTONIC, &fake_mono);
    real_now(CLOCK_MONOTONIC, &mono);
    clock_gettime(CLOCK_REALTIME, &fake_rt);
    real_now(CLOCK_REALTIME, &rt);
    printf("# clocks: mono %.6f (real %.6f), realtime %.6f (real %.6f)\n", secs(&fake_mono), secs(&mono),
           secs(&fake_rt), secs(&rt));
    if (sem_init(&sem, 0, 0) || pthread_cond_init(&cond_rt, NULL) || pthread_condattr_init(&attr) ||
        pthread_condattr_setclock(&attr, CLOCK_MONOTONIC) || pthread_cond_init(&cond_mono, &attr)) {
        perror("faketime_wait_probe: init");
        return 2;
    }
    for (int k = 0; k < 3; k++) {
        struct timespec start, now;
        int n = 0;

        real_now(CLOCK_MONOTONIC, &start);
        do {
            struct timespec deadline = later(k == 2 ? CLOCK_MONOTONIC : CLOCK_REALTIME, ms);
            if (k == 0) {
                sem_timedwait(&sem, &deadline);
            } else {
                pthread_mutex_lock(&mutex);
                pthread_cond_timedwait(k == 1 ? &cond_rt : &cond_mono, &mutex, &deadline);
                pthread_mutex_unlock(&mutex);
            }
            n++;
            real_now(CLOCK_MONOTONIC, &now);
        } while (secs(&now) - secs(&start) < 1.0 && n < 100000);
        printf("%s %d %.3f\n", names[k], n, 1000 * (secs(&now) - secs(&start)) / n);
    }
    return 0;
}
