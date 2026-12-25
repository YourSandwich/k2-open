/* How much filament to push out when the colour changes: part of display-server 1.1.8.0, by stock entry; stock does not
 * name the file. Names are ours: stock is stripped. GPLv3. */
#ifndef FLUSH_VOLUME_H
#define FLUSH_VOLUME_H

typedef struct {
    unsigned char red;
    unsigned char green;
    unsigned char blue;
} RgbColor;

/* mm3 to push out from one colour to the next: 60 and `least` more, 800 at most */
int FlushVolume(const RgbColor *from, const RgbColor *to, float least); /* 0x4efa4 */
int FlushSpeed(float flow, float radius);                               /* 0x4f2ec: mm/min for a flow in mm3/s */

#endif
