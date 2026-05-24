/*
 * CAN HAL — reference skeleton for porting to a real target.
 *
 * On STM32: use bxCAN or FDCAN peripheral via the CubeHAL.
 * Filter banks on STM32 are shared between CAN1/CAN2 — configure them
 * before calling HAL_CAN_Start.
 */
#include "hal_can.h"
#include <string.h>

typedef struct {
    HAL_CAN_Frame_t  rx_fifo[HAL_CAN_RX_FIFO_SIZE];
    uint32_t         rx_head;
    uint32_t         rx_tail;
    HAL_CAN_Filter_t filters[HAL_CAN_MAX_FILTERS];
    uint8_t          filter_count;
    uint8_t          in_use;
    uint8_t          started;
} can_bus_t;

static can_bus_t s_can[4];

static int passes_filter(const can_bus_t *b, const HAL_CAN_Frame_t *frame)
{
    if (b->filter_count == 0)
        return 1;

    for (int i = 0; i < b->filter_count; i++) {
        const HAL_CAN_Filter_t *f = &b->filters[i];
        if (f->extended != frame->extended)
            continue;
        if ((frame->id & f->mask) == (f->id & f->mask))
            return 1;
    }
    return 0;
}

HAL_Status_t HAL_CAN_Init(HAL_CAN_Handle_t *handle, uint32_t bus,
                           const HAL_CAN_Config_t *config)
{
    if (!handle || !config || bus >= 4)
        return HAL_ERROR;
    if (handle->initialized)
        return HAL_BUSY;

    can_bus_t *b = &s_can[bus];
    memset(b, 0, sizeof(*b));
    b->in_use = 1;

    handle->bus         = bus;
    handle->config      = *config;
    handle->initialized = 1;
    handle->started     = 0;
    handle->priv        = b;

    /* On real hardware: configure bit timing, enable CAN peripheral clock */
    return HAL_OK;
}

HAL_Status_t HAL_CAN_Deinit(HAL_CAN_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    can_bus_t *b = (can_bus_t *)handle->priv;
    b->in_use = 0;
    memset(handle, 0, sizeof(*handle));
    return HAL_OK;
}

HAL_Status_t HAL_CAN_Start(HAL_CAN_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    can_bus_t *b    = (can_bus_t *)handle->priv;
    b->started          = 1;
    handle->started     = 1;
    return HAL_OK;
}

HAL_Status_t HAL_CAN_Stop(HAL_CAN_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    can_bus_t *b    = (can_bus_t *)handle->priv;
    b->started          = 0;
    handle->started     = 0;
    return HAL_OK;
}

HAL_Status_t HAL_CAN_Transmit(HAL_CAN_Handle_t *handle,
                               const HAL_CAN_Frame_t *frame,
                               uint32_t timeout_ms)
{
    HAL_UNUSED(timeout_ms);
    if (!handle || !handle->initialized || !frame)
        return HAL_ERROR;
    if (!handle->started)
        return HAL_ERROR;
    if (frame->dlc > HAL_CAN_MAX_DLC)
        return HAL_ERROR;

    can_bus_t *b = (can_bus_t *)handle->priv;

    if (handle->config.loopback && passes_filter(b, frame)) {
        uint32_t next = (b->rx_head + 1) % HAL_CAN_RX_FIFO_SIZE;
        if (next == b->rx_tail)
            return HAL_ERROR;
        b->rx_fifo[b->rx_head] = *frame;
        b->rx_head             = next;
        if (handle->rx_cb)
            handle->rx_cb(frame, handle->cb_user_data);
    }
    return HAL_OK;
}

HAL_Status_t HAL_CAN_Receive(HAL_CAN_Handle_t *handle,
                              HAL_CAN_Frame_t *frame,
                              uint32_t timeout_ms)
{
    HAL_UNUSED(timeout_ms);
    if (!handle || !handle->initialized || !frame)
        return HAL_ERROR;

    can_bus_t *b = (can_bus_t *)handle->priv;
    if (b->rx_head == b->rx_tail)
        return HAL_TIMEOUT;

    *frame     = b->rx_fifo[b->rx_tail];
    b->rx_tail = (b->rx_tail + 1) % HAL_CAN_RX_FIFO_SIZE;
    return HAL_OK;
}

HAL_Status_t HAL_CAN_AddFilter(HAL_CAN_Handle_t *handle,
                                const HAL_CAN_Filter_t *filter)
{
    if (!handle || !handle->initialized || !filter)
        return HAL_ERROR;

    can_bus_t *b = (can_bus_t *)handle->priv;
    if (b->filter_count >= HAL_CAN_MAX_FILTERS)
        return HAL_ERROR;

    b->filters[b->filter_count++] = *filter;
    return HAL_OK;
}

HAL_Status_t HAL_CAN_RegisterRxCallback(HAL_CAN_Handle_t *handle,
                                         HAL_CAN_RxCallback_t cb,
                                         void *user_data)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    handle->rx_cb        = cb;
    handle->cb_user_data = user_data;
    return HAL_OK;
}
