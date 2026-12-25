/* The C library functions the CFS main board's image has from another source than Creality's (firmware/cfs/arm_library.tsv),
 * called on edge values: one line per call. Loads one image at its place, runs under qemu-arm; clib_edges.sh links it to
 * the functions of that image. Usage: clib_edges IMAGE. GPLv3. */
#include <stddef.h>
#include <stdint.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define BASE ((void *)0x08003000)
#define IMAGE_MAX 0x100000
#define RAM ((void *)0x20000000)
#define RAM_SIZE 0x10000
#define SOFT __attribute__((pcs("aapcs")))
#define FLUSH_DEFAULT_NAN 0x03000000U /* what both images set at the start */
#define SYS_EXIT 1
#define SYS_READ 3
#define SYS_WRITE 4
#define SYS_OPEN 5
#define SYS_MMAP2 192
#define PROT_ALL 7
#define MAP_PRIVATE_FIXED_ANONYMOUS 0x32

int f_atoi(const char *s);
double f_atof(const char *s);
void f_sprintf(char *out, const char *format, ...); /* Arm's is the one that returns nothing */
int *f_errno(void);
SOFT double f_ddiv(double a, double b);
SOFT double f_dmul(double a, double b);
void f_uldivmod(void);
void f_dcmpeq(void);
void f_cdcmple(void);
void f_cdrcmple(void);
/* Creality's only: the two locale tables __rt_lib_init enters. */
__attribute__((weak)) uint32_t *f_locale(void);
__attribute__((weak)) uint32_t f_lc_ctype(int, int);
__attribute__((weak)) uint32_t f_lc_numeric(int, int);

static char line[512];
static size_t used;

static long call(long number, long a, long b, long c, long d, long e, long f)
{
    register long r7 __asm("r7") = number;
    register long r0 __asm("r0") = a;
    register long r1 __asm("r1") = b;
    register long r2 __asm("r2") = c;
    register long r3 __asm("r3") = d;
    register long r4 __asm("r4") = e;
    register long r5 __asm("r5") = f;
    __asm volatile("svc 0" : "+r"(r0) : "r"(r7), "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5) : "memory");
    return r0;
}

static void put(const char *s)
{
    while (*s && used < sizeof line)
        line[used++] = *s++;
}

static void put_hex(uint32_t v)
{
    char s[9];
    for (int i = 0; i < 8; i++)
        s[i] = "0123456789abcdef"[v >> (28 - 4 * i) & 15];
    s[8] = 0;
    put(s);
}

static void put_text(const char *s)
{
    put("\"");
    for (; *s; s++) {
        char one[2] = {*s, 0};
        put(*s == '\n' ? "\\n" : *s == '\t' ? "\\t" : one);
    }
    put("\"");
}

static void put_double(double v)
{
    union { double d; uint32_t w[2]; } u = {v};
    put_hex(u.w[1]);
    put_hex(u.w[0]);
}

static void end_line(void)
{
    put("\n");
    call(SYS_WRITE, 1, (long)line, (long)used, 0, 0, 0);
    used = 0;
}

static const char *const integers[] = {
    "", "0", "-0", "+7", " 12", "\v5", "12ab", "--5", "+ 5", "0x10", "007", "2147483647", "2147483648", "-2147483648",
    "-2147483649", "4294967296", "99999999999999999999", "-99999999999999999999"};

static const char *const reals[] = {
    "", "0", "-0", "1", "-1.5", ".5", "5.", ".", "1.2.3", " 2", "1e", "1e+", "1e5", "1E-5", "0.1", "1e22", "1e23", "1e-23",
    "123456789012345678", "9007199254740993", "0.1234567890123456789", "3.14159265358979323846", "1e308", "1.7976931348623157e308",
    "1.7976931348623159e308", "1e309", "-1e309", "1e400", "1e99999", "2.2250738585072014e-308", "2.2250738585072011e-308",
    "1e-310", "4.9e-324", "1e-400", "0e99999", "inf", "-INF", "infinity", "nan", "nan(1)", "0x10", "0x1p3", "0x1.8p-1"};

/* As the box prints: board_test.c, feeder_drive.c, tag.c; then what the library's other conversions would do. */
static const struct {
    const char *format;
    int a, b;
} prints[] = {{"%d", 0, 0}, {"%d", -1, 0}, {"%d", INT32_MIN, 0}, {"%d", INT32_MAX, 0}, {"motor%d, average_vol=%d", 3, -12},
              {"%d.%02d", 0, 5}, {"%d.%02d", -1, -5}, {"%d.%02d", 12, 100}, {"%02x", 0, 0}, {"%02x", 255, 0}, {"%02x", -1, 0},
              {"%x", INT32_MIN, 0}, {"%c", 'a', 0}, {"%c|", 0, 0}, {"%5d|", 42, 0}, {"%-5d|", 42, 0}, {"%05d|", -42, 0},
              {"%+d", 42, 0}, {"% d", 42, 0}, {"%.3d", 7, 0}, {"%5.3d|", 7, 0}, {"%.0d|", 0, 0}, {"%#x", 255, 0}, {"%#x", 0, 0},
              {"%8x|", 255, 0}, {"%-8x|", 255, 0}, {"%ld", 5, 0}, {"%hhd", 300, 0}, {"%5c|", 'a', 0}, {"100%%", 0, 0},
              {"%u", 7, 0}, {"%X", 255, 0}, {"%f", 1, 0}, {"%", 0, 0}};

static const struct {
    const char *format, *text;
} words[] = {{"%s is ", "mat id"}, {"%s", ""}, {"%5s|", "ab"}, {"%-5s|", "ab"}, {"%.1s|", "ab"}};

#define INF __builtin_inf()
#define NAN __builtin_nan("")
static const double pairs[][2] = {
    {1, 3}, {-1, 3}, {1, 0}, {-1, 0}, {1, -0.0}, {0, 0}, {0, 5}, {-0.0, 5}, {INF, 2}, {2, INF}, {INF, INF}, {INF, 0}, {NAN, 1},
    {1, NAN}, {NAN, NAN}, {0x1p-1022, 2}, {0x1p-1022, 0.5}, {0x1p-1074, 1}, {0x1p-1074, 0x1p-1074}, {0x1.8p-1023, 0x1p-1022},
    {0x1p1023, 2}, {0x1p1023, 0.5}, {0x1.fffffffffffffp1023, 1}, {0x1.fffffffffffffp1023, 1.0000000000000002},
    {0x1p-600, 0x1p-600}, {0x1p600, 0x1p600}, {0x1p-600, 0x1p600}, {0x1p600, 0x1p-600}, {0x1.0000000000001p0, 0x1.0000000000001p0},
    {0x1.0000000000001p0, 3}, {5, 0x1.fffffffffffffp1}, {1, 1}, {1, 2}, {2, 1}, {-1, 1}, {-2, -1}, {0, -0.0}};

static const uint64_t divisions[][2] = {
    {0, 1}, {7, 2}, {1, 0}, {0, 0}, {UINT64_MAX, 0}, {UINT64_MAX, 1}, {UINT64_MAX, UINT64_MAX}, {UINT64_MAX, 0xffffffffU},
    {1ULL << 32, 0xffffffffU}, {1ULL << 63, 3}, {120000000ULL * 1000000000U, 1000000007U}, {0x123456789abcdefULL, 0x100000001ULL}};

static void divide(uint64_t a, uint64_t b, uint32_t out[4])
{
    register uint32_t r0 __asm("r0") = (uint32_t)a;
    register uint32_t r1 __asm("r1") = (uint32_t)(a >> 32);
    register uint32_t r2 __asm("r2") = (uint32_t)b;
    register uint32_t r3 __asm("r3") = (uint32_t)(b >> 32);
    __asm volatile("bl f_uldivmod" : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r3) : : "ip", "lr", "cc", "memory");
    out[0] = r1;
    out[1] = r0;
    out[2] = r3;
    out[3] = r2;
}

/* The flags a comparison leaves: N, Z and C, by which the code after it decides. */
static uint32_t flags(void (*compare)(void), double a, double b)
{
    union { double d; uint32_t w[2]; } x = {a}, y = {b};
    register uint32_t r0 __asm("r0") = x.w[0];
    register uint32_t r1 __asm("r1") = x.w[1];
    register uint32_t r2 __asm("r2") = y.w[0];
    register uint32_t r3 __asm("r3") = y.w[1];
    uint32_t apsr;
    __asm volatile("blx %1\n\tmrs %0, apsr" : "=r"(apsr) : "r"(compare), "r"(r0), "r"(r1), "r"(r2), "r"(r3) : "ip", "lr", "cc", "memory");
    return apsr >> 29;
}

static void put_flags(const char *name, uint32_t v)
{
    put(name);
    put(v & 2 ? " equal" : "");
    put(v & 1 ? " c" : " no c");
}

static void run(void)
{
    static char out[256];
    for (size_t i = 0; i < COUNT(integers); i++) {
        *f_errno() = 0;
        put("atoi ");
        put_text(integers[i]);
        put(" ");
        put_hex((uint32_t)f_atoi(integers[i]));
        put(" errno ");
        put_hex((uint32_t)*f_errno());
        end_line();
    }
    for (size_t i = 0; i < COUNT(reals); i++) {
        put("atof ");
        put_text(reals[i]);
        put(" ");
        put_double(f_atof(reals[i]));
        end_line();
    }
    for (size_t i = 0; i < COUNT(prints); i++) {
        put("sprintf ");
        put_text(prints[i].format);
        put(" ");
        put_hex((uint32_t)prints[i].a);
        put(" ");
        put_hex((uint32_t)prints[i].b);
        put(" ");
        f_sprintf(out, prints[i].format, prints[i].a, prints[i].b);
        put_text(out);
        end_line();
    }
    for (size_t i = 0; i < COUNT(words); i++) {
        put("sprintf ");
        put_text(words[i].format);
        put(" ");
        put_text(words[i].text);
        put(" ");
        f_sprintf(out, words[i].format, words[i].text);
        put_text(out);
        end_line();
    }
    for (size_t i = 0; i < COUNT(divisions); i++) {
        uint32_t r[4];
        divide(divisions[i][0], divisions[i][1], r);
        put("uldivmod ");
        put_hex((uint32_t)(divisions[i][0] >> 32));
        put_hex((uint32_t)divisions[i][0]);
        put(" ");
        put_hex((uint32_t)(divisions[i][1] >> 32));
        put_hex((uint32_t)divisions[i][1]);
        put(" quotient ");
        put_hex(r[0]);
        put_hex(r[1]);
        put(" rest ");
        put_hex(r[2]);
        put_hex(r[3]);
        end_line();
    }
    for (size_t i = 0; i < COUNT(pairs); i++) {
        double a = pairs[i][0], b = pairs[i][1];
        put("double ");
        put_double(a);
        put(" ");
        put_double(b);
        put(" / ");
        put_double(f_ddiv(a, b));
        put(" * ");
        put_double(f_dmul(a, b));
        end_line();
        put("compare ");
        put_double(a);
        put(" ");
        put_double(b);
        put_flags(" ==", flags(f_dcmpeq, a, b) & 2);
        put_flags(" <=", flags(f_cdcmple, a, b));
        put_flags(" >=", flags(f_cdrcmple, a, b));
        end_line();
    }
}

__attribute__((used)) static int start(const long *stack)
{
    long file = stack[0] == 2 ? call(SYS_OPEN, stack[2], 0, 0, 0, 0, 0) : -1;
    char *at = BASE;
    long got;
    if (file < 0 || call(SYS_MMAP2, (long)BASE, IMAGE_MAX, PROT_ALL, MAP_PRIVATE_FIXED_ANONYMOUS, -1, 0) != (long)BASE ||
        call(SYS_MMAP2, (long)RAM, RAM_SIZE, PROT_ALL, MAP_PRIVATE_FIXED_ANONYMOUS, -1, 0) != (long)RAM)
        return 2;
    while (at < (char *)BASE + IMAGE_MAX && (got = call(SYS_READ, file, (long)at, (char *)BASE + IMAGE_MAX - at, 0, 0, 0)) > 0)
        at += got;
    if (at == (char *)BASE)
        return 2;
    __asm volatile("vmsr fpscr, %0" : : "r"(FLUSH_DEFAULT_NAN));
    if (f_lc_ctype) {
        f_locale()[1] = f_lc_ctype(0, 0) + 1;
        f_locale()[3] = f_lc_numeric(0, 0);
    }
    run();
    return 0;
}

__attribute__((naked)) void _start(void)
{
    __asm volatile("mov r0, sp\n\tbl start\n\tmovs r7, #1\n\tsvc 0");
}
