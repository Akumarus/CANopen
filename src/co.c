#include "co.h"
#include "heartbeat.h"
#include "nmt.h"
#include "pdo.h"
#include "port.h"
#include "sdo.h"

static bool co_is_callback_registered(const co_obj_t *canopen, uint32_t id);
static void co_init_nodes(co_obj_t *co);
static void co_init_filters(co_obj_t *co);
static void co_init_fifo(co_obj_t *co_obj);
static void co_init_callbacks(co_obj_t *canopen);
static void co_check_timeout(co_timeout_t *cob, uint32_t current_time);

co_res_t co_init(co_obj_t *co, co_role_t role, uint8_t node_id, uint32_t ide) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);

    memset(co, 0, sizeof(*co));
    co->ide = ide;
    co->role = role;
    co->node_id = node_id;
    co->node_count = 0;
    co->info.bank_count = 0;
    co->info.status.all = 0;
    co->info.callbacks_count = 0;
    co->nmt_state = (role == CANOPEN_SERVER) ? NMT_STATE_PRE_OPERATIONAL : NMT_STATE_BOOTUP;
    co->timestamp = port_get_timestamp();
    co->last_heartbeat_time = co->timestamp;

    co_init_fifo(co);
    co_init_nodes(co);
    co_init_filters(co);
    co_init_callbacks(co);
    port_can_init();

    return CANOPEN_OK;
}

co_res_t co_config_node_id(co_obj_t *co, uint8_t node_id) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_TRUE(node_id == 0, CANOPEN_ERROR);
    RETURN_IF_TRUE(node_id > 0x7F, CANOPEN_ERROR);

    for (uint8_t i = 0; i < co->node_count; i++) {
        RETURN_IF_TRUE(co->node[i].id == node_id, CANOPEN_OK);
    }

    for (uint8_t i = 0; i < NODES_COUNT; i++) {
        if (co->node[i].id == 0xFF) {
            co->node[i].id = node_id;
            co->node_count++;
            return CANOPEN_OK;
        }
    }
    return CANOPEN_ERROR;
}

co_res_t co_process_msg_tx(co_obj_t *co) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);

    co_msg_t msg = {0};
    while (fifo_peek(&co->fifo_tx, &msg) == FIFO_OK) {
        RETURN_IF_FALSE(port_get_free_mailboxes() != 0, CANOPEN_ERROR);
        RETURN_IF_FALSE(port_can_send(msg.id, COB_RTR_DATA, co->ide, msg.dlc, msg.data),
                        CANOPEN_ERROR);
        RETURN_IF_FALSE(fifo_pop(&co->fifo_tx, &msg) == FIFO_OK, CANOPEN_ERROR);
    }

    return CANOPEN_OK;
}

co_res_t co_process_msg_rx(co_obj_t *co) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);

    co_msg_t msg = {0};
    while (fifo_pop(&co->fifo_rx, &msg) == FIFO_OK) {
        uint32_t current_time = port_get_timestamp();
        uint8_t node_id = (uint8_t)(msg.id & 0x7F);
        co_node_t *node = co_get_node_obj(co, node_id);
        uint32_t base_id = msg.id & 0x780;
        switch (base_id) {
        case ID_TSDO:
            co_client_process_sdo(co, &msg);
            if (node != NULL) {
                node->sdo.time = current_time;
                node->sdo.online = true;
            }
            break;
        case ID_RSDO:
            co_server_process_sdo(co, &msg);
            if (node != NULL) {
                node->sdo.time = current_time;
                node->sdo.online = true;
            }
            break;
        case ID_RPDO1:
        case ID_TPDO1:
        case ID_RPDO2:
        case ID_TPDO2:
        case ID_RPDO3:
        case ID_TPDO3:
        case ID_RPDO4:
        case ID_TPDO4:
            if (node != NULL) {
                node->pdo.time = current_time;
                node->pdo.online = true;
            }
            break;
        case ID_NMT:
            co_srv_proc_nmt(co, &msg);
            break;
        case ID_SYNC:
            break;
        // case TYPE_EMCY:
        //     break;
        case ID_HEARTBEAT:
            if (co->role == CANOPEN_CLIENT) {
                co_client_process_heartbeat(co, &msg);
            } else if (node != NULL) {
                node->heartbeat.time = current_time;
                node->heartbeat.online = true;
            }
            break;
        default:
            break;
        }

        for (uint8_t i = 0; i < co->info.callbacks_count; i++) {
            if ((co->callbacks[i].id == msg.id) && (co->callbacks[i].callback != NULL)) {
                co->callbacks[i].callback(&msg);
            }
        }
    }

    return CANOPEN_OK;
}

co_res_t co_process_time(co_obj_t *co) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);

    uint32_t current_time = port_get_timestamp();
    for (uint8_t i = 0; i < co->node_count; i++) {
        co_node_t *node = &co->node[i];

        if (node->id == 0xFF)
            break;

        /** Проверяем на связь с узлом сети по pdo/sdo/nmt */
        co_check_timeout(&node->pdo, current_time);
        co_check_timeout(&node->sdo, current_time);
        co_check_timeout(&node->heartbeat, current_time);
    }

    return CANOPEN_OK;
}

static void co_check_timeout(co_timeout_t *cob, uint32_t current_time) {
    if (cob->online && ((uint32_t)(current_time - cob->time) > cob->timeout))
        cob->online = false;
}

co_res_t co_config_callback(co_obj_t *co, uint32_t id, co_hdl_t callback) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_NULL(callback, CANOPEN_ERROR);
    RETURN_IF_FALSE(co->info.callbacks_count < MAX_CALLBACKS, CANOPEN_ERROR);
    RETURN_IF_TRUE(co_is_callback_registered(co, id), CANOPEN_ERROR);

    co->callbacks[co->info.callbacks_count].id = id;
    co->callbacks[co->info.callbacks_count].callback = callback;
    co->info.callbacks_count++;
    return CANOPEN_OK;
}

co_res_t co_handle_messages(co_obj_t *co, uint32_t fifo) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_TRUE(fifo > COB_RX_FIFO1, CANOPEN_ERROR);

    co_msg_t msg = {0};
    RETURN_IF_FALSE(port_can_receive_message(&msg.id, msg.data, &msg.dlc, fifo), CANOPEN_ERROR);
    RETURN_IF_FALSE(fifo_push(&co->fifo_rx, &msg) == FIFO_OK, CANOPEN_ERROR);

    return CANOPEN_OK;
}

co_node_t *co_get_node_obj(co_obj_t *co, uint8_t node_id) {
    RETURN_IF_NULL(co, NULL);
    RETURN_IF_TRUE(node_id > 0x7F, NULL);

    for (uint8_t i = 0; i < NODES_COUNT; i++) {
        RETURN_IF_TRUE(co->node[i].id == node_id, &co->node[i]);
    }
    return NULL;
}

static bool co_is_callback_registered(const co_obj_t *canopen, uint32_t id) {
    for (uint8_t i = 0; i < canopen->info.callbacks_count; i++) {
        RETURN_IF_TRUE(canopen->callbacks[i].id == id, true);
    }
    return false;
}

static void co_init_callbacks(co_obj_t *canopen) {
    for (uint8_t i = 0; i < MAX_CALLBACKS; i++) {
        canopen->callbacks[i].id = 0;
        canopen->callbacks[i].callback = NULL;
    }
}

static void co_init_nodes(co_obj_t *co) {
    for (uint8_t i = 0; i < NODES_COUNT; i++) {
        memset(&co->node[i], 0, sizeof(co_node_t));
        co->node[i].id = 0xFF;
    }
}

static void co_init_filters(co_obj_t *co) {
    for (uint8_t i = 0; i < MAX_BANK_COUNT; i++) {
        memset(&co->banks[i], 0, sizeof(co_bank_t));
        co->banks[i].fifo = 0xFF;
    }
}

static void co_init_fifo(co_obj_t *canopen) {
    fifo_config_t fifo_tx_config = {.message = canopen->buffer_tx, .size = CAN_FIFO_SIZE};
    fifo_config_t fifo_rx_config = {.message = canopen->buffer_rx, .size = CAN_FIFO_SIZE};
    fifo_init(&canopen->fifo_tx, fifo_tx_config);
    fifo_init(&canopen->fifo_rx, fifo_rx_config);
}
