#ifndef HAL_I2C_H
#define HAL_I2C_H

#include "hal_common.h"
#include <stdint.h>
#include <stddef.h>

#define HAL_I2C_MAX_BUS  4

typedef enum {
    HAL_I2C_SPEED_STANDARD  = 100000,
    HAL_I2C_SPEED_FAST      = 400000,
    HAL_I2C_SPEED_FAST_PLUS = 1000000,
} HAL_I2C_Speed_t;

typedef enum {
    HAL_I2C_ADDR_7BIT  = 0,
    HAL_I2C_ADDR_10BIT = 1,
} HAL_I2C_AddrMode_t;

typedef struct {
    HAL_I2C_Speed_t    speed;
    HAL_I2C_AddrMode_t addr_mode;
    uint8_t            enable_stretch;
} HAL_I2C_Config_t;

typedef struct HAL_I2C_Handle {
    uint32_t         bus;
    HAL_I2C_Config_t config;
    uint8_t          initialized;
    uint8_t          busy;
    void            *priv;
} HAL_I2C_Handle_t;

HAL_Status_t HAL_I2C_Init(HAL_I2C_Handle_t *handle, uint32_t bus,
                           const HAL_I2C_Config_t *config);
HAL_Status_t HAL_I2C_Deinit(HAL_I2C_Handle_t *handle);

/* Raw master read/write — use the register helpers for most sensors */
HAL_Status_t HAL_I2C_MasterTransmit(HAL_I2C_Handle_t *handle, uint16_t dev_addr,
                                     const uint8_t *data, size_t len,
                                     uint32_t timeout_ms);
HAL_Status_t HAL_I2C_MasterReceive(HAL_I2C_Handle_t *handle, uint16_t dev_addr,
                                    uint8_t *data, size_t len,
                                    uint32_t timeout_ms);

/* Register-based helpers — covers 95% of I2C sensor protocols */
HAL_Status_t HAL_I2C_WriteReg(HAL_I2C_Handle_t *handle, uint16_t dev_addr,
                               uint8_t reg, const uint8_t *data, size_t len,
                               uint32_t timeout_ms);
HAL_Status_t HAL_I2C_ReadReg(HAL_I2C_Handle_t *handle, uint16_t dev_addr,
                              uint8_t reg, uint8_t *data, size_t len,
                              uint32_t timeout_ms);

HAL_Status_t HAL_I2C_IsDeviceReady(HAL_I2C_Handle_t *handle, uint16_t dev_addr,
                                    uint32_t trials, uint32_t timeout_ms);

#endif /* HAL_I2C_H */
