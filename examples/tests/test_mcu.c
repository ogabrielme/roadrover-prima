#include <stdio.h>
#include <string.h>
#include "../mcu.h"

static int errors;
#define CHECK(c) do { if (!(c)) { errors++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static mcu_result_t read(mcu_reader_t *l, const uint8_t *b, int n)
{
    mcu_result_t r = MCU_NONE;
    for (int i = 0; i < n; i++)
        r = mcu_read_byte(l, b[i]);
    return r;
}

/* version request, sent by Manager.exe when it opens the port (0001f458) */
static const uint8_t VERSION[] = { 0xFF, 0xAA, 0x50, 0x01, 0x5C, 0x0D };
/* video source: rear camera (000ace1c) */
static const uint8_t CAMERA[] = { 0xFF, 0xAA, 0x24, 0x01, 0x06, 0x23 };

static void test_build(void)
{
    uint8_t s[300];
    mcu_packet_t version = { true, 0x50, 1, { 0x5C } };
    mcu_packet_t camera = { true, 0x24, 1, { 6 } };

    CHECK(mcu_build(s, sizeof s, &version) == 6 && !memcmp(s, VERSION, 6));
    CHECK(mcu_build(s, sizeof s, &camera) == 6 && !memcmp(s, CAMERA, 6));
    CHECK(mcu_build(s, 5, &version) == 0);
}

static void test_round_trip(void)
{
    uint8_t s[300];
    mcu_reader_t l = { 0 };

    for (int t = 0; t <= MCU_MAX_DATA; t++) {
        mcu_packet_t p = { t & 1, (uint8_t)(t * 7), (uint8_t)t, { 0 } };
        for (int i = 0; i < t; i++)
            p.data[i] = (uint8_t)(0xFF - i);
        int n = mcu_build(s, sizeof s, &p);
        CHECK(n == t + 5);
        CHECK(read(&l, s, n) == MCU_PACKET);
        CHECK(l.packet.command == p.command && l.packet.size == p.size);
        CHECK(l.packet.wants_ack == p.wants_ack);
        CHECK(!memcmp(l.packet.data, p.data, (size_t)t));
    }
}

/* After each error, the reader must recover. */
static void test_problems(void)
{
    static const uint8_t ACK[] = { 0xFF, 0x55, 0x50, 0x01 };
    static const uint8_t BAD_CHECKSUM[] = { 0xFF, 0xAA, 0x50, 0x01, 0x5C, 0x0C };
    static const uint8_t GARBAGE[] = { 0x00, 0x13, 0xFF, 0x12 };
    static const uint8_t REPEATED_FF[] = { 0xFF, 0xFF, 0xFF, 0xAA, 0x50, 0x01, 0x5C, 0x0D };
    static const uint8_t TOO_BIG[] = { 0xFF, 0xAA, 0x50, 0xFF };
    mcu_reader_t l = { 0 };

    CHECK(read(&l, ACK, 4) == MCU_ACK && l.acked == 0x50);
    CHECK(read(&l, BAD_CHECKSUM, 6) == MCU_BAD_CHECKSUM);
    CHECK(read(&l, VERSION, 6) == MCU_PACKET);
    CHECK(read(&l, GARBAGE, 4) == MCU_GARBAGE);
    CHECK(read(&l, VERSION, 6) == MCU_PACKET);
    CHECK(read(&l, REPEATED_FF, 8) == MCU_PACKET);
    CHECK(read(&l, TOO_BIG, 4) == MCU_GARBAGE);
    CHECK(read(&l, VERSION, 6) == MCU_PACKET);
}

/* When the ignition is turned off, the MCU mixes plain text with the packets. */
static void test_ignition_off(void)
{
    static const uint8_t IGNITION[] = "STATUS_SLEEP\r\n\xFF\xAA\x81\x01\x02\x82";
    mcu_reader_t l = { 0 };

    for (int i = 0; i < 5; i++)
        CHECK(read(&l, IGNITION, sizeof IGNITION - 1) == MCU_PACKET && l.packet.command == 0x81 && l.packet.data[0] == 2);
}

int main(void)
{
    test_build();
    test_round_trip();
    test_problems();
    test_ignition_off();
    puts(errors ? "mcu: FAILED" : "mcu: ok");
    return errors != 0;
}
