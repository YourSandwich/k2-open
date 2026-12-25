/* Colour distance of two colour strings for the CFS colour match: master-server's untagged C colour object (stock file
 * name unknown; 1.1.8.0 0x103f40-0x104e98, 1.1.7.0 0xfdce0-0xfec38). Names are ours. GPLv3. */
#ifndef COLOURDISTANCE_H
#define COLOURDISTANCE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    unsigned char r;
    unsigned char g;
    unsigned char b;
} RGB;

double srgbToLinear(double c);
double labF(double t);
void rgbToXyz(double r, double g, double b, double *xyz);
void xyzToLab(double x, double y, double z, double *lab);
double deltaE76(const double *lab1, const double *lab2);
double deltaE2000(const double *lab1, const double *lab2, double kL, double kC, double kH);
double rgbDeltaE(const RGB *c1, const RGB *c2);
double redmeanDistance(RGB c1, RGB c2);
void hexToRgb(unsigned int value, RGB *rgb);
double colourDistance(const char *a, const char *b);

#ifdef __cplusplus
}
#endif

#endif
