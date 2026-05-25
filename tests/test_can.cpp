#include <gtest/gtest.h>
#include "hal_can.h"
#include <cstring>

extern "C" {
HAL_Status_t HAL_CAN_MockInjectFrame(HAL_CAN_Handle_t *handle,
                                      const HAL_CAN_Frame_t *frame);
}

static HAL_CAN_Frame_t make_frame(uint32_t id, const uint8_t *data,
                                   uint8_t dlc, uint8_t extended = 0)
{
    HAL_CAN_Frame_t f{};
    f.id       = id;
    f.dlc      = dlc;
    f.extended = extended;
    if (data && dlc)
        memcpy(f.data, data, dlc);
    return f;
}

class CANTest : public ::testing::Test {
protected:
    HAL_CAN_Handle_t handle{};

    void SetUp() override {
        memset(&handle, 0, sizeof(handle));
        HAL_CAN_Config_t cfg{};
        cfg.speed    = HAL_CAN_SPEED_500K;
        cfg.loopback = 1;
        cfg.silent   = 0;
        ASSERT_EQ(HAL_OK, HAL_CAN_Init(&handle, 0, &cfg));
        ASSERT_EQ(HAL_OK, HAL_CAN_Start(&handle));
    }

    void TearDown() override {
        if (handle.started)    HAL_CAN_Stop(&handle);
        if (handle.initialized) HAL_CAN_Deinit(&handle);
    }
};

TEST_F(CANTest, LoopbackTransmitReceive) {
    const uint8_t payload[] = {0xCA, 0xFE, 0xBA, 0xBE};
    HAL_CAN_Frame_t tx = make_frame(0x1A2, payload, 4);

    EXPECT_EQ(HAL_OK, HAL_CAN_Transmit(&handle, &tx, 100));

    HAL_CAN_Frame_t rx{};
    EXPECT_EQ(HAL_OK, HAL_CAN_Receive(&handle, &rx, 100));
    EXPECT_EQ(tx.id,  rx.id);
    EXPECT_EQ(tx.dlc, rx.dlc);
    EXPECT_EQ(0, memcmp(tx.data, rx.data, tx.dlc));
}

TEST_F(CANTest, EmptyFifoTimesOut) {
    HAL_CAN_Frame_t rx{};
    EXPECT_EQ(HAL_TIMEOUT, HAL_CAN_Receive(&handle, &rx, 0));
}

TEST_F(CANTest, TransmitBeforeStartReturnsError) {
    HAL_CAN_Stop(&handle);
    const uint8_t d = 0x01;
    HAL_CAN_Frame_t f = make_frame(0x100, &d, 1);
    EXPECT_EQ(HAL_ERROR, HAL_CAN_Transmit(&handle, &f, 100));
    HAL_CAN_Start(&handle);
}

TEST_F(CANTest, ExcessiveDLCRejected) {
    HAL_CAN_Frame_t bad{};
    bad.id  = 0x100;
    bad.dlc = 9;   /* illegal for classic CAN */
    EXPECT_EQ(HAL_ERROR, HAL_CAN_Transmit(&handle, &bad, 100));
}

TEST_F(CANTest, FilterPassesMatchingID) {
    HAL_CAN_Filter_t flt{};
    flt.id       = 0x300;
    flt.mask     = 0x7FF;   /* exact match */
    flt.extended = 0;
    ASSERT_EQ(HAL_OK, HAL_CAN_AddFilter(&handle, &flt));

    const uint8_t d   = 0xAB;
    HAL_CAN_Frame_t m = make_frame(0x300, &d, 1);
    HAL_CAN_Frame_t nm = make_frame(0x301, &d, 1);

    HAL_CAN_MockInjectFrame(&handle, &m);
    HAL_CAN_MockInjectFrame(&handle, &nm);   /* dropped by filter */

    HAL_CAN_Frame_t rx{};
    EXPECT_EQ(HAL_OK,      HAL_CAN_Receive(&handle, &rx, 0));
    EXPECT_EQ(0x300u,      rx.id);
    EXPECT_EQ(HAL_TIMEOUT, HAL_CAN_Receive(&handle, &rx, 0));
}

TEST_F(CANTest, FilterMaskAcceptsRange) {
    HAL_CAN_Filter_t flt{};
    flt.id       = 0x200;
    flt.mask     = 0x700;   /* accept 0x200–0x2FF */
    flt.extended = 0;
    ASSERT_EQ(HAL_OK, HAL_CAN_AddFilter(&handle, &flt));

    const uint8_t d = 0x01;
    HAL_CAN_Frame_t f1 = make_frame(0x200, &d, 1);
    HAL_CAN_Frame_t f2 = make_frame(0x2FF, &d, 1);
    HAL_CAN_Frame_t f3 = make_frame(0x300, &d, 1);   /* outside range */

    HAL_CAN_MockInjectFrame(&handle, &f1);
    HAL_CAN_MockInjectFrame(&handle, &f2);
    HAL_CAN_MockInjectFrame(&handle, &f3);

    HAL_CAN_Frame_t rx{};
    EXPECT_EQ(HAL_OK, HAL_CAN_Receive(&handle, &rx, 0));
    EXPECT_EQ(0x200u, rx.id);
    EXPECT_EQ(HAL_OK, HAL_CAN_Receive(&handle, &rx, 0));
    EXPECT_EQ(0x2FFu, rx.id);
    EXPECT_EQ(HAL_TIMEOUT, HAL_CAN_Receive(&handle, &rx, 0));
}

TEST_F(CANTest, RxCallbackFiredOnInject) {
    static int      fired = 0;
    static uint32_t got_id = 0;

    HAL_CAN_RegisterRxCallback(&handle,
        [](const HAL_CAN_Frame_t *f, void *) {
            fired++;
            got_id = f->id;
        }, nullptr);

    const uint8_t d = 0xFF;
    HAL_CAN_Frame_t f = make_frame(0x7FF, &d, 1);
    HAL_CAN_MockInjectFrame(&handle, &f);

    EXPECT_EQ(1,      fired);
    EXPECT_EQ(0x7FFu, got_id);
}

TEST_F(CANTest, ExtendedIDFrame) {
    HAL_CAN_Frame_t tx{};
    tx.id       = 0x1FFFFFFF;   /* max 29-bit */
    tx.extended = 1;
    tx.dlc      = 3;
    tx.data[0]  = 0x11;
    tx.data[1]  = 0x22;
    tx.data[2]  = 0x33;

    EXPECT_EQ(HAL_OK, HAL_CAN_Transmit(&handle, &tx, 100));

    HAL_CAN_Frame_t rx{};
    EXPECT_EQ(HAL_OK,       HAL_CAN_Receive(&handle, &rx, 100));
    EXPECT_EQ(tx.id,        rx.id);
    EXPECT_EQ(1,            rx.extended);
    EXPECT_EQ(0x11,         rx.data[0]);
}

TEST_F(CANTest, NullArgsReturnError) {
    EXPECT_EQ(HAL_ERROR, HAL_CAN_Transmit(&handle, nullptr, 100));
    EXPECT_EQ(HAL_ERROR, HAL_CAN_Receive(&handle, nullptr, 100));
    EXPECT_EQ(HAL_ERROR, HAL_CAN_AddFilter(&handle, nullptr));
}
