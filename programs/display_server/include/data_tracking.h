/* Records of use, as JSON lines in the printer's own files: display-server 1.1.8.0's
 * k1_horizontal_ui/data_tracking.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef DATA_TRACKING_H
#define DATA_TRACKING_H

void TrackFault(int code, const char *key, const char *text);  /* 0x4e680: a fault was shown */
void TrackAppraisal(int type, const char *message, int print); /* 0x4e8ac: the user's word on a finished print */

#endif
