/* CIEDE2000 distance of two '#rrggbb' colours over sRGB (D65), for the CFS colour match: master-server's untagged C
 * colour object, 1:1 reference (stock file name unknown; 1.1.8.0 0x103f40-0x104e98, 1.1.7.0 0xfdce0-0xfec38).
 * GPLv3. */
#include "colourDistance.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

double srgbToLinear(double c)
{
    if (c > 0.04045)
        return pow((c + 0.055) / 1.055, 2.4);
    return c / 12.92;
}

double labF(double t)
{
    if (t > 0.008856)
        return pow(t, 1.0 / 3);
    return 7.787 * t + 16.0 / 116;
}

void rgbToXyz(double r, double g, double b, double *xyz)
{
    double rl = srgbToLinear(r);
    double gl = srgbToLinear(g);
    double bl = srgbToLinear(b);
    double xn = 0.95047;
    double yn = 1.0;
    double zn = 1.08883;

    xyz[0] = rl * 0.412453 + gl * 0.35758 + bl * 0.180423;
    xyz[1] = rl * 0.212671 + gl * 0.71516 + bl * 0.072169;
    xyz[2] = rl * 0.019334 + gl * 0.119193 + bl * 0.950227;
    xyz[0] = xyz[0] / xn;
    xyz[1] = xyz[1] / yn;
    xyz[2] = xyz[2] / zn;
}

void xyzToLab(double x, double y, double z, double *lab)
{
    lab[0] = 116 * labF(y) - 16;
    lab[1] = 500 * (labF(x) - labF(y));
    lab[2] = 200 * (labF(y) - labF(z));
}

double deltaE76(const double *lab1, const double *lab2)
{
    double dL = lab1[0] - lab2[0];
    double da = lab1[1] - lab2[1];
    double db = lab1[2] - lab2[2];

    return sqrt(dL * dL + da * da + db * db);
}

double deltaE2000(const double *lab1, const double *lab2, double kL, double kC, double kH)
{
    double h1, h2, hBar, dh;
    double L1 = lab1[0];
    double a1 = lab1[1];
    double b1 = lab1[2];
    double L2 = lab2[0];
    double a2 = lab2[1];
    double b2 = lab2[2];
    double lBar = (L1 + L2) * 0.5;
    double l50 = (lBar - 50) * (lBar - 50);
    double dLp = L2 - L1;
    double sL = 0.015 * l50 / sqrt(20 + l50) + 1;
    double dL = dLp / (sL * kL);
    double c1 = sqrt(a1 * a1 + b1 * b1);
    double c2 = sqrt(a2 * a2 + b2 * b2);
    double cBar = (c1 + c2) * 0.5;
    double cBar7 = pow(cBar, 7);
    double pow25To7 = 6103515625.0;
    double g = (1 - sqrt(cBar7 / (cBar7 + pow25To7))) * 0.5;
    double a2p = a2 * (1 + g);
    double a1p = a1 * (1 + g);
    double c2p = sqrt(a2p * a2p + b2 * b2);
    double c1p = sqrt(a1p * a1p + b1 * b1);
    double cBarP = (c2p + c1p) * 0.5;
    double sC = 0.045 * cBarP + 1;
    double dCp = c2p - c1p;
    double dC = dCp / (sC * kC);

    h1 = c1p > 0.0001 ? atan2(b1, a1p) * (180 / M_PI) : 270;
    h2 = c2p > 0.0001 ? atan2(b2, a2p) * (180 / M_PI) : 270;
    if (h1 < 0)
        h1 += 360;
    if (h2 < 0)
        h2 += 360;
    hBar = (h1 + h2) * 0.5;
    dh = h2 - h1;
    if (abs((int)dh) > 180) {
        hBar += hBar < 180 ? 180 : -180;
        dh += h1 >= h2 ? 360 : -360;
    }

    double dHp = 2 * sqrt(c1p * c2p) * sin(dh * 0.5 * M_PI / 180);
    double t = 1 - 0.17 * cosf((hBar - 30) * M_PI / 180) + 0.24 * cosf(2 * hBar * M_PI / 180) +
               0.32 * cosf((3 * hBar + 6) * M_PI / 180) - 0.2 * cosf((4 * hBar - 63) * M_PI / 180);
    double sH = 0.015 * cBarP * t + 1;
    double dH = dHp / (sH * kH);
    double dTheta = 30 * exp(-(hBar - 275) * (hBar - 275) / 625);
    double cBarP7 = pow(cBarP, 7);
    double rC = 2 * sqrt(cBarP7 / (cBarP7 + pow25To7));
    double rT = -rC * sin(2 * dTheta * M_PI / 180);
    double dE = sqrt(dL * dL + dC * dC + dH * dH + rT * dC * dH);

    return dE;
}

double rgbDeltaE(const RGB *c1, const RGB *c2)
{
    double r1 = c1->r;
    double g1 = c1->g;
    double b1 = c1->b;
    double r2 = c2->r;
    double g2 = c2->g;
    double b2 = c2->b;
    double xyz1[3], xyz2[3], lab1[3], lab2[3];

    rgbToXyz(r1 / 255, g1 / 255, b1 / 255, xyz1);
    rgbToXyz(r2 / 255, g2 / 255, b2 / 255, xyz2);
    xyzToLab(xyz1[0], xyz1[1], xyz1[2], lab1);
    xyzToLab(xyz2[0], xyz2[1], xyz2[2], lab2);
    return deltaE2000(lab1, lab2, 0.8, 0.6, 0.8);
}

double redmeanDistance(RGB c1, RGB c2)
{
    long rmean = ((long)c1.r + (long)c2.r) / 2;
    long r = (long)c1.r - (long)c2.r;
    long g = (long)c1.g - (long)c2.g;
    long b = (long)c1.b - (long)c2.b;

    return sqrt((((512 + rmean) * r * r) >> 8) + 4 * g * g + (((767 - rmean) * b * b) >> 8));
}

void hexToRgb(unsigned int value, RGB *rgb)
{
    rgb->r = value >> 16;
    rgb->g = value >> 8;
    rgb->b = value;
}

double colourDistance(const char *a, const char *b)
{
    unsigned int va, vb;
    RGB c1, c2;

    if (a == NULL || b == NULL)
        return 16777215.0;
    if (strcmp(a, b) == 0)
        return 0;
    if (strlen(a) != 7)
        return 16777215.0;
    if (strlen(b) != 8)
        return 16777215.0;
    va = strtol(a + 1, NULL, 16);
    vb = strtol(b + 2, NULL, 16);
    hexToRgb(va, &c1);
    hexToRgb(vb, &c2);
    return rgbDeltaE(&c1, &c2);
}
