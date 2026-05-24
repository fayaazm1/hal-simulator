/*
 * I2C HAL — reference skeleton for porting to a real target.
 *
 * On STM32: replace with HAL_I2C_Master_Transmit / HAL_I2C_Master_Receive.
 * For register helpers, implement as a transmit of [reg, data...] followed
 * by a repeated-start receive.
 */
#include "hal_i2c.h"
#include <string.h>

#define I2C_REG_MAP  256
#define I2C_SLAVES   16

typedef struct {
    uint16_t addr;
    uint8_t  regs[I2C_REG_MAP];
    uint8_t  present;
} i2c_slave_t;

typedef struct {
    i2c_slave_t slaves[I2C_SLAVES];
    uint8_t     in_use;
} i2c_bus_t;

static i2c_bus_t s_bus[HAL_I2C_MAX_BUS];

static i2c_slave_t *find_slave(i2c_bus_t *b, uint16_t addr)
{
    for (int i = 0; i < I2C_SLAVES; i++) {
        if (b->slaves[i].present && b->slaves[i].addr == addr)
            return &b->slaves[i];
    }
    return NULL;
}

HAL_Status_t HAL_I2C_Init(HAL_I2C_Handle_t *handle, uint32_t bus,
                           const HAL_I2C_Config_t *config)
{
    if (!handle || !config || bus >= HAL_I2C_MAX_BUS)
        return HAL_ERROR;
    if (handle->initialized)
        return HAL_BUSY;

    i2c_bus_t *b = &s_bus[bus];
    memset(b, 0, sizeof(*b));
    b->in_use = 1;

    handle->bus         = bus;
    handle->config      = *config;
    handle->initialized = 1;
    handle->priv        = b;

    /* On real hardware: enable I2C peripheral, configure SCL/SDA GPIO */
    return HAL_OK;
}

HAL_Status_t HAL_I2C_Deinit(HAL_I2C_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    i2c_bus_t *b = (i2c_bus_t *)handle->priv;
    b->in_use = 0;
    memset(handle, 0, sizeof(*handle));
    return HAL_OK;
}

HAL_Status_t HAL_I2C_MasterTransmit(HAL_I2C_Handle_t *handle, uint16_t dev_addr,
                                     const uint8_t *data, size_t len,
                                     uint32_t timeout_ms)
{
    HAL_UNUSED(timeout_ms);
    if (!handle || !handle->initialized || !data || len == 0)
        return HAL_ERROR;

    i2c_bus_t  *b   = (i2c_bus_t *)handle->priv;
    i2c_slave_t *dev = find_slave(b, dev_addr);
    if (!dev)
        return HAL_ERROR;

    if (len >= 2) {
        uint8_t reg = data[0];
        size_t  n   = len - 1;
        if ((size_t)reg + n > I2C_REG_MAP)
            return HAL_ERROR;
        memcpy(&dev->regs[reg], &data[1], n);
    }
    return HAL_OK;
}

HAL_Status_t HAL_I2C_MasterReceive(HAL_I2C_Handle_t *handle, uint16_t dev_addr,
                                    uint8_t *data, size_t len,
                                    uint32_t timeout_ms)
{
    HAL_UNUSED(timeout_ms);
    if (!handle || !handle->initialized || !data || len == 0)
        return HAL_ERROR;

    i2c_bus_t  *b   = (i2c_bus_t *)handle->priv;
    i2c_slave_t *dev = find_slave(b, dev_addr);
    if (!dev)
        return HAL_ERROR;

    size_t n = (len < I2C_REG_MAP) ? len : I2C_REG_MAP;
    memcpy(data, dev->regs, n);
    return HAL_OK;
}

HAL_Status_t HAL_I2C_WriteReg(HAL_I2C_Handle_t *handle, uint16_t dev_addr,
                               uint8_t reg, const uint8_t *data, size_t len,
                               uint32_t timeout_ms)
{
    HAL_UNUSED(timeout_ms);
    if (!handle || !handle->initialized || !data)
        return HAL_ERROR;

    i2c_bus_t  *b   = (i2c_bus_t *)handle->priv;
    i2c_slave_t *dev = find_slave(b, dev_addr);
    if (!dev)
        return HAL_ERROR;
    if ((size_t)reg + len > I2C_REG_MAP)
        return HAL_ERROR;

    memcpy(&dev->regs[reg], data, len);
    return HAL_OK;
}

HAL_Status_t HAL_I2C_ReadReg(HAL_I2C_Handle_t *handle, uint16_t dev_addr,
                              uint8_t reg, uint8_t *data, size_t len,
                              uint32_t timeout_ms)
{
    HAL_UNUSED(timeout_ms);
    if (!handle || !handle->initialized || !data)
        return HAL_ERROR;

    i2c_bus_t  *b   = (i2c_bus_t *)handle->priv;
    i2c_slave_t *dev = find_slave(b, dev_addr);
    if (!dev)
        return HAL_ERROR;
    if ((size_t)reg + len > I2C_REG_MAP)
        return HAL_ERROR;

    memcpy(data, &dev->regs[reg], len);
    return HAL_OK;
}

HAL_Status_t HAL_I2C_IsDeviceReady(HAL_I2C_Handle_t *handle, uint16_t dev_addr,
                                    uint32_t trials, uint32_t timeout_ms)
{
    HAL_UNUSED(trials);
    HAL_UNUSED(timeout_ms);
    if (!handle || !handle->initialized)
        return HAL_ERROR;

    i2c_bus_t *b = (i2c_bus_t *)handle->priv;
    return find_slave(b, dev_addr) ? HAL_OK : HAL_ERROR;
}
