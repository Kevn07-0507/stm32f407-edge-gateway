#ifndef __RINGBUF_H
#define __RINGBUF_H

#include <stdint.h>

#define RB_SIZE 512U
#define RB_MASK (RB_SIZE - 1U)

typedef struct
{
    uint8_t buf[RB_SIZE];
    volatile uint16_t head;
    volatile uint16_t tail;
    volatile uint32_t dropped;
    
    
}     rb_t;

void rb_init(rb_t *rb);
int rb_put(rb_t *rb, uint8_t byte);
int rb_get(rb_t *rb, uint8_t *byte);
uint16_t rb_used(const rb_t *rb);          /* ��ǰ���˶��� */
uint16_t rb_free(const rb_t *rb);          /* ���ܴ���� */
int      rb_is_empty(const rb_t *rb);
int      rb_is_full(const rb_t *rb);

#endif
