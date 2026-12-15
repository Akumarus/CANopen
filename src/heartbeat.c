#include "heartbeat.h"
#include "port.h"

static co_res_t co_transmite_heartbeat(co_obj_t *co);

co_res_t co_config_heartbeat(co_obj_t *co, uint32_t interval_ms) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);

    co->heartbeat_interval_ms = interval_ms;
    co->heartbeat_enable = (interval_ms > 0);
    co->last_heartbeat_time = port_get_timestamp();
    return CANOPEN_OK;
}

co_res_t co_client_process_heartbeat(co_obj_t *co, co_msg_t *msg) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_NULL(msg, CANOPEN_ERROR);
    RETURN_IF_FALSE(co->role == CANOPEN_CLIENT, CANOPEN_ERROR);
    RETURN_IF_TRUE(msg->id < ID_HEARTBEAT, CANOPEN_ERROR);
    RETURN_IF_TRUE(msg->id > ID_HEARTBEAT + 0x7F, CANOPEN_ERROR);
    RETURN_IF_TRUE(msg->dlc < 1, CANOPEN_ERROR);

    uint8_t node_id = (uint8_t)(msg->id - ID_HEARTBEAT);
    co_node_t *node = co_get_node_obj(co, node_id);
    RETURN_IF_NULL(node, CANOPEN_ERROR);

    node->state = (co_nmt_state_t)msg->data[0];
    node->heartbeat.time = port_get_timestamp();
    node->heartbeat.online = true;
    return CANOPEN_OK;
}

co_res_t co_server_process_heartbeat(co_obj_t *co, uint32_t time) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_FALSE(co->role == CANOPEN_SERVER, CANOPEN_ERROR);

    RETURN_IF_FALSE(co->heartbeat_enable, CANOPEN_OK);
    RETURN_IF_TRUE(co->heartbeat_interval_ms == 0, CANOPEN_OK);
    RETURN_IF_TRUE(co->nmt_state == NMT_STATE_BOOTUP, CANOPEN_OK);
    RETURN_IF_TRUE(co->nmt_state == NMT_STATE_RESETING, CANOPEN_OK);

    uint32_t elapsed = time - co->last_heartbeat_time;
    if (elapsed >= co->heartbeat_interval_ms) {
        fifo_state_t fifo_res = co_transmite_heartbeat(co);
        RETURN_IF_FALSE(fifo_res == FIFO_OK, CANOPEN_ERROR);

        co->last_heartbeat_time = time;
    }
    return CANOPEN_OK;
}

static co_res_t co_transmite_heartbeat(co_obj_t *co) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_FALSE(co->role == CANOPEN_SERVER, CANOPEN_ERROR);

    RETURN_IF_FALSE(co->heartbeat_enable, CANOPEN_OK);
    RETURN_IF_TRUE(co->nmt_state == NMT_STATE_BOOTUP, CANOPEN_OK);
    RETURN_IF_TRUE(co->nmt_state == NMT_STATE_RESETING, CANOPEN_OK);

    co_msg_t msg = {0};
    msg.id = ID_HEARTBEAT + co->node_id;
    msg.dlc = 1;
    msg.data[0] = (uint8_t)co->nmt_state;
    RETURN_IF_FALSE(fifo_push(&co->fifo_tx, &msg) == FIFO_OK, CANOPEN_ERROR);
    return CANOPEN_OK;
}
