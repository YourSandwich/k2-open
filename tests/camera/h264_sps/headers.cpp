/* Loaded into Creality's cam_app in front of its main: hands made-up sequence parameter sets of H.264 to the reader and prints what it
   leaves of each. The reader is Creality's own at its address in that program, or, with OURS, the one of h264_sps.cpp. GPLv3. */
#include <sys/wait.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <vector>

#ifdef OURS
bool h264_clear_sps_timing(unsigned char *unit, unsigned int length);
#else
static bool (*const h264_clear_sps_timing)(unsigned char *unit, unsigned int length) = (bool (*)(unsigned char *, unsigned int))0x17e40;
#endif

namespace {

uint32_t state = 1;

unsigned roll(unsigned sides) /* Numbers that look random and are the same in every run (xorshift32). */
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state % sides;
}

struct Writer {
    std::vector<bool> bits;

    void u(int count, unsigned value)
    {
        while (count-- > 0) {
            bits.push_back(value >> count & 1);
        }
    }

    void ue(unsigned value)
    {
        int length = 0;
        while ((value + 1) >> (length + 1)) {
            length++;
        }
        u(length, 0);
        u(length + 1, value + 1);
    }

    bool flag()
    {
        bool set = roll(2);
        u(1, set);
        return set;
    }
};

/* A set by the standard's syntax (7.3.2.1.1, E.1.1), its choices rolled. */
Writer parameter_set()
{
    static const unsigned profiles[] = {66, 77, 88, 100, 110, 122, 144, 244};
    Writer w;
    unsigned profile = profiles[roll(8)];
    w.u(8, roll(9) ? 0x67 : 0x65); /* now and then a picture */
    w.u(8, profile);
    w.u(8, roll(3) ? 0 : roll(256));
    w.u(8, roll(2) ? 0 : roll(52));
    w.ue(roll(3));
    if (profile == 100 || profile == 110 || profile == 122 || profile == 144) {
        unsigned chroma = roll(4);
        w.ue(chroma);
        if (chroma == 3) {
            w.flag();
        }
        w.ue(roll(7));
        w.ue(roll(7));
        w.u(1, 0);
        if (w.flag()) {
            w.u(8, 0);
        }
    }
    w.ue(roll(13));
    unsigned order = roll(3);
    w.ue(order);
    if (order == 0) {
        w.ue(roll(13));
    } else if (order == 1) {
        unsigned frames = roll(6);
        w.u(1, 0);
        w.ue(roll(3000));
        w.ue(roll(300));
        w.ue(frames);
        while (frames-- > 0) {
            w.ue(roll(70000));
        }
    }
    w.ue(roll(17));
    w.u(1, 0);
    w.ue(roll(300));
    w.ue(roll(300));
    if (!w.flag()) {
        w.u(1, 1);
    }
    w.u(1, 1);
    if (w.flag()) {
        for (int i = 0; i < 4; i++) {
            w.ue(roll(9));
        }
    }
    if (roll(6) == 0) {
        w.u(1, 0);
        return w;
    }
    w.u(1, 1);
    if (w.flag()) {
        unsigned shape = roll(2) ? 255 : roll(17);
        w.u(8, shape);
        if (shape == 255) {
            w.u(16, roll(3));
            w.u(16, roll(3));
        }
    }
    if (w.flag()) {
        w.flag();
    }
    if (w.flag()) {
        w.u(4, 10);
        if (w.flag()) {
            w.u(24, roll(2));
        }
    }
    if (w.flag()) {
        w.ue(roll(6));
        w.ue(roll(6));
    }
    if (roll(5)) {
        w.u(1, 1);
        w.u(32, 1);
        w.u(32, roll(2) ? 50 : 0x10000);
        w.u(1, 1);
    } else {
        w.u(1, 0);
    }
    w.u(5, 0);
    return w;
}

/* Its bytes, with a 3 wherever two zeros and a small number would follow each other (7.4.1). */
std::vector<unsigned char> unit()
{
    Writer w = parameter_set();
    w.u(1, 1);
    w.u((8 - w.bits.size() % 8) % 8, 0);
    std::vector<unsigned char> bytes;
    int zeros = 0;
    for (size_t i = 0; i < w.bits.size(); i += 8) {
        unsigned char byte = 0;
        for (int k = 0; k < 8; k++) {
            byte = byte << 1 | w.bits[i + k];
        }
        if (zeros >= 2 && byte <= 3) {
            bytes.push_back(3);
            zeros = 0;
        }
        bytes.push_back(byte);
        zeros = byte ? 0 : zeros + 1;
    }
    if (roll(8) == 0) {
        bytes.insert(bytes.end(), {0, 0, 3, (unsigned char)roll(4)});
    }
    return bytes;
}

__attribute__((constructor)) void run()
{
    std::vector<std::vector<unsigned char>> units;
    for (int i = 0; i < 2000; i++) {
        units.push_back(unit());
    }
    for (size_t first = 0; first < units.size(); first += 10) { /* a process for each ten: the reader's list begins empty in each */
        if (fork() == 0) {
            for (size_t i = first; i < first + 10; i++) {
                std::vector<unsigned char> bytes = units[i];
                bool is_set = h264_clear_sps_timing(bytes.data(), bytes.size());
                printf("%d %d ", is_set, bytes != units[i]);
                for (unsigned char byte : bytes) {
                    printf("%02x", byte);
                }
                printf("\n");
            }
            fflush(stdout);
            _exit(0);
        }
        wait(NULL);
    }
    _exit(0);
}

} // namespace
