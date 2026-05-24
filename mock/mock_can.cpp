#include "hal_can.h"
#include <cstring>

struct CANBus {
    HAL_CAN_Frame_t  rx_fifo[HAL_CAN_RX_FIFO_SIZE];
    uint32_t         rx_head;
    uint32_t         rx_tail;
    HAL_CAN_Filter_t filters[HAL_CAN_MAX_FILTERS];
    uint8_t          filter_count;
    uint8_t          in_use;
    uint8_t          started;
};

static CANBus s_can[4];

static bool passes_filter(const CANBus *bus, const HAL_CAN_Frame_t *frame)
{
    if (bus->filter_count == 0)
        return true;   /* open bus — accept everything */

    for (int i = 0; i < bus->filter_count; i++) {
        const HAL_CAN_Filter_t *f = &bus->filters[i];
        if (f->extended != frame->extended)
            continue;
        if ((frame->id & f->mask) == (f->id & f->mask))
            return true;
    }
    return false;
}

static HAL_Status_t enqueue_rx(CANBus *bus, HAL_CAN_Handle_t *handle,
                                 const HAL_CAN_Frame_t *frame)
{
    uint32_t next = (bus->rx_head + 1) % HAL_CAN_RX_FIFO_SIZE;
    if (next == bus->rx_tail)
        return HAL_ERROR;   /* RX FIFO overflow */

    bus->rx_fifo[bus->rx_head] = *frame;
    bus->rx_head               = next;

    if (handle->rx_cb)
        handle->rx_cb(frame, handle->cb_user_data);

    return HAL_OK;
}

HAL_Status_t HAL_CAN_Init(HAL_CAN_Handle_t *handle, uint32_t bus,
                           const HAL_CAN_Config_t *config)
{
    if (!handle || !config || bus >= 4)
        return HAL_ERROR;
    if (handle->initialized)
        return HAL_BUSY;

    CANBus *b = &s_can[bus];
    memset(b, 0, sizeof(*b));
    b->in_use = 1;

    handle->bus         = bus;
    handle->config      = *config;
    handle->initialized = 1;
    handle->started     = 0;
    handle->priv        = b;
    return HAL_OK;
}

HAL_Status_t HAL_CAN_Deinit(HAL_CAN_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    CANBus *b = (CANBus *)handle->priv;
    b->in_use = 0;
    memset(handle, 0, sizeof(*handle));
    return HAL_OK;
}

HAL_Status_t HAL_CAN_Start(HAL_CAN_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    CANBus *b   = (CANBus *)handle->priv;
    b->started      = 1;
    handle->started = 1;
    return HAL_OK;
}

HAL_Status_t HAL_CAN_Stop(HAL_CAN_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    CANBus *b   = (CANBus *)handle->priv;
    b->started      = 0;
    handle->started = 0;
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

    CANBus *b = (CANBus *)handle->priv;

    /* Loopback routes the outgoing frame back through the RX path */
    if (handle->config.loopback && passes_filter(b, frame))
        return enqueue_rx(b, handle, frame);

    return HAL_OK;
}

HAL_Status_t HAL_CAN_Receive(HAL_CAN_Handle_t *handle,
                              HAL_CAN_Frame_t *frame,
                              uint32_t timeout_ms)
{
    HAL_UNUSED(timeout_ms);
    if (!handle || !handle->initialized || !frame)
        return HAL_ERROR;

    CANBus *b = (CANBus *)handle->priv;
    if (b->rx_head == b->rx_tail)
        return HAL_TIMEOUT;

    *frame      = b->rx_fifo[b->rx_tail];
    b->rx_tail  = (b->rx_tail + 1) % HAL_CAN_RX_FIFO_SIZE;
    return HAL_OK;
}

HAL_Status_t HAL_CAN_AddFilter(HAL_CAN_Handle_t *handle,
                                const HAL_CAN_Filter_t *filter)
{
    if (!handle || !handle->initialized || !filter)
        return HAL_ERROR;

    CANBus *b = (CANBus *)handle->priv;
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

/* ---- Test helpers ---- */

/* Inject a frame as if it arrived from the physical bus */
extern "C" HAL_Status_t HAL_CAN_MockInjectFrame(HAL_CAN_Handle_t *handle,
                                                  const HAL_CAN_Frame_t *frame)
{
    if (!handle || !handle->initialized || !frame)
        return HAL_ERROR;

    CANBus *b = (CANBus *)handle->priv;
    if (!passes_filter(b, frame))
        return HAL_OK;   /* filtered — not an error, just silently dropped */

    return enqueue_rx(b, handle, frame);
}
