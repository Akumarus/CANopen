#include "obj.h"
#include "macros.h"
#include "params.h"

static co_od_t *co_od_item_find(uint16_t index, uint8_t sub_index);
static bool co_od_item_validate(const co_od_t *obj, const void *data);
static uint32_t co_od_item_size(const co_od_t *obj);

uint32_t co_od_read(uint16_t index, uint8_t sub_index, void *data, uint32_t size) {
    RETURN_IF_NULL(data, 0);
    RETURN_IF_TRUE(size == 0, 0);

    co_od_t *obj = co_od_item_find(index, sub_index);
    RETURN_IF_NULL(obj, 0);
    RETURN_IF_TRUE(obj->access == OD_WO, 0);

    uint32_t obj_size = co_od_item_size(obj);
    RETURN_IF_TRUE(obj_size == 0, 0);

    uint32_t copy_size = (size < obj_size) ? size : obj_size;
    memcpy(data, obj->pdata, copy_size);
    if (obj->type == OD_TYPE_STRING && copy_size < size)
        ((char *)data)[copy_size] = '\0';

    return copy_size;
}

uint32_t co_od_write(uint16_t index, uint8_t sub_index, void *data, uint32_t size) {
    RETURN_IF_NULL(data, 0);
    RETURN_IF_TRUE(size == 0, 0);

    co_od_t *obj = co_od_item_find(index, sub_index);
    RETURN_IF_NULL(obj, 0);
    RETURN_IF_TRUE(obj->access == OD_RO, 0);

    uint32_t obj_size = co_od_item_size(obj);
    RETURN_IF_TRUE(obj_size == 0, 0);
    RETURN_IF_TRUE(size > obj_size, 0);
    if (obj->type != OD_TYPE_STRING)
        RETURN_IF_FALSE(size == obj_size, 0);
    RETURN_IF_TRUE(co_od_item_validate(obj, data) == true, 0);

    memcpy(obj->pdata, data, size);
    if (obj->type == OD_TYPE_STRING && size < obj_size)
        ((char *)obj->pdata)[size] = '\0';

    return size;
}

uint32_t co_od_size(uint16_t index, uint8_t sub_index) {
    co_od_t *obj = co_od_item_find(index, sub_index);
    RETURN_IF_NULL(obj, 0);

    return co_od_item_size(obj);
}

uint16_t co_od_count(void) { return OBJECT_DICTIONARY_SIZE; }

/* Поиск объекта в словаре */
static co_od_t *co_od_item_find(uint16_t idx, uint8_t sidx) {
    // TODO Нужно сделать быстрый перебор
    for (uint16_t i = 0; i < OBJECT_DICTIONARY_SIZE; i++) {
        if (object_dictionary[i].idx == idx) {
            RETURN_IF_TRUE(object_dictionary[i].sidx == sidx, &object_dictionary[i]);
        }
    }
    return NULL;
}

/* Проверка на выход за пределы максимального и минимального значения */
static bool co_od_item_validate(const co_od_t *obj, const void *data) {
    RETURN_IF_NULL(obj, true);
    RETURN_IF_NULL(data, true);
    RETURN_IF_TRUE(obj->type == OD_TYPE_STRING, false);
    RETURN_IF_TRUE(obj->type == OD_TYPE_BOOL, false);

    switch (obj->type) {
    case OD_TYPE_INT8: {
        int8_t value;
        memcpy(&value, data, sizeof(value));
        return (value >= obj->min_val.i8 && value <= obj->max_val.i8);
    }
    case OD_TYPE_UINT8: {
        uint8_t value;
        memcpy(&value, data, sizeof(value));
        return (value >= obj->min_val.u8 && value <= obj->max_val.u8);
    }
    case OD_TYPE_INT16: {
        int16_t value;
        memcpy(&value, data, sizeof(value));
        return (value >= obj->min_val.i16 && value <= obj->max_val.i16);
    }
    case OD_TYPE_UINT16: {
        uint16_t value;
        memcpy(&value, data, sizeof(value));
        return (value >= obj->min_val.u16 && value <= obj->max_val.u16);
    }
    case OD_TYPE_INT32: {
        int32_t value;
        memcpy(&value, data, sizeof(value));
        return (value >= obj->min_val.i32 && value <= obj->max_val.i32);
    }
    case OD_TYPE_UINT32: {
        uint32_t value;
        memcpy(&value, data, sizeof(value));
        return (value >= obj->min_val.u32 && value <= obj->max_val.u32);
    }
    case OD_TYPE_FLOAT32: {
        float value;
        memcpy(&value, data, sizeof(value));
        return (value >= obj->min_val.f32 && value <= obj->max_val.f32);
    }
    default:
        break;
    }

    return false;
}

static uint32_t co_od_item_size(const co_od_t *obj) {
    RETURN_IF_NULL(obj, 0);

    uint32_t size = 0;
    switch (obj->type) {
    case OD_TYPE_INT8:
        size = sizeof(int8_t);
        break;
    case OD_TYPE_UINT8:
        size = sizeof(uint8_t);
        break;
    case OD_TYPE_INT16:
        size = sizeof(int16_t);
        break;
    case OD_TYPE_UINT16:
        size = sizeof(uint16_t);
        break;
    case OD_TYPE_INT32:
        size = sizeof(int32_t);
        break;
    case OD_TYPE_UINT32:
        size = sizeof(uint32_t);
        break;
    case OD_TYPE_FLOAT32:
        size = sizeof(float);
        break;
    case OD_TYPE_BOOL:
        size = sizeof(bool);
        break;
    case OD_TYPE_STRING:
        size = (uint32_t)strlen((const char *)obj->pdata);
        break;
    default:
        break;
    }
    return size;
}
