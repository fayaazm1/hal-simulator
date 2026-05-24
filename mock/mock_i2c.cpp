#include "hal_i2c.h"
#include <cstring>

#define I2C_REG_MAP_SIZE  256
#define I2C_MAX_SLAVES    16

struct I2CSlave {
    uint16_t addr;
    uint8_t  regs[I2C_REG_MAP_SIZE];
    uint8_t  present;
};

struct I2CBus {
    I2CSlave slaves[I2C_MAX_SLAVES];
    uint8_t  in_use;
};

static I2CBus s_bus[HAL_I2C_MAX_BUS];

static I2CSlave *find_slave(I2CBus *bus, uint16_t addr)
{
    for (int i = 0; i < I2C_MAX_SLAVES; i++) {
        if (bus->slaves[i].present && bus->slaves[i].addr == addr)
            return &bus->slaves[i];
    }
    return nullptr;
}

HAL_Status_t HAL_I2C_Init(HAL_I2C_Handle_t *handle, uint32_t bus,
                           const HAL_I2C_Config_t *config)
{
    if (!handle || !config || bus >= HAL_I2C_MAX_BUS)
        return HAL_ERROR;
    if (handle->initialized)
        return HAL_BUSY;

    I2CBus *b = &s_bus[bus];
    memset(b, 0, sizeof(*b));
    b->in_use = 1;

    handle->bus         = bus;
    handle->config      = *config;
    handle->initialized = 1;
    handle->priv        = b;
    return HAL_OK;
}

HAL_Status_t HAL_I2C_Deinit(HAL_I2C_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    I2CBus *b = (I2CBus *)handle->priv;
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

    I2CBus  *b   = (I2CBus *)handle->priv;
    I2CSlave *dev = find_slave(b, dev_addr);
    if (!dev)
        return HAL_ERROR;   /* NACK — no device at this address */

    /* Standard write: first byte is the register address */
    if (len >= 2) {
        uint8_t reg = data[0];
        size_t  n   = len - 1;
        if ((size_t)reg + n > I2C_REG_MAP_SIZE)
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

    I2CBus  *b   = (I2CBus *)handle->priv;
    I2CSlave *dev = find_slave(b, dev_addr);
    if (!dev)
        return HAL_ERROR;

    size_t n = (len < I2C_REG_MAP_SIZE) ? len : I2C_REG_MAP_SIZE;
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

    I2CBus  *b   = (I2CBus *)handle->priv;
    I2CSlave *dev = find_slave(b, dev_addr);
    if (!dev)
        return HAL_ERROR;
    if ((size_t)reg + len > I2C_REG_MAP_SIZE)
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

    I2CBus  *b   = (I2CBus *)handle->priv;
    I2CSlave *dev = find_slave(b, dev_addr);
    if (!dev)
        return HAL_ERROR;
    if ((size_t)reg + len > I2C_REG_MAP_SIZE)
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

    I2CBus *b = (I2CBus *)handle->priv;
    return find_slave(b, dev_addr) ? HAL_OK : HAL_ERROR;
}

/* ---- Test helpers ---- */

extern "C" HAL_Status_t HAL_I2C_MockAddSlave(HAL_I2C_Handle_t *handle,
                                              uint16_t addr,
                                              const uint8_t *init_regs,
                                              size_t init_len)
{
    if (!handle || !handle->initialized)
        return HAL_ERROR;

    I2CBus *b = (I2CBus *)handle->priv;
    for (int i = 0; i < I2C_MAX_SLAVES; i++) {
        if (!b->slaves[i].present) {
            b->slaves[i].addr    = addr;
            b->slaves[i].present = 1;
            memset(b->slaves[i].regs, 0, I2C_REG_MAP_SIZE);
            if (init_regs && init_len > 0) {
                size_t n = (init_len < I2C_REG_MAP_SIZE) ? init_len : I2C_REG_MAP_SIZE;
                memcpy(b->slaves[i].regs, init_regs, n);
            }
            return HAL_OK;
        }
    }
    return HAL_ERROR;   /* slave table full */
}

/* Direct register peek — bypasses the I2C protocol, useful for test assertions */
extern "C" HAL_Status_t HAL_I2C_MockPeekReg(HAL_I2C_Handle_t *handle,
                                             uint16_t dev_addr,
                                             uint8_t reg, uint8_t *val)
{
    if (!handle || !handle->initialized || !val)
        return HAL_ERROR;

    I2CBus  *b   = (I2CBus *)handle->priv;
    I2CSlave *dev = find_slave(b, dev_addr);
    if (!dev)
        return HAL_ERROR;

    *val = dev->regs[reg];
    return HAL_OK;
}
