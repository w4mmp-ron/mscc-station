/* cw-carrier (recv, Pi 0991a328): see cw_carrier_rx.c */
#ifndef CW_CARRIER_RX_H
#define CW_CARRIER_RX_H

#include <stdint.h>
#include "pthread.h"

extern int cw_carrier_rx_stopped(void);
extern pthread_mutex_t g_stream_lock;   /* held around every receive stream start / stop */

void cw_carrier_rx_set(uint8_t value);
void *CW_Carrier_RX_thread(void *arg);

#endif
