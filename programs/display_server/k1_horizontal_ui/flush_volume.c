/* How much filament to push out when the colour changes, by the distance of the two colours. Nothing uses it.
 * Follows Bambu Studio by Bambu Lab, based on PrusaSlicer by Prusa Research: FlushVolCalc.cpp and RGB2HSV in
 * ColorSpaceConvert.cpp. Part of display-server 1.1.8.0 (0x4ea78-0x4f364), 1:1 reference; stock does not name the file.
 * This file may be distributed under the terms of the GNU AGPLv3 license, as they are (klipper/chelper/LICENSE.AGPL-3.0). */
#include "flush_volume.h"

#include <math.h>

/* mm3; the program takes only the last one, the others are Bambu Studio's too */
static const int leastFromSupport __attribute__((unused)) = 420;
static const int leastToSupport __attribute__((unused)) = 230;
static const float leastFactor __attribute__((unused)) = 0;
static const float mostFactor __attribute__((unused)) = 3;
static const int most = 800;

static float Radians(float degrees)
{
    return degrees / 180.0f * M_PI;
}

/* of two colours in the cone of hue, saturation and value */
static float HueDistance(float hue1, float saturation1, float value1, float hue2, float saturation2, float value2)
{
    float angle1 = Radians(hue1);
    float angle2 = Radians(hue2);
    float x = cos(angle1) * saturation1 * value1 - cos(angle2) * saturation2 * value2;
    float y = sin(angle1) * saturation1 * value1 - sin(angle2) * saturation2 * value2;
    float distance = sqrt(x * x + y * y);
    return distance > 1.2f ? 1.2f : distance;
}

static void RgbToHsv(float red, float green, float blue, float *hue, float *saturation, float *value)
{
    float high = (red > green ? red : green) > blue ? (red > green ? red : green) : blue;
    float low = (red < green ? red : green) < blue ? (red < green ? red : green) : blue;
    float range = high - low;
    if ((int)range >= 0 && (int)range <= 0) {
        *hue = 0;
    } else if (high == red) {
        *hue = fmod((green - blue) / range, 6) * 60;
    } else if (high == green) {
        *hue = ((blue - red) / range + 2) * 60;
    } else {
        *hue = ((red - green) / range + 4) * 60;
    }
    if ((int)high >= 0 && (int)high <= 0) {
        *saturation = 0;
    } else {
        *saturation = range / high;
    }
    *value = high;
}

static float Luminance(float red, float green, float blue)
{
    return red * 0.3 + green * 0.59 + blue * 0.11;
}

static float ThirdSide(float a, float b, float degrees)
{
    return sqrt(a * a + b * b - 2 * a * b * cos(Radians(degrees)));
}

int FlushVolume(const RgbColor *from, const RgbColor *to, float least)
{
    float hue1, saturation1, value1;
    RgbToHsv((float)from->red / 255.0f, (float)from->green / 255.0f, (float)from->blue / 255.0f, &hue1, &saturation1, &value1);
    float hue2, saturation2, value2;
    RgbToHsv((float)to->red / 255.0f, (float)to->green / 255.0f, (float)to->blue / 255.0f, &hue2, &saturation2, &value2);
    float hueDistance = HueDistance(hue1, saturation1, value1, hue2, saturation2, value2);
    float luminance1 = Luminance((float)from->red / 255.0f, (float)from->green / 255.0f, (float)from->blue / 255.0f);
    float luminance2 = Luminance((float)to->red / 255.0f, (float)to->green / 255.0f, (float)to->blue / 255.0f);
    float luminanceFlush = 0;
    if (luminance2 >= luminance1) {
        luminanceFlush = pow(luminance2 - luminance1, 0.7f) * 560.0f;
    } else {
        luminanceFlush = (luminance1 - luminance2) * 80.0f;
        float mixedValue = value2 * 0.67 + value1 * 0.33;
        hueDistance = mixedValue < hueDistance ? mixedValue : hueDistance;
    }
    float hueFlush = hueDistance * 230.0f;
    float volume = ThirdSide(hueFlush, luminanceFlush, 120.0f);
    volume = volume > 60.0f ? volume : 60.0f;
    volume += least;
    return (int)volume < most ? (int)volume : most;
}

int FlushSpeed(float flow, float radius)
{
    float area = radius * radius * M_PI;
    return (int)flow / area * 60;
}
