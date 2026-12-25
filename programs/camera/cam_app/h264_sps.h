/* The sequence parameter set (SPS) of an H.264 picture. Part of cam_app. GPLv3. */
#ifndef H264_SPS_H
#define H264_SPS_H

/* Clears the timing that a camera writes into the header, and all behind it. The length counts from the byte that names the unit.
   false: this is no sequence parameter set. */
bool h264_clear_sps_timing(unsigned char *unit, unsigned int length);

#endif
