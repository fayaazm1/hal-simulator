#include <gtest/gtest.h>
#include "hal_uart.h"
#include <cstring>

extern "C" {
HAL_Status_t HAL_UART_MockInjectRx(HAL_UART_Handle_t *handle,
                                    const uint8_t *data, size_t len);
uint16_t     HAL_UART_MockGetTxData(HAL_UART_Handle_t *handle,
                                    uint8_t *buf, size_t buf_len);
}

class UARTTest : public ::testing::Test {
protected:
    HAL_UART_Handle_t handle{};
    HAL_UART_Config_t config{};

    void SetUp() override {
        memset(&handle, 0, sizeof(handle));
        config.baud      = HAL_UART_BAUD_115200;
        config.parity    = HAL_UART_PARITY_NONE;
        config.stop_bits = HAL_UART_STOPBITS_1;
        config.data_bits = 8;
        ASSERT_EQ(HAL_OK, HAL_UART_Init(&handle, 0, &config));
    }

    void TearDown() override {
        if (handle.initialized)
            HAL_UART_Deinit(&handle);
    }
};

TEST_F(UARTTest, InitSetsHandleFields) {
    EXPECT_TRUE(handle.initialized);
    EXPECT_EQ(0u, handle.port);
    EXPECT_EQ(HAL_UART_BAUD_115200, handle.config.baud);
    EXPECT_NE(nullptr, handle.priv);
}

TEST_F(UARTTest, DoubleInitReturnsBusy) {
    EXPECT_EQ(HAL_BUSY, HAL_UART_Init(&handle, 0, &config));
}

TEST_F(UARTTest, NullHandleReturnsError) {
    EXPECT_EQ(HAL_ERROR, HAL_UART_Init(nullptr, 0, &config));
    EXPECT_EQ(HAL_ERROR, HAL_UART_Deinit(nullptr));
    EXPECT_EQ(HAL_ERROR, HAL_UART_FlushRx(nullptr));
}

TEST_F(UARTTest, TransmitCapturesData) {
    const uint8_t payload[] = {0xDE, 0xAD, 0xBE, 0xEF};
    EXPECT_EQ(HAL_OK, HAL_UART_Transmit(&handle, payload, sizeof(payload), 100));

    uint8_t  readback[8];
    uint16_t n = HAL_UART_MockGetTxData(&handle, readback, sizeof(readback));
    ASSERT_EQ(sizeof(payload), (size_t)n);
    EXPECT_EQ(0, memcmp(payload, readback, n));
}

TEST_F(UARTTest, TransmitNullDataReturnsError) {
    EXPECT_EQ(HAL_ERROR, HAL_UART_Transmit(&handle, nullptr, 4, 100));
}

TEST_F(UARTTest, TxDoneCallbackFires) {
    bool fired = false;
    handle.tx_done_cb  = [](void *ud) { *(bool *)ud = true; };
    handle.cb_user_data = &fired;

    const uint8_t b = 0xAA;
    HAL_UART_Transmit(&handle, &b, 1, 100);
    EXPECT_TRUE(fired);
}

TEST_F(UARTTest, InjectAndReceive) {
    const uint8_t inject[] = {0x01, 0x02, 0x03};
    ASSERT_EQ(HAL_OK, HAL_UART_MockInjectRx(&handle, inject, sizeof(inject)));

    uint8_t buf[8];
    size_t  got = 0;
    EXPECT_EQ(HAL_OK, HAL_UART_Receive(&handle, buf, sizeof(buf), &got, 100));
    ASSERT_EQ(sizeof(inject), got);
    EXPECT_EQ(0, memcmp(inject, buf, got));
}

TEST_F(UARTTest, ReceiveOnEmptyFifoTimesOut) {
    uint8_t buf[4];
    size_t  got = 0;
    EXPECT_EQ(HAL_TIMEOUT, HAL_UART_Receive(&handle, buf, sizeof(buf), &got, 0));
    EXPECT_EQ(0u, got);
}

TEST_F(UARTTest, RxCallbackFiresOnInject) {
    static uint8_t s_last = 0;
    static int     s_cnt  = 0;
    s_last = 0;
    s_cnt  = 0;

    HAL_UART_RegisterRxCallback(&handle,
        [](uint8_t b, void *) { s_last = b; s_cnt++; }, nullptr);

    const uint8_t byte = 0x5A;
    HAL_UART_MockInjectRx(&handle, &byte, 1);

    EXPECT_EQ(1,    s_cnt);
    EXPECT_EQ(0x5A, s_last);
}

TEST_F(UARTTest, FlushClearsBuffer) {
    const uint8_t data[] = {1, 2, 3, 4};
    HAL_UART_MockInjectRx(&handle, data, sizeof(data));

    EXPECT_EQ(HAL_OK, HAL_UART_FlushRx(&handle));

    uint8_t buf[8];
    size_t  got = 0;
    EXPECT_EQ(HAL_TIMEOUT, HAL_UART_Receive(&handle, buf, sizeof(buf), &got, 0));
    EXPECT_EQ(0u, got);
}

TEST_F(UARTTest, DeinitClearsHandle) {
    EXPECT_EQ(HAL_OK, HAL_UART_Deinit(&handle));
    EXPECT_FALSE(handle.initialized);
    EXPECT_EQ(nullptr, handle.priv);
}

TEST_F(UARTTest, PartialReceive) {
    const uint8_t data[] = {0x10, 0x20, 0x30, 0x40, 0x50};
    HAL_UART_MockInjectRx(&handle, data, sizeof(data));

    uint8_t buf[3];
    size_t  got = 0;
    EXPECT_EQ(HAL_OK, HAL_UART_Receive(&handle, buf, sizeof(buf), &got, 0));
    EXPECT_EQ(3u, got);
    EXPECT_EQ(0x10, buf[0]);
    EXPECT_EQ(0x30, buf[2]);

    /* remaining two bytes still in FIFO */
    EXPECT_EQ(HAL_OK, HAL_UART_Receive(&handle, buf, sizeof(buf), &got, 0));
    EXPECT_EQ(2u, got);
    EXPECT_EQ(0x40, buf[0]);
}
