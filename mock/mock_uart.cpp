#include "hal_uart.h"
#include <algorithm>
#include <cstring>

struct UARTState {
    uint8_t  rx_buf[HAL_UART_FIFO_SIZE];
    uint16_t rx_head;
    uint16_t rx_tail;
    uint8_t  tx_buf[HAL_UART_FIFO_SIZE];
    uint16_t tx_len;
    uint8_t  in_use;
};

static UARTState s_uart[HAL_UART_MAX_DEVICES];

HAL_Status_t HAL_UART_Init(HAL_UART_Handle_t *handle, uint32_t port,
                            const HAL_UART_Config_t *config)
{
    if (!handle || !config || port >= HAL_UART_MAX_DEVICES)
        return HAL_ERROR;
    if (handle->initialized)
        return HAL_BUSY;

    UARTState *st = &s_uart[port];
    memset(st, 0, sizeof(*st));
    st->in_use = 1;

    handle->port        = port;
    handle->config      = *config;
    handle->initialized = 1;
    handle->priv        = st;
    return HAL_OK;
}

HAL_Status_t HAL_UART_Deinit(HAL_UART_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    UARTState *st = (UARTState *)handle->priv;
    st->in_use = 0;
    memset(handle, 0, sizeof(*handle));
    return HAL_OK;
}

HAL_Status_t HAL_UART_Transmit(HAL_UART_Handle_t *handle,
                                const uint8_t *data, size_t len,
                                uint32_t timeout_ms)
{
    HAL_UNUSED(timeout_ms);
    if (!handle || !handle->initialized || !data)
        return HAL_ERROR;

    UARTState *st  = (UARTState *)handle->priv;
    size_t     n   = std::min(len, (size_t)(HAL_UART_FIFO_SIZE - 1));
    memcpy(st->tx_buf, data, n);
    st->tx_len = (uint16_t)n;

    if (handle->tx_done_cb)
        handle->tx_done_cb(handle->cb_user_data);

    return (n == len) ? HAL_OK : HAL_ERROR;
}

HAL_Status_t HAL_UART_Receive(HAL_UART_Handle_t *handle,
                               uint8_t *data, size_t len,
                               size_t *received, uint32_t timeout_ms)
{
    HAL_UNUSED(timeout_ms);
    if (!handle || !handle->initialized || !data || !received)
        return HAL_ERROR;

    UARTState *st    = (UARTState *)handle->priv;
    size_t     count = 0;

    while (count < len && st->rx_tail != st->rx_head) {
        data[count++] = st->rx_buf[st->rx_tail];
        st->rx_tail   = (uint16_t)((st->rx_tail + 1) % HAL_UART_FIFO_SIZE);
    }

    *received = count;
    return (count > 0) ? HAL_OK : HAL_TIMEOUT;
}

HAL_Status_t HAL_UART_RegisterRxCallback(HAL_UART_Handle_t *handle,
                                          HAL_UART_RxCallback_t cb,
                                          void *user_data)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    handle->rx_cb        = cb;
    handle->cb_user_data = user_data;
    return HAL_OK;
}

HAL_Status_t HAL_UART_FlushRx(HAL_UART_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    UARTState *st = (UARTState *)handle->priv;
    st->rx_head = st->rx_tail = 0;
    return HAL_OK;
}

/* ---- Test helpers ---- */

extern "C" HAL_Status_t HAL_UART_MockInjectRx(HAL_UART_Handle_t *handle,
                                               const uint8_t *data, size_t len)
{
    if (!handle || !handle->initialized || !data)
        return HAL_ERROR;

    UARTState *st = (UARTState *)handle->priv;

    for (size_t i = 0; i < len; i++) {
        uint16_t next = (uint16_t)((st->rx_head + 1) % HAL_UART_FIFO_SIZE);
        if (next == st->rx_tail)
            return HAL_ERROR;   /* RX FIFO full */

        st->rx_buf[st->rx_head] = data[i];
        st->rx_head             = next;

        if (handle->rx_cb)
            handle->rx_cb(data[i], handle->cb_user_data);
    }
    return HAL_OK;
}

extern "C" uint16_t HAL_UART_MockGetTxData(HAL_UART_Handle_t *handle,
                                            uint8_t *buf, size_t buf_len)
{
    if (!handle || !handle->initialized || !buf)
        return 0;

    UARTState *st = (UARTState *)handle->priv;
    uint16_t   n  = (uint16_t)std::min((size_t)st->tx_len, buf_len);
    memcpy(buf, st->tx_buf, n);
    return n;
}
