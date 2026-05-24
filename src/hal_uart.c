/*
 * UART HAL — reference skeleton for porting to a real target.
 *
 * On an STM32F4 you would replace these bodies with calls to the CMSIS HAL:
 *   UART_HandleTypeDef *const hw = get_huart(handle->port);
 *   return (HAL_UART_Transmit(hw, data, len, timeout_ms) == HAL_OK)
 *              ? HAL_OK : HAL_TIMEOUT;
 *
 * The mock backend (mock/mock_uart.cpp) provides a host-side implementation
 * used by unit tests and the demo binary.  Link against that instead of this
 * file when building for the simulator.
 */
#include "hal_uart.h"
#include <string.h>

/* Static port state — matches what mock_uart.cpp manages */
typedef struct {
    uint8_t  rx_buf[HAL_UART_FIFO_SIZE];
    uint16_t rx_head;
    uint16_t rx_tail;
    uint8_t  tx_buf[HAL_UART_FIFO_SIZE];
    uint16_t tx_len;
    uint8_t  in_use;
} uart_port_t;

static uart_port_t s_ports[HAL_UART_MAX_DEVICES];

HAL_Status_t HAL_UART_Init(HAL_UART_Handle_t *handle, uint32_t port,
                            const HAL_UART_Config_t *config)
{
    if (!handle || !config || port >= HAL_UART_MAX_DEVICES)
        return HAL_ERROR;
    if (handle->initialized)
        return HAL_BUSY;

    uart_port_t *p = &s_ports[port];
    if (p->in_use)
        return HAL_BUSY;

    memset(p, 0, sizeof(*p));
    p->in_use = 1;

    handle->port        = port;
    handle->config      = *config;
    handle->initialized = 1;
    handle->priv        = p;

    /* On real hardware: configure UART peripheral registers here */
    return HAL_OK;
}

HAL_Status_t HAL_UART_Deinit(HAL_UART_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    uart_port_t *p = (uart_port_t *)handle->priv;
    p->in_use = 0;

    /* On real hardware: disable peripheral clock, reset GPIO pins */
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

    uart_port_t *p = (uart_port_t *)handle->priv;
    size_t       n = (len < HAL_UART_FIFO_SIZE) ? len : (HAL_UART_FIFO_SIZE - 1u);
    memcpy(p->tx_buf, data, n);
    p->tx_len = (uint16_t)n;

    /* On real hardware: load DR/TDR and wait for TC flag within timeout_ms */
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

    uart_port_t *p     = (uart_port_t *)handle->priv;
    size_t       count = 0;

    while (count < len && p->rx_tail != p->rx_head) {
        data[count++] = p->rx_buf[p->rx_tail];
        p->rx_tail    = (uint16_t)((p->rx_tail + 1u) % HAL_UART_FIFO_SIZE);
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

    uart_port_t *p = (uart_port_t *)handle->priv;
    p->rx_head = p->rx_tail = 0;
    return HAL_OK;
}
