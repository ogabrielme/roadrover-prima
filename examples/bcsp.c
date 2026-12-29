#include <string.h>
#include "bcsp.h"

#define RESEND_MS 250    /* same value as Manager.exe */

#define CHANNEL_ACK     0
#define CHANNEL_LINK 1

#define HAS_CRC   0x40
#define RELIABLE 0x80

static const uint8_t SYNC[4]      = { 0xDA, 0xDC, 0xED, 0xED };
static const uint8_t SYNC_RESP[4] = { 0xAC, 0xAF, 0xEF, 0xEE };
static const uint8_t CONF[4]      = { 0xAD, 0xEF, 0xAC, 0xED };
static const uint8_t CONF_RESP[4] = { 0xDE, 0xAD, 0xD0, 0xD0 };

static uint16_t crc(const uint8_t *d, int n)
{
    uint16_t c = 0xFFFF, reversed = 0;

    for (int i = 0; i < n; i++)
        for (int bit = 0; bit < 8; bit++)
            c = (uint16_t)((c ^ d[i] >> bit) & 1 ? c >> 1 ^ 0x8408 : c >> 1);
    for (int bit = 0; bit < 16; bit++)
        reversed = (uint16_t)(reversed << 1 | (c >> bit & 1));
    return reversed;
}

static int build(uint8_t *out, uint8_t marker, int channel, const uint8_t *data, int size)
{
    uint8_t q[4 + BCSP_SENDS + 2];
    uint16_t c;
    int n = 0;

    q[0] = marker | HAS_CRC;
    q[1] = (uint8_t)(size << 4 | channel);
    q[2] = (uint8_t)(size >> 4);
    q[3] = (uint8_t)~(q[0] + q[1] + q[2]);
    if (size)
        memcpy(q + 4, data, (size_t)size);
    c = crc(q, 4 + size);
    q[4 + size] = (uint8_t)(c >> 8);
    q[5 + size] = (uint8_t)c;

    out[n++] = 0xC0;
    for (int i = 0; i < 6 + size; i++) {
        if (q[i] == 0xC0 || q[i] == 0xDB) {
            out[n++] = 0xDB;
            out[n++] = q[i] == 0xC0 ? 0xDC : 0xDD;
        } else {
            out[n++] = q[i];
        }
    }
    out[n++] = 0xC0;
    return n;
}

static void restart(bcsp_t *b)
{
    b->phase = BCSP_SEARCHING;
    b->sent = b->send_ack = b->send_conf_resp = false;
    b->number = b->expected = 0;
    b->queued = 0;
}

static bcsp_result_t handle_link(bcsp_t *b)
{
    if (b->size < 4)
        return BCSP_NONE;
    if (!memcmp(b->data, SYNC, 4)) {
        bool dropped = b->phase == BCSP_CONNECTED;

        if (dropped)
            restart(b);
        b->send_sync_resp = true;
        return dropped ? BCSP_DROPPED : BCSP_NONE;
    }
    if (!memcmp(b->data, SYNC_RESP, 4) && b->phase == BCSP_SEARCHING) {
        b->phase = BCSP_CONFIRMING;
        b->sent = false;
    } else if (!memcmp(b->data, CONF, 4) && b->phase != BCSP_SEARCHING) {
        b->send_conf_resp = true;
    } else if (!memcmp(b->data, CONF_RESP, 4) && b->phase == BCSP_CONFIRMING) {
        b->phase = BCSP_CONNECTED;
        b->sent = false;
        return BCSP_UP;
    }
    return BCSP_NONE;
}

static bcsp_result_t handle_frame(bcsp_t *b)
{
    const uint8_t *q = b->frame;
    int n = b->loaded;

    if (b->overflowed || n < 4 || (uint8_t)(q[0] + q[1] + q[2] + q[3]) != 0xFF)
        return BCSP_NONE;
    if (q[0] & HAS_CRC) {
        n -= 2;
        if (n < 4 || crc(q, n) != (q[n] << 8 | q[n + 1]))
            return BCSP_NONE;
    }
    b->channel = q[1] & 0x0F;
    b->size = q[1] >> 4 | q[2] << 4;
    b->data = q + 4;
    if (b->size != n - 4)
        return BCSP_NONE;
    if (b->channel == CHANNEL_LINK)
        return handle_link(b);
    if (b->phase != BCSP_CONNECTED)
        return BCSP_NONE;

    if (b->queued && b->sent && (q[0] >> 3 & 7) == ((b->number + 1) & 7)) {
        b->queued--;
        memmove(b->queue, b->queue + 1, (size_t)b->queued * sizeof b->queue[0]);
        b->number = (b->number + 1) & 7;
        b->sent = false;
    }
    if (q[0] & RELIABLE) {
        b->send_ack = true;    /* repeated messages too: the acknowledgement may have been lost */
        if ((q[0] & 7) != b->expected)
            return BCSP_NONE;
        b->expected = (b->expected + 1) & 7;
    }
    return b->channel == CHANNEL_ACK ? BCSP_NONE : BCSP_MESSAGE;
}

bcsp_result_t bcsp_read_byte(bcsp_t *b, uint8_t byte)
{
    bcsp_result_t r = BCSP_NONE;

    if (byte == 0xC0) {
        if (b->inside && b->loaded)
            r = handle_frame(b);
        b->inside = true;
        b->escaped = b->overflowed = false;
        b->loaded = 0;
        return r;
    }
    if (!b->inside)
        return r;
    if (byte == 0xDB) {
        b->escaped = true;
        return r;
    }
    if (b->escaped) {
        byte = byte == 0xDC ? 0xC0 : byte == 0xDD ? 0xDB : byte;
        b->escaped = false;
    }
    if (b->loaded < (int)sizeof b->frame)
        b->frame[b->loaded++] = byte;
    else
        b->overflowed = true;
    return r;
}

bool bcsp_send(bcsp_t *b, int channel, const uint8_t *data, int size)
{
    if (b->phase != BCSP_CONNECTED || b->queued == BCSP_QUEUE || size > BCSP_SENDS)
        return false;
    b->queue[b->queued].channel = (uint8_t)channel;
    b->queue[b->queued].size = (uint16_t)size;
    memcpy(b->queue[b->queued].data, data, (size_t)size);
    b->queued++;
    return true;
}

int bcsp_next(bcsp_t *b, uint32_t now, uint8_t *out)
{
    if (b->send_sync_resp) {
        b->send_sync_resp = false;
        return build(out, 0, CHANNEL_LINK, SYNC_RESP, 4);
    }
    if (b->send_conf_resp) {
        b->send_conf_resp = false;
        return build(out, 0, CHANNEL_LINK, CONF_RESP, 4);
    }
    if ((b->phase != BCSP_CONNECTED || b->queued) && (!b->sent || now - b->when >= RESEND_MS)) {
        if (!b->sent)
            b->since = now;
        b->sent = true;
        b->when = now;
        if (b->phase != BCSP_CONNECTED)
            return build(out, 0, CHANNEL_LINK, b->phase == BCSP_SEARCHING ? SYNC : CONF, 4);
        b->send_ack = false;    /* included in this frame */
        return build(out, (uint8_t)(RELIABLE | b->expected << 3 | b->number), b->queue[0].channel,
                     b->queue[0].data, b->queue[0].size);
    }
    if (b->send_ack) {
        b->send_ack = false;
        return build(out, (uint8_t)(b->expected << 3), CHANNEL_ACK, NULL, 0);
    }
    return 0;
}
