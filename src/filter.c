#include "filter.h"
#include "port.h"

static uint8_t co_find_free_bank(co_bank_t *bank, uint16_t id, uint8_t fifo);

co_res_t co_config_filter(co_bank_t *bank, uint32_t id, uint8_t fifo) {
    assert(bank != NULL);
    assert((fifo == 0) || (fifo == 1));
    if (id > MAX_11BIT_ID)
        return CANOPEN_ERROR;

    uint8_t num = co_find_free_bank(bank, (uint16_t)id, fifo);
    if (num >= MAX_BANK_COUNT)
        return CANOPEN_ERROR;

    co_filter_t filter = {0};
    filter.bank = num;
    filter.mode = COB_FILTER_MODE_IDLIST;
    filter.scale = COB_FILTER_SIZE_16BIT;
    filter.id_high = bank[num].ids[0];
    filter.id_low = (bank[num].used > 1) ? bank[num].ids[1] : 0;
    filter.mask_high = (bank[num].used > 2) ? bank[num].ids[2] : 0;
    filter.mask_low = (bank[num].used > 3) ? bank[num].ids[3] : 0;
    filter.fifo = fifo;
    filter.active = 1;
    filter.end_bank = MAX_BANK_COUNT;
    if (!port_can_init_filter(&filter))
        return CANOPEN_ERROR;

    return CANOPEN_OK;
}

static uint8_t co_find_free_bank(co_bank_t *bank, uint16_t id, uint8_t fifo) {
    uint16_t shifted_id = (uint16_t)(id << 5);

    for (uint8_t i = 0; i < MAX_BANK_COUNT; i++) {
        if (bank[i].used > 0 && bank[i].fifo == fifo) {
            for (uint8_t j = 0; j < bank[i].used; j++) {
                if (bank[i].ids[j] == shifted_id)
                    return i;
            }
        }
    }

    for (uint8_t i = 0; i < MAX_BANK_COUNT; i++) {
        if (bank[i].used == 0 || (bank[i].fifo == fifo && bank[i].used < IDS_PER_BANK)) {
            if (bank[i].used == 0)
                bank[i].fifo = fifo;

            bank[i].ids[bank[i].used] = shifted_id;
            bank[i].used++;
            return i;
        }
    }
    return 0xFF;
}
