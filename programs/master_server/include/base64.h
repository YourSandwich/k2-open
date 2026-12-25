/* The Base64 of Eclipse Paho's MQTT C client, src/Base64.h of version 1.3.1, EDL-1.0: utils/LICENSE.paho. */
#ifndef BASE64_H
#define BASE64_H

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned int b64_size_t;
typedef unsigned char b64_data_t;

/* The bytes written, 0 when out is too small; a zero follows them where there is room. */
b64_size_t Base64_decode(b64_data_t *out, b64_size_t out_len, const char *in, b64_size_t in_len);
b64_size_t Base64_encode(char *out, b64_size_t out_len, const b64_data_t *in, b64_size_t in_len);
b64_size_t Base64_decodeLength(const char *in, b64_size_t in_len);
b64_size_t Base64_encodeLength(const b64_data_t *in, b64_size_t in_len);

#ifdef __cplusplus
}
#endif

#endif
