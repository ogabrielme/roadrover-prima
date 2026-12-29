/* BCSP, the CSR transport protocol used by the Bluetooth module. See docs/bluetooth-protocol.md.

   C0  header (4 bytes)  data  CRC (2 bytes)  C0

   Inside the frame, C0 becomes DB DC and DB becomes DB DD. Each reliable message has a number from 0 to 7 and is
   retransmitted until the other side acknowledges it.

   There is no port or clock here: the caller writes the bytes to the port, delivers the ones it receives and provides the time. */
#ifndef BCSP_H
#define BCSP_H

#include <stdbool.h>
#include <stdint.h>

#define BCSP_MAX_SIZE  4095    /* the size fits in 12 bits */
#define BCSP_SENDS  128        /* largest message sent */
#define BCSP_QUEUE   16
#define BCSP_FRAME (2 * (4 + BCSP_SENDS + 2) + 2)

typedef enum {
    BCSP_NONE,
    BCSP_MESSAGE,    /* new message in channel, data and size */
    BCSP_UP,         /* the link was established */
    BCSP_DROPPED     /* the other side restarted: the queue was discarded */
} bcsp_result_t;

/* Must start zeroed. It then looks for the other side. */
typedef struct {
    int channel;
    const uint8_t *data;    /* valid until the next byte */
    int size;

    enum { BCSP_SEARCHING, BCSP_CONFIRMING, BCSP_CONNECTED } phase;
    bool send_sync_resp, send_conf_resp, send_ack;
    bool sent;    /* the pending frame was already sent once */
    uint32_t when;
    uint32_t since;    /* when the first message of the queue was first sent: shows whether the module stopped answering */

    uint8_t number;      /* of the first message of the queue */
    uint8_t expected;    /* of the next message to receive */
    int queued;
    struct { uint8_t channel; uint16_t size; uint8_t data[BCSP_SENDS]; } queue[BCSP_QUEUE];

    bool inside, escaped, overflowed;
    int loaded;
    uint8_t frame[4 + BCSP_MAX_SIZE + 2];
} bcsp_t;

/* Receives one byte at a time, in the order they arrive from the port. */
bcsp_result_t bcsp_read_byte(bcsp_t *b, uint8_t byte);

/* Puts a message in the queue. False if it does not fit or if not connected. */
bool bcsp_send(bcsp_t *b, int channel, const uint8_t *data, int size);

/* The next frame to write to the port, or 0 if there is nothing now. out: BCSP_FRAME bytes. now: clock in ms. Call it until it
   returns 0. */
int bcsp_next(bcsp_t *b, uint32_t now, uint8_t *out);

#endif
