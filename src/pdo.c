#include "pdo.h"
#include "fifo.h"

co_res_t co_subscribe_pdo(co_obj_t *co, uint32_t id, co_hdl_t callback) {
    if (co == NULL || callback == NULL)
        return CANOPEN_ERROR;

    if (co_config_filter(co->banks, id, 0) != CANOPEN_OK)
        return CANOPEN_ERROR;
    if (co_config_callback(co, id, callback) != CANOPEN_OK)
        return CANOPEN_ERROR;

    return CANOPEN_OK;
}

co_res_t co_transmite_pdo(co_obj_t *co, uint32_t id, uint8_t *data, uint8_t dlc) {
    if (co == NULL || (data == NULL && dlc > 0) || dlc > COB_SIZE_DEF)
        return CANOPEN_ERROR;

    co_msg_t msg = {.dlc = dlc, .id = id};
    if (dlc > 0)
        memcpy(msg.data, data, dlc);
    fifo_state_t fifo_state = fifo_push(&co->fifo_tx, &msg);
    return (fifo_state == FIFO_OK) ? CANOPEN_OK : CANOPEN_ERROR;
}
