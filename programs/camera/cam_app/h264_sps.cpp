/* The sequence parameter set (SPS) of an H.264 picture: finds its timing and clears it. Written from the standard (ITU-T H.264, 7.3.1,
   7.3.2.1.1, 9.1 and E.1.1), not from Creality's code: it does the same as cam_app 1.1.8.0 (0x176f0-0x18a10), but is not the same bytes.
   GPLv3. */
#include "h264_sps.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace {

/* Where a byte 3 was dropped that only keeps two zeros and a small number apart. Creality's program never empties its list: such a byte
   in one header also moves the place in every later one. */
std::vector<size_t> dropped;

class Bits {
public:
    explicit Bits(const std::vector<unsigned char> &bytes) : bytes(bytes) {}
    size_t place() const { return at; }
    bool past_end() const { return at > bytes.size() * 8; }

    unsigned take(unsigned count) /* u(count) */
    {
        unsigned value = 0;
        for (; count > 0; count--, at++) {
            unsigned bit = at / 8 < bytes.size() ? bytes[at / 8] >> (7 - at % 8) & 1u : 0;
            value = value << 1 | bit;
        }
        return value;
    }

    unsigned golomb() /* ue(v) */
    {
        unsigned zeros = 0;
        while (take(1) == 0 && !past_end()) {
            zeros++;
        }
        unsigned rest = take(zeros);
        return zeros < 32 ? (1u << zeros) - 1 + rest : 0;
    }

    void skip_golomb(unsigned count) /* se(v) is as long as ue(v) */
    {
        for (; count > 0 && !past_end(); count--) {
            golomb();
        }
    }

private:
    const std::vector<unsigned char> &bytes;
    size_t at = 0;
};

/* Reads a sequence parameter set from its profile on; true: the next bit is timing_info_present_flag. */
bool reach_timing_flag(Bits &sps)
{
    unsigned profile = sps.take(8);
    sps.take(8 + 8); /* the constraints, the level */
    sps.golomb();    /* the number of this set */
    if (profile == 100 || profile == 110 || profile == 122 || profile == 144) {
        if (sps.golomb() == 3) { /* 4:4:4 */
            sps.take(1);
        }
        sps.skip_golomb(2); /* the bit depths */
        sps.take(1);
        if (sps.take(1)) {
            sps.take(8); /* Creality's program passes over the flags of the scaling lists, but not over the lists */
        }
    }
    sps.golomb();                  /* the size of frame_num */
    unsigned order = sps.golomb(); /* pic_order_cnt_type */
    if (order == 0) {
        sps.golomb();
    } else if (order == 1) {
        sps.take(1);
        sps.skip_golomb(2);
        sps.skip_golomb(sps.golomb());
    }
    sps.golomb(); /* the reference frames */
    sps.take(1);
    sps.skip_golomb(2);  /* width and height */
    if (!sps.take(1)) {  /* fields */
        sps.take(1);
    }
    sps.take(1);
    if (sps.take(1)) { /* cropping */
        sps.skip_golomb(4);
    }
    if (!sps.take(1)) { /* no VUI */
        return false;
    }
    if (sps.take(1) && sps.take(8) == 255) { /* the shape of a pixel, in numbers of its own */
        sps.take(16 + 16);
    }
    if (sps.take(1)) { /* overscan */
        sps.take(1);
    }
    if (sps.take(1)) { /* the kind of signal */
        sps.take(3 + 1);
        if (sps.take(1)) {
            sps.take(8 + 8 + 8);
        }
    }
    if (sps.take(1)) { /* the place of the chroma samples */
        sps.skip_golomb(2);
    }
    return true;
}

} // namespace

bool h264_clear_sps_timing(unsigned char *unit, unsigned int length)
{
    std::vector<unsigned char> plain;
    bool kept = true; /* the byte before: of 0 0 3 3 the second 3 is data */
    for (unsigned int i = 0; i < length; i++) {
        size_t n = plain.size();
        kept = !(kept && unit[i] == 3 && n >= 2 && plain[n - 1] == 0 && plain[n - 2] == 0);
        if (kept) {
            plain.push_back(unit[i]);
        } else {
            dropped.push_back(n);
        }
    }

    Bits sps(plain);
    if ((sps.take(8) & 0x1f) != 7) {
        return false;
    }
    if (!reach_timing_flag(sps)) {
        return true;
    }
    size_t place = sps.place();
    if (!sps.take(1) || sps.past_end()) {
        return true;
    }

    size_t byte = (place + 7) / 8;
    place += 8 * std::count_if(dropped.begin(), dropped.end(), [byte](size_t at) { return byte >= at; });
    if (place > (size_t)length * 8) {
        return true;
    }
    unsigned char *clear = unit + place / 8;
    if (place % 8 != 0) {
        *clear++ &= 0xff << (8 - place % 8);
    }
    std::fill(clear, unit + length, 0);
    return true;
}
