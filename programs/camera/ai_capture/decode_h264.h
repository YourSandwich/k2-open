/* The two steps from a stored H.264 picture to a bitmap. GPLv3. */
#ifndef DECODE_H264_H
#define DECODE_H264_H

int decode_h264_to_nv21(void); /* main_capture.h264 to main_capture.nv21 */
int convert_nv21_to_bmp(void); /* main_capture.nv21 to the bitmap */

#endif
