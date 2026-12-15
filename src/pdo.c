#include "pdo.h"
#include "fifo.h"

co_res_t co_subscribe_pdo(co_obj_t *co, uint32_t id, co_hdl_t callback) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_NULL(callback, CANOPEN_ERROR);
    RETURN_IF_TRUE(id > MAX_11BIT_ID, CANOPEN_ERROR);

    RETURN_IF_FALSE(co_config_filter(co->banks, id, 0) == CANOPEN_OK, CANOPEN_ERROR);
    RETURN_IF_FALSE(co_config_callback(co, id, callback) == CANOPEN_OK, CANOPEN_ERROR);
    return CANOPEN_OK;
}

co_res_t co_transmite_pdo(co_obj_t *co, uint32_t id, uint8_t *data, uint8_t dlc) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_TRUE(id > MAX_11BIT_ID, CANOPEN_ERROR);
    RETURN_IF_TRUE(dlc > COB_SIZE_DEF, CANOPEN_ERROR);
    RETURN_IF_NULL(data, CANOPEN_ERROR);

    co_msg_t msg = {.dlc = dlc, .id = id};
    if (dlc > 0)
        memcpy(msg.data, data, dlc);
    RETURN_IF_FALSE(fifo_push(&co->fifo_tx, &msg) == FIFO_OK, CANOPEN_ERROR);
    return CANOPEN_OK;
}
