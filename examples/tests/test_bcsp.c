#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../bcsp.h"

static int errors;
#define CHECK(c) do { if (!(c)) { errors++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static bcsp_result_t deliver(bcsp_t *b, const uint8_t *q, int n)
{
    bcsp_result_t r = BCSP_NONE;

    for (int i = 0; i < n; i++) {
        bcsp_result_t x = bcsp_read_byte(b, q[i]);
        if (x != BCSP_NONE)
            r = x;
    }
    return r;
}

#define IS_EQUAL(q, n, ...) do { \
        static const uint8_t correct[] = { __VA_ARGS__ }; \
        CHECK((n) == (int)sizeof correct && !memcmp(q, correct, sizeof correct)); \
    } while (0)

/* Frames recorded on the head unit. */
static void test_recorded_frames(void)
{
    static const uint8_t SYNC_RESP[] = { 0xC0,0x40,0x41,0x00,0x7E,0xAC,0xAF,0xEF,0xEE,0xBB,0x84,0xC0 };
    static const uint8_t CONF_RESP[] = { 0xC0,0x40,0x41,0x00,0x7E,0xDE,0xAD,0xD0,0xD0,0x83,0x58,0xC0 };
    static const uint8_t MSG_REPLY[] = {
        0xC0,0x48,0x00,0x00,0xB7,0x5E,0x8C,0xC0,
        0xC0,0xC8,0xAD,0x00,0x8A,0x05,0x00,0x01,0x02,0x00,0x02,0x02,0x00,0x00,0x00,0x67,0x8D,0xC0 };
    static const uint8_t POWER_UP[] = { 4, 0, 1, 2, 0, 0, 0, 0 };
    static const uint8_t MSG_VERSION[] = { 4, 0, 1, 2, 0x64, 1, 0, 0 };
    static bcsp_t b;
    uint8_t q[BCSP_FRAME];
    int n;

    n = bcsp_next(&b, 1000, q);
    IS_EQUAL(q, n, 0xC0,0x40,0x41,0x00,0x7E,0xDA,0xDC,0xED,0xED,0xA9,0x7A,0xC0);
    CHECK(bcsp_next(&b, 1249, q) == 0);
    CHECK(bcsp_next(&b, 1250, q) == 12);
    CHECK(!bcsp_send(&b, 13, POWER_UP, sizeof POWER_UP));

    CHECK(deliver(&b, SYNC_RESP, sizeof SYNC_RESP) == BCSP_NONE);
    n = bcsp_next(&b, 1260, q);
    IS_EQUAL(q, n, 0xC0,0x40,0x41,0x00,0x7E,0xAD,0xEF,0xAC,0xED,0xA1,0xA6,0xC0);
    CHECK(deliver(&b, CONF_RESP, sizeof CONF_RESP) == BCSP_UP);
    CHECK(bcsp_next(&b, 9000, q) == 0);

    CHECK(bcsp_send(&b, 13, POWER_UP, sizeof POWER_UP));
    n = bcsp_next(&b, 9000, q);
    IS_EQUAL(q, n, 0xC0,0xDB,0xDC,0x8D,0x00,0xB2,0x04,0x00,0x01,0x02,0x00,0x00,0x00,0x00,0x90,0x08,0xC0);
    CHECK(deliver(&b, MSG_REPLY, sizeof MSG_REPLY) == BCSP_MESSAGE);
    CHECK(b.channel == 13 && b.size == 10 && b.data[5] == 2);
    n = bcsp_next(&b, 9001, q);
    IS_EQUAL(q, n, 0xC0,0x48,0x00,0x00,0xB7,0x5E,0x8C,0xC0);
    CHECK(bcsp_next(&b, 9999, q) == 0);

    CHECK(bcsp_send(&b, 13, MSG_VERSION, sizeof MSG_VERSION));
    n = bcsp_next(&b, 9999, q);
    IS_EQUAL(q, n, 0xC0,0xC9,0x8D,0x00,0xA9,0x04,0x00,0x01,0x02,0x64,0x01,0x00,0x00,0xBC,0x1E,0xC0);
}

/* One side sends to the other, over a line that loses and corrupts bytes. */
typedef struct { int next, connected, dropped, wrong_count; } seen_t;

static void transfer(bcsp_t *from, bcsp_t *to, seen_t *v, uint32_t now, int corrupt)
{
    uint8_t q[BCSP_FRAME];
    int n;

    while ((n = bcsp_next(from, now, q)) != 0) {
        for (int i = 0; i < n; i++) {
            uint8_t x = q[i];

            if (corrupt && rand() % corrupt == 0) {
                if (rand() % 2)
                    continue;
                x ^= (uint8_t)(1 << rand() % 8);
            }
            switch (bcsp_read_byte(to, x)) {
            case BCSP_UP: v->connected++; break;
            case BCSP_DROPPED: v->dropped++; break;
            case BCSP_MESSAGE:
                if (to->size != 3 + v->next % 100 || to->data[0] != (uint8_t)v->next
                    || to->data[to->size - 1] != 0xC0)
                    v->wrong_count++;
                v->next++;
                break;
            default: break;
            }
        }
    }
}

static void test_bad_line(int corrupt)
{
    static bcsp_t a, b;
    seen_t va = { 0, 0, 0, 0 }, vb = va;
    int sent_a = 0, sent_b = 0;
    uint32_t now = 0xFFFFF000;    /* the clock overflows during the test */

    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    for (int i = 0; i < 400000 && (va.next < 300 || vb.next < 300); i++, now += 10) {
        uint8_t d[BCSP_SENDS];

        memset(d, 0xDB, sizeof d);
        d[0] = (uint8_t)sent_a;
        d[2 + sent_a % 100] = 0xC0;
        if (sent_a < 300 && bcsp_send(&a, 13, d, 3 + sent_a % 100))
            sent_a++;
        memset(d, 0xDB, sizeof d);
        d[0] = (uint8_t)sent_b;
        d[2 + sent_b % 100] = 0xC0;
        if (sent_b < 300 && bcsp_send(&b, 2, d, 3 + sent_b % 100))
            sent_b++;
        transfer(&a, &b, &vb, now, corrupt);
        transfer(&b, &a, &va, now, corrupt);
    }
    CHECK(va.next == 300 && vb.next == 300);
    CHECK(va.wrong_count == 0 && vb.wrong_count == 0);
    CHECK(va.connected == 1 && vb.connected == 1 && va.dropped == 0 && vb.dropped == 0);
}

static void test_drop(void)
{
    static bcsp_t a, b;
    static const uint8_t HELLO[] = { 0, 0, 0xC0 };
    seen_t va = { 0, 0, 0, 0 }, vb = va;
    uint32_t now = 0;

    for (int i = 0; i < 100; i++, now += 10) {
        transfer(&a, &b, &vb, now, 0);
        transfer(&b, &a, &va, now, 0);
    }
    CHECK(va.connected == 1 && vb.connected == 1);

    memset(&b, 0, sizeof b);    /* the module restarted */
    CHECK(bcsp_send(&a, 13, HELLO, sizeof HELLO));
    for (int i = 0; i < 100; i++, now += 10) {
        transfer(&a, &b, &vb, now, 0);
        transfer(&b, &a, &va, now, 0);
    }
    CHECK(va.dropped == 1 && va.connected == 2 && vb.connected == 2);
    CHECK(vb.next == 0);    /* the queue is not sent after a restart */
    CHECK(bcsp_send(&a, 13, HELLO, sizeof HELLO));
    transfer(&a, &b, &vb, now, 0);
    CHECK(vb.next == 1 && vb.wrong_count == 0);
}

static void test_garbage(void)
{
    static bcsp_t b;
    uint8_t q[BCSP_FRAME];

    for (int i = 0; i < 200000; i++)
        CHECK(bcsp_read_byte(&b, (uint8_t)(rand() % 40 ? rand() : 0xC0)) == BCSP_NONE);
    for (int i = 0; i < 20000; i++)    /* a frame that never ends */
        CHECK(bcsp_read_byte(&b, 0x55) == BCSP_NONE);
    CHECK(bcsp_read_byte(&b, 0xC0) == BCSP_NONE);
    CHECK(bcsp_next(&b, 5000, q) == 12);
}

int main(void)
{
    test_recorded_frames();
    test_bad_line(0);
    test_bad_line(2000);
    test_bad_line(200);
    test_drop();
    test_garbage();
    puts(errors ? "bcsp: FAILED" : "bcsp: ok");
    return errors != 0;
}
