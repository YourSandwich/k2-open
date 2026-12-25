/* A value between the points of a table, and an angle as 0 to 359 degrees. Its name in stock is not known. GPLv3. */
#include "interpolate.h"

double InterpolateTable(InterpolatePoint *table, int count, int x)
{
    for (int i = 0; i < count - 1; i++) {
        if (x >= table[i].x && x <= table[i + 1].x) {
            double ratio = (double)(x - table[i].x) / (table[i + 1].x - table[i].x);
            return table[i].y + ratio * (table[i + 1].y - table[i].y);
        }
    }
    return 0;
}

int NormalizeDegrees(int degrees)
{
    degrees %= 360;
    if (degrees < 0)
        degrees += 360;
    return degrees;
}
