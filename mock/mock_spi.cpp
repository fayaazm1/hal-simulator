#include "hal_spi.h"
#include <algorithm>
#include <cstring>

#define SPI_BUF_SIZE  512

struct SPIBus {
    uint8_t  last_tx[SPI_BUF_SIZE];
    uint8_t  miso[SPI_BUF_SIZE];
    size_t   last_tx_len;
    size_t   miso_len;
    uint8_t  cs_active;
    uint8_t  in_use;
};

static SPIBus s_spi[4];

HAL_Status_t HAL_SPI_Init(HAL_SPI_Handle_t *handle, uint32_t bus,
                           const HAL_SPI_Config_t *config)
{
    if (!handle || !config || bus >= 4)
        return HAL_ERROR;
    if (handle->initialized)
        return HAL_BUSY;

    SPIBus *b = &s_spi[bus];
    memset(b, 0, sizeof(*b));
    b->in_use = 1;

    handle->bus         = bus;
    handle->config      = *config;
    handle->initialized = 1;
    handle->cs_active   = 0;
    handle->priv        = b;
    return HAL_OK;
}

HAL_Status_t HAL_SPI_Deinit(HAL_SPI_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    SPIBus *b = (SPIBus *)handle->priv;
    if (b->cs_active)
        return HAL_BUSY;   /* deassert CS before calling deinit */

    b->in_use = 0;
    memset(handle, 0, sizeof(*handle));
    return HAL_OK;
}

HAL_Status_t HAL_SPI_CS_Assert(HAL_SPI_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    SPIBus *b = (SPIBus *)handle->priv;
    if (b->cs_active)
        return HAL_BUSY;   /* already low — check your control flow */

    b->cs_active      = 1;
    handle->cs_active = 1;
    return HAL_OK;
}

HAL_Status_t HAL_SPI_CS_Deassert(HAL_SPI_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    SPIBus *b     = (SPIBus *)handle->priv;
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

    SPIBus *b = (SPIBus *)handle->priv;
    if (!b->cs_active)
        return HAL_ERROR;   /* forgot to assert CS */

    if (tx_buf) {
        size_t n = std::min(len, (size_t)SPI_BUF_SIZE);
        memcpy(b->last_tx, tx_buf, n);
        b->last_tx_len = n;
    }

    if (rx_buf) {
        size_t n = std::min(len, b->miso_len);
        memcpy(rx_buf, b->miso, n);
        /* SPI bus idles high when no MISO data is loaded */
        if (n < len)
            memset(rx_buf + n, 0xFF, len - n);
    }

    return HAL_OK;
}

HAL_Status_t HAL_SPI_Transmit(HAL_SPI_Handle_t *handle,
                               const uint8_t *data, size_t len,
                               uint32_t timeout_ms)
{
    return HAL_SPI_TransferFull(handle, data, nullptr, len, timeout_ms);
}

HAL_Status_t HAL_SPI_Receive(HAL_SPI_Handle_t *handle,
                              uint8_t *data, size_t len,
                              uint32_t timeout_ms)
{
    return HAL_SPI_TransferFull(handle, nullptr, data, len, timeout_ms);
}

/* ---- Test helpers ---- */

/* Load what the peripheral will clock back on MISO during the next transfer */
extern "C" HAL_Status_t HAL_SPI_MockSetMISO(HAL_SPI_Handle_t *handle,
                                             const uint8_t *data, size_t len)
{
    if (!handle || !handle->initialized || !data)
        return HAL_ERROR;

    SPIBus *b = (SPIBus *)handle->priv;
    size_t  n = std::min(len, (size_t)SPI_BUF_SIZE);
    memcpy(b->miso, data, n);
    b->miso_len = n;
    return HAL_OK;
}

/* Read back whatever was last clocked out on MOSI */
extern "C" size_t HAL_SPI_MockGetLastTx(HAL_SPI_Handle_t *handle,
                                         uint8_t *buf, size_t buf_len)
{
    if (!handle || !handle->initialized || !buf)
        return 0;

    SPIBus *b = (SPIBus *)handle->priv;
    size_t  n = std::min(b->last_tx_len, buf_len);
    memcpy(buf, b->last_tx, n);
    return n;
}
