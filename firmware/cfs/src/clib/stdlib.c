/* CFS main board reference: armlib's rand, srand and _rand_init (0x08003274, 0x080268ec, 0x08026916), an additive
 * lagged generator over 55 words seeded by a linear congruence; atof (0x08028a60) through strtod's core with errno
 * kept; the digit test clib_isdigit (0x08028c8e). GPLv3. */
#include "clib.h"

double atof(const char *s)
{
    int saved = clib_read_errno();
    double d = 0.0;

    clib_strtod_core(&d, s, NULL);
    clib_set_errno(saved);
    return d;
}

int rand(void)
{
    struct clib_rand_state *s = &clib_rand_state;
    uint32_t *j = s->j, *k = s->k;
    uint32_t x = *k + *j++;

    *k++ = x;
    if (j >= s->table + 55)
        j = s->table;
    if (k >= s->table + 55)
        k = s->table;
    s->j = j;
    s->k = k;
    return (int)(x & 0x7FFFFFFFu);
}

void _rand_init(void)
{
    srand(1);
}

void srand(unsigned int seed)
{
    struct clib_rand_state *s = &clib_rand_state;
    int i;

    s->j = &s->table[31];
    s->k = &s->table[0];
    for (i = 54; i >= 0; i--) {
        s->table[i] = seed + (seed >> 16);
        seed = seed * 69069u + 0x66D619E1u;
    }
}

int clib_isdigit(int c)
{
    return (unsigned int)(c - '0') < 10;
}
