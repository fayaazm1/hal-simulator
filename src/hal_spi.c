/*
 * SPI HAL — reference skeleton for porting to a real target.
 *
 * On STM32: HAL_SPI_TransmitReceive handles full-duplex in one call.
 * CS is GPIO-controlled because hardware NSS management is often too
 * inflexible for multi-byte transactions.
 */
#include "hal_spi.h"
#include <string.h>
#include <algorithm>

#define SPI_BUF  512

typedef struct {
    uint8_t last_tx[SPI_BUF];
    uint8_t miso[SPI_BUF];
    size_t  last_tx_len;
    size_t  miso_len;
    uint8_t cs_active;
    uint8_t in_use;
} spi_bus_t;

static spi_bus_t s_spi[4];

HAL_Status_t HAL_SPI_Init(HAL_SPI_Handle_t *handle, uint32_t bus,
                           const HAL_SPI_Config_t *config)
{
    if (!handle || !config || bus >= 4)
        return HAL_ERROR;
    if (handle->initialized)
        return HAL_BUSY;

    spi_bus_t *b = &s_spi[bus];
    memset(b, 0, sizeof(*b));
    b->in_use = 1;

    handle->bus         = bus;
    handle->config      = *config;
    handle->initialized = 1;
    handle->cs_active   = 0;
    handle->priv        = b;

    /* On real hardware: configure SPI CR1/CR2, enable peripheral clock */
    return HAL_OK;
}

HAL_Status_t HAL_SPI_Deinit(HAL_SPI_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    spi_bus_t *b = (spi_bus_t *)handle->priv;
    if (b->cs_active)
        return HAL_BUSY;

    b->in_use = 0;
    memset(handle, 0, sizeof(*handle));
    return HAL_OK;
}

HAL_Status_t HAL_SPI_CS_Assert(HAL_SPI_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    spi_bus_t *b = (spi_bus_t *)handle->priv;
    if (b->cs_active)
        return HAL_BUSY;

    /* On real hardware: GPIO_WritePin(CS_GPIO, CS_PIN, GPIO_PIN_RESET) */
    b->cs_active      = 1;
    handle->cs_active = 1;
    return HAL_OK;
}

HAL_Status_t HAL_SPI_CS_Deassert(HAL_SPI_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    spi_bus_t *b  = (spi_bus_t *)handle->priv;
    b->cs_active      = 0;
    handle->cs_active = 0;
    return HAL_OK;
}

HAL_Status_t HAL_SPI_TransferFull(HAL_SPI_Handle_t *handle,
                                   const uint8_t *tx_buf, uint8_t *rx_buf,
                                   size_t len, uint32_t timeout_ms)
{
    HAL_UNUSED(timeout_ms);
    if (!handle || !handle->initialized)
        return HAL_ERROR;

    spi_bus_t *b = (spi_bus_t *)handle->priv;
    if (!b->cs_active)
        return HAL_ERROR;

    if (tx_buf) {
        size_t n = len < SPI_BUF ? len : SPI_BUF;
        memcpy(b->last_tx, tx_buf, n);
        b->last_tx_len = n;
    }

    if (rx_buf) {
        size_t n = len < b->miso_len ? len : b->miso_len;
        memcpy(rx_buf, b->miso, n);
        if (n < len)
            memset(rx_buf + n, 0xFF, len - n);
    }

    return HAL_OK;
}

HAL_Status_t HAL_SPI_Transmit(HAL_SPI_Handle_t *handle,
                               const uint8_t *data, size_t len,
                               uint32_t timeout_ms)
{
    return HAL_SPI_TransferFull(handle, data, NULL, len, timeout_ms);
}

HAL_Status_t HAL_SPI_Receive(HAL_SPI_Handle_t *handle,
                              uint8_t *data, size_t len,
                              uint32_t timeout_ms)
{
    return HAL_SPI_TransferFull(handle, NULL, data, len, timeout_ms);
}
