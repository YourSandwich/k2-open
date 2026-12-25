/* A queue with no peer: master-server 1.1.8.0's Appointment/Appointment.c, the calls other parts use, by stock entry.
 * Names are ours (stock is stripped). GPLv3. */
#ifndef APPOINTMENT_H
#define APPOINTMENT_H

#include "Main.h"

ManagerHandle *AppointmentInit(void *arg);   /* 0x25c28 */
int AppointmentExceptionHandleSemPost(void); /* 0x25d78: called when the program dies; does nothing */

#endif
