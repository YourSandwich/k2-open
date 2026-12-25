/* A value between the points of a table: master-server 1.1.8.0's untagged file from 0x1adae8. Names are ours (stock is
 * stripped). GPLv3. */
#ifndef INTERPOLATE_H
#define INTERPOLATE_H

typedef struct InterpolatePoint {
    int x;
    int y;
} InterpolatePoint;

double InterpolateTable(InterpolatePoint *table, int count, int x); /* 0x1adae8: 0 outside the table */
int NormalizeDegrees(int degrees);                                  /* 0x1adb70: 0 to 359 */

#endif
