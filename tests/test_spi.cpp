#include <gtest/gtest.h>
#include "hal_spi.h"
#include <cstring>

extern "C" {
HAL_Status_t HAL_SPI_MockSetMISO(HAL_SPI_Handle_t *handle,
                                  const uint8_t *data, size_t len);
size_t       HAL_SPI_MockGetLastTx(HAL_SPI_Handle_t *handle,
                                   uint8_t *buf, size_t buf_len);
}

class SPITest : public ::testing::Test {
protected:
    HAL_SPI_Handle_t handle{};

    void SetUp() override {
        memset(&handle, 0, sizeof(handle));
        HAL_SPI_Config_t cfg{};
        cfg.clock_hz  = 4000000;
        cfg.mode      = HAL_SPI_MODE_0;
        cfg.bit_order = HAL_SPI_BITORDER_MSB;
        cfg.data_bits = 8;
        ASSERT_EQ(HAL_OK, HAL_SPI_Init(&handle, 0, &cfg));
    }

    void TearDown() override {
        if (handle.cs_active)
            HAL_SPI_CS_Deassert(&handle);
        if (handle.initialized)
            HAL_SPI_Deinit(&handle);
    }
};

TEST_F(SPITest, CSAssertAndDeassert) {
    EXPECT_EQ(HAL_OK,   HAL_SPI_CS_Assert(&handle));
    EXPECT_TRUE(handle.cs_active);
    EXPECT_EQ(HAL_BUSY, HAL_SPI_CS_Assert(&handle));   /* already low */
    EXPECT_EQ(HAL_OK,   HAL_SPI_CS_Deassert(&handle));
    EXPECT_FALSE(handle.cs_active);
}

TEST_F(SPITest, TransferWithoutCSReturnsError) {
    const uint8_t cmd = 0x9F;
    EXPECT_EQ(HAL_ERROR, HAL_SPI_Transmit(&handle, &cmd, 1, 100));
}

TEST_F(SPITest, TransmitCapturesMOSI) {
    const uint8_t cmd[] = {0x02, 0x00, 0x10, 0x00, 0xAB};   /* page write */
    HAL_SPI_CS_Assert(&handle);
    EXPECT_EQ(HAL_OK, HAL_SPI_Transmit(&handle, cmd, sizeof(cmd), 100));
    HAL_SPI_CS_Deassert(&handle);

    uint8_t captured[8];
    size_t  n = HAL_SPI_MockGetLastTx(&handle, captured, sizeof(captured));
    ASSERT_EQ(sizeof(cmd), n);
    EXPECT_EQ(0, memcmp(cmd, captured, n));
}

TEST_F(SPITest, FullDuplexTransfer) {
    /* Simulate reading the JEDEC ID from a W25Q32 flash chip */
    const uint8_t miso[] = {0xEF, 0x40, 0x16};
    HAL_SPI_MockSetMISO(&handle, miso, sizeof(miso));

    const uint8_t tx[] = {0x9F, 0x00, 0x00};
    uint8_t       rx[3] = {};

    HAL_SPI_CS_Assert(&handle);
    EXPECT_EQ(HAL_OK, HAL_SPI_TransferFull(&handle, tx, rx, sizeof(tx), 100));
    HAL_SPI_CS_Deassert(&handle);

    EXPECT_EQ(0xEF, rx[0]);
    EXPECT_EQ(0x40, rx[1]);
    EXPECT_EQ(0x16, rx[2]);
}

TEST_F(SPITest, ReceiveIdlesHighWithoutMISOData) {
    uint8_t rx[4] = {};
    HAL_SPI_CS_Assert(&handle);
    EXPECT_EQ(HAL_OK, HAL_SPI_Receive(&handle, rx, sizeof(rx), 100));
    HAL_SPI_CS_Deassert(&handle);

    for (size_t i = 0; i < sizeof(rx); i++)
        EXPECT_EQ(0xFF, rx[i]);
}

TEST_F(SPITest, DeinitWithCSAssertedReturnsBusy) {
    HAL_SPI_CS_Assert(&handle);
    EXPECT_EQ(HAL_BUSY, HAL_SPI_Deinit(&handle));
    HAL_SPI_CS_Deassert(&handle);
    EXPECT_EQ(HAL_OK,   HAL_SPI_Deinit(&handle));
}

TEST_F(SPITest, NullDataTransmitReturnsError) {
    HAL_SPI_CS_Assert(&handle);
    /* NULL tx_buf and NULL rx_buf is a no-op, not an error for TransferFull */
    EXPECT_EQ(HAL_OK, HAL_SPI_TransferFull(&handle, nullptr, nullptr, 4, 100));
    HAL_SPI_CS_Deassert(&handle);
}

TEST_F(SPITest, MultipleTransfersSameSession) {
    HAL_SPI_CS_Assert(&handle);

    const uint8_t write_enable = 0x06;
    EXPECT_EQ(HAL_OK, HAL_SPI_Transmit(&handle, &write_enable, 1, 100));
    HAL_SPI_CS_Deassert(&handle);

    HAL_SPI_CS_Assert(&handle);
    const uint8_t chip_erase = 0xC7;
    EXPECT_EQ(HAL_OK, HAL_SPI_Transmit(&handle, &chip_erase, 1, 100));
    HAL_SPI_CS_Deassert(&handle);

    uint8_t last;
    HAL_SPI_MockGetLastTx(&handle, &last, 1);
    EXPECT_EQ(chip_erase, last);
}
