/* Frames of the serial port between Windows and the vehicle microcontroller (MCU). See docs/mcu-protocol.md.

   FF AA command size data... checksum     requests an acknowledgement
   FF BB command size data... checksum     no acknowledgement
   FF 55 command 01                        acknowledgement

   The checksum is the XOR of command, size and data.
   There is no port access here: the caller writes the bytes to the port and delivers the ones it receives. */
#ifndef MCU_H
#define MCU_H

#include <stdbool.h>
#include <stdint.h>

#define MCU_MAX_DATA 250    /* limit used by Manager.exe */

typedef struct {
    bool wants_ack;
    uint8_t command;
    uint8_t size;
    uint8_t data[MCU_MAX_DATA];
} mcu_packet_t;

typedef enum {
    MCU_NONE,      /* the packet is not complete */
    MCU_PACKET,    /* complete packet in reader->packet */
    MCU_ACK,
    MCU_BAD_CHECKSUM,
    MCU_GARBAGE
} mcu_result_t;

/* Must start zeroed. The packet is valid until the next byte. */
typedef struct {
    int phase;
    int loaded;
    uint8_t checksum;
    uint8_t acked;    /* command of the last acknowledgement */
    mcu_packet_t packet;
} mcu_reader_t;

/* Returns the number of bytes written to out, or 0 if they do not fit. */
int mcu_build(uint8_t *out, int room, const mcu_packet_t *p);

/* Receives one byte at a time, in the order they arrive from the port. */
mcu_result_t mcu_read_byte(mcu_reader_t *r, uint8_t b);

#endif
