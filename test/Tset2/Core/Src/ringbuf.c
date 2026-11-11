#include "ringbuf.h"

void rb_init(rb_t *rb)
{
     rb->head = 0;
    rb->tail = 0;
    rb->dropped = 0;
}

int rb_put(rb_t *rb, uint8_t byte)
{
     uint16_t next = (uint16_t)((rb->head +1U) & RB_MASK);
    if(next == rb->tail)
    {
         rb->dropped++;
        return -1;
    }
    
    rb->buf[rb->head] = byte;
    rb->head = next;
    return 0;
}

int rb_is_empty(const rb_t *rb)
{
    return (rb->head == rb->tail);
}

int rb_is_full(const rb_t *rb)
{
    return (((rb->head + 1U) & RB_MASK) == rb->tail);
}

uint16_t rb_used(const rb_t *rb)
{
    return (uint16_t)((rb->head - rb->tail) & RB_MASK);
}

uint16_t rb_free(const rb_t *rb)
{
    return (uint16_t)(RB_MASK - rb_used(rb));
}

int rb_get(rb_t *rb, uint8_t *byte)
{
    if (rb->head == rb->tail)   /* 空 */
    {
        return -1;
    }

    *byte = rb->buf[rb->tail];  /* 先读数据 */
    rb->tail = (uint16_t)((rb->tail + 1U) & RB_MASK);  /* 再移动 tail */
    return 0;
}



