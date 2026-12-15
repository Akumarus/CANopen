#include "heartbeat.h"
#include "port.h"

static co_res_t co_transmite_heartbeat(co_obj_t *co);

co_res_t co_config_heartbeat(co_obj_t *co, uint32_t interval_ms) {
    if (co == NULL)
        return CANOPEN_ERROR;

    co->heartbeat_interval_ms = interval_ms;
    co->heartbeat_enable = (interval_ms > 0);
    co->last_heartbeat_time = port_get_timestamp();
    return CANOPEN_OK;
}

co_res_t co_client_process_heartbeat(co_obj_t *co, co_msg_t *msg) {
    assert(co != NULL);
    assert(msg != NULL);
    assert(co->role == CANOPEN_CLIENT);

    if (msg->dlc < 1)
        return CANOPEN_ERROR;

    uint8_t node_id = (uint8_t)(msg->id - ID_HEARTBEAT);
    co_node_t *node = co_get_node_obj(co, node_id);
    if (node == NULL)
        return CANOPEN_ERROR;

    node->state = (co_nmt_state_t)msg->data[0];
    node->heartbeat.time = port_get_timestamp();
    node->heartbeat.online = true;
    return CANOPEN_OK;
}

co_res_t co_server_process_heartbeat(co_obj_t *co, uint32_t time) {
    assert(co != NULL);
    assert(co->role == CANOPEN_SERVER);

    if (!co->heartbeat_enable || co->heartbeat_interval_ms == 0 ||
        co->nmt_state == NMT_STATE_BOOTUP || co->nmt_state == NMT_STATE_RESETING)
        return CANOPEN_OK;

    uint32_t elapsed = time - co->last_heartbeat_time;
    if (elapsed >= co->heartbeat_interval_ms) {
        fifo_state_t fifo_res = co_transmite_heartbeat(co);
        if (fifo_res != FIFO_OK)
            return CANOPEN_ERROR;

        co->last_heartbeat_time = time;
    }
    return CANOPEN_OK;
}

static co_res_t co_transmite_heartbeat(co_obj_t *co) {
    assert(co != NULL);
    assert(co->role == CANOPEN_SERVER);

    if (!co->heartbeat_enable || co->nmt_state == NMT_STATE_BOOTUP ||
        co->nmt_state == NMT_STATE_RESETING)
        return CANOPEN_OK;

    co_msg_t msg = {0};
    msg.id = ID_HEARTBEAT + co->node_id;
    msg.dlc = 1;
    msg.data[0] = (uint8_t)co->nmt_state;
    fifo_state_t fifo_state = fifo_push(&co->fifo_tx, &msg);
    return (fifo_state == FIFO_OK) ? CANOPEN_OK : CANOPEN_ERROR;
}
