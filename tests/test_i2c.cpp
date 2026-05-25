#include <gtest/gtest.h>
#include "hal_i2c.h"
#include <cstring>

extern "C" {
HAL_Status_t HAL_I2C_MockAddSlave(HAL_I2C_Handle_t *handle, uint16_t addr,
                                   const uint8_t *init_regs, size_t init_len);
HAL_Status_t HAL_I2C_MockPeekReg(HAL_I2C_Handle_t *handle, uint16_t dev_addr,
                                  uint8_t reg, uint8_t *val);
}

/* BME280 sits at 0x76 when SDO is tied low */
static constexpr uint16_t kBME280Addr = 0x76;
static constexpr uint8_t  kBME280ChipID = 0x60;

class I2CTest : public ::testing::Test {
protected:
    HAL_I2C_Handle_t handle{};

    void SetUp() override {
        memset(&handle, 0, sizeof(handle));

        HAL_I2C_Config_t cfg{};
        cfg.speed          = HAL_I2C_SPEED_FAST;
        cfg.addr_mode      = HAL_I2C_ADDR_7BIT;
        cfg.enable_stretch = 0;
        ASSERT_EQ(HAL_OK, HAL_I2C_Init(&handle, 0, &cfg));

        /* Pre-populate a register map that looks like a real BME280 */
        uint8_t regs[256] = {};
        regs[0xD0] = kBME280ChipID;
        ASSERT_EQ(HAL_OK, HAL_I2C_MockAddSlave(&handle, kBME280Addr,
                                                regs, sizeof(regs)));
    }

    void TearDown() override {
        if (handle.initialized)
            HAL_I2C_Deinit(&handle);
    }
};

TEST_F(I2CTest, DevicePresent) {
    EXPECT_EQ(HAL_OK, HAL_I2C_IsDeviceReady(&handle, kBME280Addr, 3, 100));
}

TEST_F(I2CTest, AbsentDeviceReturnsError) {
    EXPECT_EQ(HAL_ERROR, HAL_I2C_IsDeviceReady(&handle, 0x10, 1, 10));
}

TEST_F(I2CTest, ReadChipID) {
    uint8_t id = 0;
    EXPECT_EQ(HAL_OK, HAL_I2C_ReadReg(&handle, kBME280Addr, 0xD0, &id, 1, 100));
    EXPECT_EQ(kBME280ChipID, id);
}

TEST_F(I2CTest, WriteAndReadBackSingleRegister) {
    const uint8_t val = 0xB6;   /* BME280 soft-reset value */
    EXPECT_EQ(HAL_OK, HAL_I2C_WriteReg(&handle, kBME280Addr, 0xE0, &val, 1, 100));

    uint8_t readback = 0;
    EXPECT_EQ(HAL_OK, HAL_I2C_ReadReg(&handle, kBME280Addr, 0xE0, &readback, 1, 100));
    EXPECT_EQ(val, readback);
}

TEST_F(I2CTest, WriteMultipleContiguousRegisters) {
    const uint8_t data[] = {0x27, 0xA0, 0x00};   /* osrs + mode config bytes */
    EXPECT_EQ(HAL_OK, HAL_I2C_WriteReg(&handle, kBME280Addr, 0x74, data, 3, 100));

    uint8_t out[3] = {};
    EXPECT_EQ(HAL_OK, HAL_I2C_ReadReg(&handle, kBME280Addr, 0x74, out, 3, 100));
    EXPECT_EQ(0, memcmp(data, out, 3));
}

TEST_F(I2CTest, ReadFromMissingDeviceReturnsError) {
    uint8_t buf;
    EXPECT_EQ(HAL_ERROR, HAL_I2C_ReadReg(&handle, 0x7F, 0x00, &buf, 1, 100));
}

TEST_F(I2CTest, MasterTransmitWritesRegisters) {
    /* Raw protocol: [reg_addr, data0, data1, ...] */
    const uint8_t pkt[] = {0x74, 0x57, 0xA0};
    EXPECT_EQ(HAL_OK, HAL_I2C_MasterTransmit(&handle, kBME280Addr,
                                               pkt, sizeof(pkt), 100));

    uint8_t v0 = 0, v1 = 0;
    HAL_I2C_MockPeekReg(&handle, kBME280Addr, 0x74, &v0);
    HAL_I2C_MockPeekReg(&handle, kBME280Addr, 0x75, &v1);
    EXPECT_EQ(0x57, v0);
    EXPECT_EQ(0xA0, v1);
}

TEST_F(I2CTest, BoundaryRegisterAccess) {
    uint8_t val = 0xAA;
    /* Last valid register */
    EXPECT_EQ(HAL_OK,    HAL_I2C_WriteReg(&handle, kBME280Addr, 0xFF, &val, 1, 100));
    /* One byte past the end */
    EXPECT_EQ(HAL_ERROR, HAL_I2C_WriteReg(&handle, kBME280Addr, 0xFF, &val, 2, 100));
}

TEST_F(I2CTest, NullArgsReturnError) {
    EXPECT_EQ(HAL_ERROR, HAL_I2C_WriteReg(&handle, kBME280Addr, 0x00, nullptr, 1, 0));
    EXPECT_EQ(HAL_ERROR, HAL_I2C_ReadReg(&handle, kBME280Addr, 0x00, nullptr, 1, 0));
    EXPECT_EQ(HAL_ERROR, HAL_I2C_Init(nullptr, 0, nullptr));
}

TEST_F(I2CTest, DeinitPreventsSubsequentCalls) {
    EXPECT_EQ(HAL_OK, HAL_I2C_Deinit(&handle));
    uint8_t buf;
    EXPECT_EQ(HAL_ERROR, HAL_I2C_ReadReg(&handle, kBME280Addr, 0x00, &buf, 1, 0));
}
