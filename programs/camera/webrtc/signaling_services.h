/* The two ways Creality added to libpeer's signalling: through app-server's MQTT link, and by websockets to its cloud. GPLv3. */
#ifndef SIGNALING_SERVICES_H
#define SIGNALING_SERVICES_H

#include "peer_connection.h"
#include "signaling_observer.h"

typedef struct SignalingMqtt SignalingMqtt;
typedef struct SignalingWebsockets SignalingWebsockets;

void destroy_connection(PeerConnection *pc); /* in the main file of each program */

SignalingMqtt *signaling_mqtt_create(const char *host, int port, const char *call, const char *room, SignalingObserver *observer);
void signaling_mqtt_destroy(SignalingMqtt *mqtt);
void signaling_mqtt_dispatch(SignalingMqtt *mqtt);
void signaling_mqtt_shutdown(SignalingMqtt *mqtt);
void signaling_mqtt_send_answer(SignalingMqtt *mqtt, PeerConnection *pc, const char *sdp);

SignalingWebsockets *signaling_websockets_create(const char *host, int port, const char *call, const char *index_html,
                                                 SignalingObserver *observer);
void signaling_websockets_destroy(SignalingWebsockets *websockets);
void signaling_websockets_dispatch(SignalingWebsockets *websockets);
void signaling_websockets_shutdown(SignalingWebsockets *websockets);
void signaling_websockets_send_answer(SignalingWebsockets *websockets, PeerConnection *pc, const char *sdp);

#endif
