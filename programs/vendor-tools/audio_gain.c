/* libtinymp3.so of stock 1.1.8.0, 0x53b4-0x55cc: louder, softer, or one channel of two. Its published source has this part only as a finished
 * library (libAudioGain.a), so it is written from the machine code, for the published header auGaincom.h. The names are the library's. GPLv3. */
#include <string.h>

#include "auGaincom.h"

// 4096 is unchanged. The steps are said to be decibels and are not: -20 is silence and 20 is twice as loud, in a straight line.
int preampvalue_Gain[41] = {
    0,    204,  409,  614,  819,  1023, 1228, 1433, 1638, 1843, 2047, 2252, 2457, 2662, 2867, 3071, 3276, 3481, 3686, 3891, 4096,
    4300, 4505, 4710, 4915, 5120, 5324, 5529, 5734, 5939, 6144, 6348, 6553, 6758, 6963, 7168, 7372, 7577, 7782, 7987, 8192,
};

short clip_Gain(int value)
{
    if (value > 32767)
        value = 32767;
    if (value < -32768)
        value = -32768;
    return value;
}

void PreAMP_Gain(short *in, short *out, int count, int gain)
{
    for (int i = 0; i < count; i++)
        out[i] = clip_Gain((long long)in[i] * gain >> 12);
}

int tina_do_AudioGain(AudioGain *AGX)
{
    int channels = AGX->InputChan;
    int count = AGX->InputLen / (channels * sizeof(short));
    int output = AGX->OutputChan;
    short *in = AGX->InputPtr;
    int preamp = AGX->preamp;
    short *out;
    int i;

    if (count <= 0)
        return 1;
    if (channels == 2 && output != 2) {
        out = AGX->OutputPtr;
        if (output == 0) { // the left one alone
            for (i = 0; i < count; i++) {
                *out++ = *in;
                *out++ = 0;
                in += 2;
            }
        } else if (output == 1) { // the right one alone
            for (i = 0; i < count; i++) {
                *out++ = 0;
                in++;
                *out++ = *in++;
            }
        } else if (output == 3) { // the left one on both
            for (i = 0; i < count; i++) {
                *out++ = *in;
                *out++ = *in;
                in += 2;
            }
        } else if (output == 4) { // the right one on both
            for (i = 0; i < count; i++) {
                in++;
                *out++ = *in;
                *out++ = *in++;
            }
        } else {
            return 0;
        }
        in = AGX->OutputPtr;
    }
    if (preamp > 20)
        preamp = 20;
    if (preamp < -20) {
        memset(AGX->OutputPtr, 0, sizeof(short) * AGX->InputChan * count);
        preamp = -20;
    } else if (preamp == 0) {
        if (in != AGX->OutputPtr)
            memcpy(AGX->OutputPtr, in, sizeof(short) * AGX->InputChan * count);
        return 1;
    }
    PreAMP_Gain(in, AGX->OutputPtr, count * channels, preampvalue_Gain[preamp + 20]);
    return 1;
}
