/* Cuts H.264 pictures into RTP packets for one connection. libpeer's examples/video_on_demand/h264_packetizer.c of 2022-05-07 (MIT, see
 * LICENSE.libpeer) with Creality's buffer that grows; webrtc 1.1.8.0, 0x197a8-0x19c84. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "h264_packetizer.h"
#include "log.h"

#define BUFFER_SIZE (200 * 1024 + 4)

struct H264Packetizer {
  struct rtp_payload_t handler;
  void *encoder;
  uint8_t *buffer;
  size_t size;
  PeerConnection *pc;
};

static void* h264_packetizer_alloc(void *param, int bytes) {
  H264Packetizer *h264_packetizer = (H264Packetizer*)param;
  if(h264_packetizer->size - 4 <= (size_t)bytes) {
    if(h264_packetizer->size - bytes > 300 * 1024 || h264_packetizer->size < (size_t)(bytes + 4)) {
      int size = bytes + 100 * 1024 + 4;
      uint8_t start_code[4] = {0, 0, 0, 1};
      uint8_t *buffer = NULL;
      buffer = (uint8_t*)realloc(h264_packetizer->buffer, size);
      if(h264_packetizer->buffer == NULL) {
        LOG(ERROR, 35, "[pc:%p] realloc %d\r\n", h264_packetizer->pc, size);
        return NULL;
      }
      h264_packetizer->buffer = buffer;
      memcpy(h264_packetizer->buffer, start_code, sizeof(start_code));
    }
  }
  return h264_packetizer->buffer + 4;
}

static void h264_packetizer_free(void *param, void *packet) {
  (void)param;
  (void)packet;
}

static int h264_packetizer_packet(void *param, const void *packet, int bytes, uint32_t timestamp, int flags) {
  (void)timestamp;
  (void)flags;
  H264Packetizer *h264_packetizer = (H264Packetizer*)param;
  peer_connection_send_rtp_packet(h264_packetizer->pc, (uint8_t*)packet, bytes);
  return 0;
}

H264Packetizer* h264_packetizer_create(PeerConnection *pc) {
  uint8_t start_code[4] = {0, 0, 0, 1};
  H264Packetizer *h264_packetizer = NULL;
  h264_packetizer = (H264Packetizer*)malloc(sizeof(struct H264Packetizer));
  h264_packetizer->handler.alloc = h264_packetizer_alloc;
  h264_packetizer->handler.free = h264_packetizer_free;
  h264_packetizer->handler.packet = h264_packetizer_packet;
  h264_packetizer->size = BUFFER_SIZE;
  h264_packetizer->buffer = (uint8_t*)malloc(h264_packetizer->size);
  memcpy(h264_packetizer->buffer, start_code, sizeof(start_code));
  LOG(INFO, 67, "pt: %d\r\n", pc->rtp_map.pt_h264);
  h264_packetizer->encoder = rtp_payload_encode_create(pc->rtp_map.pt_h264, "H264", 0, 1, &h264_packetizer->handler, h264_packetizer);
  h264_packetizer->pc = pc;
  return h264_packetizer;
}

void h264_packetizer_destroy(H264Packetizer *h264_packetizer) {
  if(h264_packetizer) {
    if(h264_packetizer->encoder)
      rtp_payload_encode_destroy(h264_packetizer->encoder);
    if(h264_packetizer->buffer)
      free(h264_packetizer->buffer);
    free(h264_packetizer);
    h264_packetizer = NULL;
  }
}

void h264_packetizer_send(H264Packetizer *h264_packetizer, uint8_t *buf, size_t size, unsigned long timestamp) {
  if(h264_packetizer->encoder == NULL) {
    return;
  }
  rtp_payload_encode_input(h264_packetizer->encoder, buf, size, timestamp);
}
