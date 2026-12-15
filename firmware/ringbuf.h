/*
 * PillOS - tiny single-producer/single-consumer ring buffer
 *
 * Header-only and portable (no target dependencies) so it can be unit
 * tested on a PC: see tests/host_test.c. `size` must be a power of two.
 * One slot is always kept empty so "full" and "empty" are unambiguous
 * without a separate counter (cheap on a microcontroller).
 */
#ifndef PILLOS_RINGBUF_H
#define PILLOS_RINGBUF_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint8_t *buf;
    uint32_t size;   /* power of two */
    uint32_t head;   /* next write index */
    uint32_t tail;   /* next read index  */
} ringbuf_t;

static inline void ringbuf_init(ringbuf_t *rb, uint8_t *storage, uint32_t size)
{
    rb->buf = storage;
    rb->size = size;
    rb->head = 0;
    rb->tail = 0;
}

static inline uint32_t ringbuf_count(const ringbuf_t *rb)
{
    return (rb->head - rb->tail) & (rb->size - 1u);
}

static inline int ringbuf_is_empty(const ringbuf_t *rb)
{
    return rb->head == rb->tail;
}

/* Returns 1 on success, 0 when the buffer is full (byte dropped). */
static inline int ringbuf_push(ringbuf_t *rb, uint8_t byte)
{
    uint32_t next = (rb->head + 1u) & (rb->size - 1u);
    if (next == rb->tail) {
        return 0;
    }
    rb->buf[rb->head] = byte;
    rb->head = next;
    return 1;
}

/* Returns the byte (0..255) or -1 when empty. */
static inline int ringbuf_pop(ringbuf_t *rb)
{
    if (rb->head == rb->tail) {
        return -1;
    }
    uint8_t byte = rb->buf[rb->tail];
    rb->tail = (rb->tail + 1u) & (rb->size - 1u);
    return (int)byte;
}

#endif /* PILLOS_RINGBUF_H */
