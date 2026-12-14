#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "esp_attr.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Lock-free Single-Producer Single-Consumer (SPSC) byte ring buffer.
 *
 * Capacity MUST be a power of two (mask = capacity - 1).
 * Safe across ISR <-> Task without disabling interrupts on ESP32-C6 (single-core
 * RISC-V) using acquire/release atomics.
 */
typedef struct {
    uint8_t *buf;
    uint32_t mask;
    atomic_uint_fast32_t head; /* Written only by producer */
    atomic_uint_fast32_t tail; /* Written only by consumer */
} ringbuf_spsc_t;

static inline void rb_init(ringbuf_spsc_t *rb, uint8_t *storage, uint32_t capacity_pow2)
{
    rb->buf = storage;
    rb->mask = capacity_pow2 - 1U;
    atomic_store_explicit(&rb->head, 0U, memory_order_relaxed);
    atomic_store_explicit(&rb->tail, 0U, memory_order_relaxed);
}

static inline IRAM_ATTR void rb_reset(ringbuf_spsc_t *rb)
{
    atomic_store_explicit(&rb->head, 0U, memory_order_relaxed);
    atomic_store_explicit(&rb->tail, 0U, memory_order_release);
}

static inline IRAM_ATTR uint32_t rb_capacity(const ringbuf_spsc_t *rb)
{
    return rb->mask + 1U;
}

static inline IRAM_ATTR uint32_t rb_used(const ringbuf_spsc_t *rb)
{
    uint32_t head = atomic_load_explicit(&rb->head, memory_order_acquire);
    uint32_t tail = atomic_load_explicit(&rb->tail, memory_order_acquire);
    return head - tail;
}

static inline IRAM_ATTR uint32_t rb_free(const ringbuf_spsc_t *rb)
{
    return rb_capacity(rb) - rb_used(rb);
}

static inline IRAM_ATTR size_t rb_write(ringbuf_spsc_t *rb, const uint8_t *src, size_t len)
{
    uint32_t head = atomic_load_explicit(&rb->head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&rb->tail, memory_order_acquire);
    uint32_t cap = rb->mask + 1U;
    uint32_t avail = cap - (head - tail);
    if (len > avail) {
        len = avail;
    }
    if (len == 0U) {
        return 0U;
    }

    uint32_t idx = head & rb->mask;
    uint32_t first = cap - idx;
    if (first > len) {
        first = (uint32_t)len;
    }
    memcpy(&rb->buf[idx], src, first);
    if (len > first) {
        memcpy(&rb->buf[0], src + first, len - first);
    }

    atomic_store_explicit(&rb->head, head + (uint32_t)len, memory_order_release);
    return len;
}

static inline IRAM_ATTR size_t rb_read(ringbuf_spsc_t *rb, uint8_t *dst, size_t max_len)
{
    uint32_t tail = atomic_load_explicit(&rb->tail, memory_order_relaxed);
    uint32_t head = atomic_load_explicit(&rb->head, memory_order_acquire);
    uint32_t avail = head - tail;
    if (max_len > avail) {
        max_len = avail;
    }
    if (max_len == 0U) {
        return 0U;
    }

    uint32_t cap = rb->mask + 1U;
    uint32_t idx = tail & rb->mask;
    uint32_t first = cap - idx;
    if (first > max_len) {
        first = (uint32_t)max_len;
    }
    memcpy(dst, &rb->buf[idx], first);
    if (max_len > first) {
        memcpy(dst + first, &rb->buf[0], max_len - first);
    }

    atomic_store_explicit(&rb->tail, tail + (uint32_t)max_len, memory_order_release);
    return max_len;
}

#ifdef __cplusplus
}
#endif
