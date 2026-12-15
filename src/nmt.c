#include "nmt.h"
#include "fifo.h"

#define NMT_SIZE 2

co_res_t co_srv_proc_nmt(co_obj_t *co, co_msg_t *msg) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_NULL(msg, CANOPEN_ERROR);
    RETURN_IF_FALSE(co->role == CANOPEN_SERVER, CANOPEN_ERROR);
    RETURN_IF_FALSE(msg->dlc >= NMT_SIZE, CANOPEN_ERROR);

    uint8_t node_id = msg->data[1];
    if (node_id != 0)
        RETURN_IF_FALSE(node_id == co->node_id, CANOPEN_ERROR);

    switch (msg->data[0]) {
    case NMT_CS_START:
        if (co->nmt_state == NMT_STATE_PRE_OPERATIONAL || co->nmt_state == NMT_STATE_STOPPED)
            co->nmt_state = NMT_STATE_OPERATIONAL;
        break;
    case NMT_CS_STOP:
        if (co->nmt_state == NMT_STATE_OPERATIONAL || co->nmt_state == NMT_STATE_PRE_OPERATIONAL)
            co->nmt_state = NMT_STATE_STOPPED;
        break;
    case NMT_CS_PREOP:
        if (co->nmt_state == NMT_STATE_OPERATIONAL || co->nmt_state == NMT_STATE_STOPPED)
            co->nmt_state = NMT_STATE_PRE_OPERATIONAL;
        break;
    case NMT_CS_RESET:
    case NMT_CS_COM_RESET:
        return co_nmt_send_bootup(co);
    default:
        return CANOPEN_ERROR;
    }

    return CANOPEN_OK;
}

co_res_t co_nmt_send_bootup(co_obj_t *co) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_FALSE(co->role == CANOPEN_SERVER, CANOPEN_ERROR);

    co_msg_t msg = {0};
    msg.id = ID_HEARTBEAT + co->node_id;
    msg.dlc = 1;
    msg.data[0] = NMT_STATE_BOOTUP;
    co->nmt_state = NMT_STATE_PRE_OPERATIONAL;
    RETURN_IF_FALSE(fifo_push(&co->fifo_tx, &msg) == FIFO_OK, CANOPEN_ERROR);
    return CANOPEN_OK;
}

co_res_t canopen_server_timeout(co_obj_t *canopen, uint32_t current_time) {
    RETURN_IF_NULL(canopen, CANOPEN_ERROR);
    RETURN_IF_FALSE(canopen->role == CANOPEN_SERVER, CANOPEN_ERROR);
    (void)current_time;

    RETURN_IF_TRUE(canopen->nmt_state == NMT_STATE_BOOTUP, co_nmt_send_bootup(canopen));

    return CANOPEN_OK;
}

co_res_t co_nmt_send_cmd(co_obj_t *co, uint8_t node_id, co_nmt_cmd_t cmd) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_FALSE(co->role == CANOPEN_CLIENT, CANOPEN_ERROR);
    RETURN_IF_TRUE(node_id > 0x7F, CANOPEN_ERROR);

    co_msg_t msg = {0};
    msg.id = ID_NMT;
    msg.dlc = NMT_SIZE;
    msg.data[0] = (uint8_t)cmd;
    msg.data[1] = node_id;

    RETURN_IF_FALSE(fifo_push(&co->fifo_tx, &msg) == FIFO_OK, CANOPEN_ERROR);
    return CANOPEN_OK;
}
