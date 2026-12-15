#include "fifo.h"
#include "port.h"
#include <string.h>

fifo_state_t fifo_init(fifo_t *fifo, fifo_config_t config) {
    RETURN_IF_NULL(fifo, FIFO_ERROR);
    RETURN_IF_NULL(config.message, FIFO_ERROR);
    RETURN_IF_TRUE(config.size == 0, FIFO_ERROR);

    memset(fifo, 0, sizeof(fifo_t));

    fifo->message = config.message;
    fifo->size = config.size;
    return FIFO_OK;
}

fifo_state_t fifo_push(fifo_t *fifo, co_msg_t *msg) {
    RETURN_IF_NULL(fifo, FIFO_ERROR);
    RETURN_IF_NULL(msg, FIFO_ERROR);

    uint32_t state = port_enter_critical();
    if (fifo->count >= fifo->size) {
        fifo->lost_msg_count++;
        port_exit_critical(state);
        return FIFO_FULL;
    }

    memcpy(&fifo->message[fifo->head], msg, sizeof(co_msg_t));
    fifo->head = (fifo->head + 1) % fifo->size;
    fifo->count++;
    port_exit_critical(state);

    return FIFO_OK;
}

fifo_state_t fifo_pop(fifo_t *fifo, co_msg_t *msg) {
    RETURN_IF_NULL(fifo, FIFO_ERROR);
    RETURN_IF_NULL(msg, FIFO_ERROR);

    uint32_t state = port_enter_critical();
    if (fifo->count == 0) {
        port_exit_critical(state);
        return FIFO_EMPTY;
    }

    memcpy(msg, &fifo->message[fifo->tail], sizeof(co_msg_t));
    fifo->tail = (fifo->tail + 1) % fifo->size;
    fifo->count--;
    port_exit_critical(state);

    return FIFO_OK;
}

fifo_state_t fifo_peek(fifo_t *fifo, co_msg_t *msg) {
    RETURN_IF_NULL(fifo, FIFO_ERROR);
    RETURN_IF_NULL(msg, FIFO_ERROR);

    uint32_t state = port_enter_critical();
    if (fifo->count == 0) {
        port_exit_critical(state);
        return FIFO_EMPTY;
    }

    memcpy(msg, &fifo->message[fifo->tail], sizeof(co_msg_t));
    port_exit_critical(state);

    return FIFO_OK;
}

uint16_t fifo_is_empty(fifo_t *fifo) {
    RETURN_IF_NULL(fifo, 1);

    uint32_t state = port_enter_critical();
    uint16_t empty = (fifo->count == 0);
    port_exit_critical(state);
    return empty;
}

uint16_t fifo_get_lost(fifo_t *fifo) {
    RETURN_IF_NULL(fifo, 0);

    uint32_t state = port_enter_critical();
    uint16_t lost = fifo->lost_msg_count;
    port_exit_critical(state);
    return lost;
}

uint16_t fifo_is_full(fifo_t *fifo) {
    RETURN_IF_NULL(fifo, 0);

    uint32_t state = port_enter_critical();
    uint16_t full = (fifo->count >= fifo->size);
    port_exit_critical(state);
    return full;
}
