#include "sdo.h"
#include "obj.h"
#include "port.h"

static co_res_t co_process_upload_sdo(co_obj_t *co, co_msg_t *msg);
static co_res_t co_process_download_sdo(co_obj_t *co, co_msg_t *msg);
static co_res_t co_sdo_send_abort(co_obj_t *co, co_msg_t *msg, uint32_t abort_code);

#define SDO_DEFAULT_TIMEOUT_MS 1000
#define SDO_GET_SIZE_FROM_CMD(msg) (4U - (((msg)->data[0] & SDO_SIZE_N_MASK) >> 2))

co_res_t co_subscribe_sdo(co_obj_t *co, uint32_t id, co_hdl_t callback) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_NULL(callback, CANOPEN_ERROR);
    RETURN_IF_TRUE(id > MAX_11BIT_ID, CANOPEN_ERROR);
    RETURN_IF_FALSE(co_config_filter(co->banks, ID_RSDO + (id & 0x7F), 1) == CANOPEN_OK,
                    CANOPEN_ERROR);
    RETURN_IF_FALSE(co_config_filter(co->banks, ID_TSDO + (id & 0x7F), 1) == CANOPEN_OK,
                    CANOPEN_ERROR);
    RETURN_IF_FALSE(co_config_callback(co, id, callback) == CANOPEN_OK, CANOPEN_ERROR);

    return CANOPEN_OK;
}

co_res_t co_transmite_sdo(co_obj_t *co, uint32_t id, uint8_t *data, uint8_t dlc) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_TRUE(id > MAX_11BIT_ID, CANOPEN_ERROR);
    RETURN_IF_TRUE(dlc > COB_SIZE_DEF, CANOPEN_ERROR);
    if (dlc > 0)
        RETURN_IF_NULL(data, CANOPEN_ERROR);

    co_msg_t msg = {.dlc = dlc, .id = id};
    if (dlc > 0)
        memcpy(msg.data, data, dlc);
    RETURN_IF_FALSE(fifo_push(&co->fifo_tx, &msg) == FIFO_OK, CANOPEN_ERROR);
    return CANOPEN_OK;
}

co_res_t co_client_process_sdo(co_obj_t *co, co_msg_t *msg) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_NULL(msg, CANOPEN_ERROR);
    RETURN_IF_TRUE(msg->dlc < 1, CANOPEN_ERROR);
    return CANOPEN_OK;
}

co_res_t co_server_process_sdo(co_obj_t *co, co_msg_t *msg) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_NULL(msg, CANOPEN_ERROR);
    RETURN_IF_TRUE(msg->dlc < 4, CANOPEN_ERROR);

    switch (msg->data[0]) {
    case SDO_REQ_UPLOAD:
        return co_process_upload_sdo(co, msg);
    case SDO_REQ_WRITE_1BYTE:
    case SDO_REQ_WRITE_2BYTE:
    case SDO_REQ_WRITE_3BYTE:
    case SDO_REQ_WRITE_4BYTE:
        return co_process_download_sdo(co, msg);
    case SDO_REQ_ABORT:
        return CANOPEN_OK;
    default:
        return co_sdo_send_abort(co, msg, SDO_ABORT_INVALID_CS);
    }
}

static co_res_t co_process_upload_sdo(co_obj_t *co, co_msg_t *msg) {
    uint16_t idx = (uint16_t)((msg->data[2] << 8) | msg->data[1]);
    uint8_t sidx = msg->data[3];
    uint32_t size = co_od_size(idx, sidx);
    RETURN_IF_FALSE(size != 0, co_sdo_send_abort(co, msg, SDO_ABORT_OBJ_NOT_EXIST));
    RETURN_IF_FALSE(size <= 4, co_sdo_send_abort(co, msg, SDO_ABORT_GENERAL));

    uint8_t data[4] = {0};
    uint32_t read = co_od_read(idx, sidx, data, sizeof(data));
    RETURN_IF_FALSE(read != 0, co_sdo_send_abort(co, msg, SDO_ABORT_WRITEONLY));

    co_msg_t response = {0};
    response.id = ID_TSDO + (msg->id & 0x7F);
    response.dlc = 8;
    response.data[0] = (uint8_t)(SDO_RESP_UPLOAD_DATA | SDO_FLAG_EXPEDITED |
                                 SDO_FLAG_SIZE_INDICATED | (((4U - read) & 0x03U) << 2));
    response.data[1] = msg->data[1];
    response.data[2] = msg->data[2];
    response.data[3] = msg->data[3];
    memcpy(&response.data[4], data, sizeof(data));
    return co_transmite_sdo(co, response.id, response.data, response.dlc);
}

static co_res_t co_process_download_sdo(co_obj_t *co, co_msg_t *msg) {
    uint8_t data_size = (uint8_t)SDO_GET_SIZE_FROM_CMD(msg);
    uint16_t idx = (uint16_t)((msg->data[2] << 8) | msg->data[1]);
    uint8_t sidx = msg->data[3];
    RETURN_IF_FALSE(data_size > 0, co_sdo_send_abort(co, msg, SDO_ABORT_GENERAL));
    RETURN_IF_FALSE(data_size <= 4, co_sdo_send_abort(co, msg, SDO_ABORT_GENERAL));

    uint32_t written = co_od_write(idx, sidx, &msg->data[4], data_size);
    RETURN_IF_FALSE(written != 0, co_sdo_send_abort(co, msg, SDO_ABORT_GENERAL));

    co_msg_t response = {0};
    response.id = ID_TSDO + (msg->id & 0x7F);
    response.dlc = 8;
    response.data[0] = SDO_RESP_DOWNLOAD_OK;
    response.data[1] = msg->data[1];
    response.data[2] = msg->data[2];
    response.data[3] = msg->data[3];
    return co_transmite_sdo(co, response.id, response.data, response.dlc);
}

static co_res_t co_sdo_send_abort(co_obj_t *co, co_msg_t *msg, uint32_t abort_code) {
    RETURN_IF_NULL(co, CANOPEN_ERROR);
    RETURN_IF_NULL(msg, CANOPEN_ERROR);

    co_msg_t response = {0};
    response.id = ID_TSDO + (msg->id & 0x7F);
    response.dlc = 8;
    response.data[0] = SDO_REQ_ABORT;
    response.data[1] = msg->data[1];
    response.data[2] = msg->data[2];
    response.data[3] = msg->data[3];
    response.data[4] = (uint8_t)(abort_code & 0xFFU);
    response.data[5] = (uint8_t)((abort_code >> 8) & 0xFFU);
    response.data[6] = (uint8_t)((abort_code >> 16) & 0xFFU);
    response.data[7] = (uint8_t)((abort_code >> 24) & 0xFFU);
    return co_transmite_sdo(co, response.id, response.data, response.dlc);
}
