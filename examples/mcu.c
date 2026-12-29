#include "mcu.h"

int mcu_build(uint8_t *out, int room, const mcu_packet_t *p)
{
    int total = p->size + 5;
    uint8_t checksum = p->command ^ p->size;

    if (p->size > MCU_MAX_DATA || room < total)
        return 0;

    out[0] = 0xFF;
    out[1] = p->wants_ack ? 0xAA : 0xBB;
    out[2] = p->command;
    out[3] = p->size;
    for (int i = 0; i < p->size; i++) {
        out[4 + i] = p->data[i];
        checksum ^= p->data[i];
    }
    out[total - 1] = checksum;
    return total;
}

enum { WAIT_START, KIND, COMMAND, LENGTH, PAYLOAD, CHECKSUM, ACK_1, ACK_2 };

mcu_result_t mcu_read_byte(mcu_reader_t *r, uint8_t b)
{
    mcu_packet_t *p = &r->packet;

    switch (r->phase) {
    case WAIT_START:
        if (b != 0xFF)
            return MCU_GARBAGE;
        r->phase = KIND;
        return MCU_NONE;

    case KIND:
        if (b == 0xFF)    /* repeated FF: the last one counts */
            return MCU_NONE;
        if (b == 0xAA || b == 0xBB) {
            p->wants_ack = (b == 0xAA);
            r->phase = COMMAND;
            return MCU_NONE;
        }
        if (b == 0x55) {
            r->phase = ACK_1;
            return MCU_NONE;
        }
        r->phase = WAIT_START;
        return MCU_GARBAGE;

    case COMMAND:
        p->command = b;
        r->checksum = b;
        r->phase = LENGTH;
        return MCU_NONE;

    case LENGTH:
        if (b > MCU_MAX_DATA) {
            r->phase = WAIT_START;
            return MCU_GARBAGE;
        }
        p->size = b;
        r->checksum ^= b;
        r->loaded = 0;
        r->phase = b ? PAYLOAD : CHECKSUM;
        return MCU_NONE;

    case PAYLOAD:
        p->data[r->loaded++] = b;
        r->checksum ^= b;
        if (r->loaded == p->size)
            r->phase = CHECKSUM;
        return MCU_NONE;

    case CHECKSUM:
        r->phase = WAIT_START;
        return b == r->checksum ? MCU_PACKET : MCU_BAD_CHECKSUM;

    case ACK_1:
        r->acked = b;
        r->phase = ACK_2;
        return MCU_NONE;

    default:    /* ACK_2 */
        r->phase = WAIT_START;
        return MCU_ACK;
    }
}
