#include "ringbuf.h"
#include "check.h"

int main(void)
{
    uint8_t store[4], v = 0;
    ringbuf_t rb;

    CHECK_EQ_HEX("size 0 rejected",        ringbuf_init(&rb, store, 0), 0);
    CHECK_EQ_HEX("size 3 (not 2^n) rejected", ringbuf_init(&rb, store, 3), 0);
    CHECK_EQ_HEX("null storage rejected",  ringbuf_init(&rb, 0, 4), 0);
    CHECK_EQ_HEX("size 4 accepted",        ringbuf_init(&rb, store, 4), 1);

    CHECK_EQ_HEX("pop from empty fails",   ringbuf_pop(&rb, &v), 0);
    ringbuf_push(&rb, 10); ringbuf_push(&rb, 20); ringbuf_push(&rb, 30);
    CHECK_EQ_HEX("count after 3 pushes",   ringbuf_count(&rb), 3);
    ringbuf_pop(&rb, &v);
    CHECK_EQ_HEX("FIFO order: first out",  v, 10);
    ringbuf_pop(&rb, &v);
    CHECK_EQ_HEX("FIFO order: second out", v, 20);

    ringbuf_push(&rb, 40); ringbuf_push(&rb, 50); ringbuf_push(&rb, 60);   /* wraps the array */
    CHECK_EQ_HEX("full after refill",      ringbuf_count(&rb), 4);
    CHECK_EQ_HEX("push to full fails",     ringbuf_push(&rb, 99), 0);
    CHECK_EQ_HEX("full push keeps count",  ringbuf_count(&rb), 4);
    ringbuf_pop(&rb, &v); CHECK_EQ_HEX("wrap: 30", v, 30);
    ringbuf_pop(&rb, &v); CHECK_EQ_HEX("wrap: 40", v, 40);
    ringbuf_pop(&rb, &v); CHECK_EQ_HEX("wrap: 50", v, 50);
    ringbuf_pop(&rb, &v); CHECK_EQ_HEX("wrap: 60", v, 60);
    CHECK_EQ_HEX("empty again",             ringbuf_count(&rb), 0);

    int ok = 1;                                       /* long soak: many wrap-arounds stay in order */
    for (uint32_t i = 0; i < 5000u; i++) {
        uint8_t in = (uint8_t)i, out = 0;
        if (!ringbuf_push(&rb, in) || !ringbuf_pop(&rb, &out) || out != in) ok = 0;
    }
    CHECK_EQ_HEX("5000 push/pop cycles in order", ok, 1);
    return check_summary();
}
