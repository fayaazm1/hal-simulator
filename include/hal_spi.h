#ifndef HAL_SPI_H
#define HAL_SPI_H

#include "hal_common.h"
#include <stdint.h>
#include <stddef.h>

typedef enum {
    HAL_SPI_MODE_0 = 0,   /* CPOL=0, CPHA=0 — most common (flash, ADCs) */
    HAL_SPI_MODE_1,       /* CPOL=0, CPHA=1 */
    HAL_SPI_MODE_2,       /* CPOL=1, CPHA=0 */
    HAL_SPI_MODE_3,       /* CPOL=1, CPHA=1 */
} HAL_SPI_Mode_t;

typedef enum {
    HAL_SPI_BITORDER_MSB = 0,
    HAL_SPI_BITORDER_LSB,
} HAL_SPI_BitOrder_t;

typedef struct {
    uint32_t           clock_hz;
    HAL_SPI_Mode_t     mode;
    HAL_SPI_BitOrder_t bit_order;
    uint8_t            data_bits;
} HAL_SPI_Config_t;

typedef struct HAL_SPI_Handle {
    uint32_t         bus;
    HAL_SPI_Config_t config;
    uint8_t          initialized;
    uint8_t          cs_active;
    void            *priv;
} HAL_SPI_Handle_t;

HAL_Status_t HAL_SPI_Init(HAL_SPI_Handle_t *handle, uint32_t bus,
                           const HAL_SPI_Config_t *config);
HAL_Status_t HAL_SPI_Deinit(HAL_SPI_Handle_t *handle);

/* CS is caller-managed — some devices need precise CS timing around transfers */
HAL_Status_t HAL_SPI_CS_Assert(HAL_SPI_Handle_t *handle);
HAL_Status_t HAL_SPI_CS_Deassert(HAL_SPI_Handle_t *handle);

/* Full-duplex: tx_buf or rx_buf may be NULL for half-duplex use */
HAL_Status_t HAL_SPI_TransferFull(HAL_SPI_Handle_t *handle,
                                   const uint8_t *tx_buf, uint8_t *rx_buf,
                                   size_t len, uint32_t timeout_ms);

HAL_Status_t HAL_SPI_Transmit(HAL_SPI_Handle_t *handle,
                               const uint8_t *data, size_t len,
                               uint32_t timeout_ms);
HAL_Status_t HAL_SPI_Receive(HAL_SPI_Handle_t *handle,
                              uint8_t *data, size_t len,
                              uint32_t timeout_ms);

#endif /* HAL_SPI_H */
