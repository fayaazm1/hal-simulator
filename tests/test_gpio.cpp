#include <gtest/gtest.h>
#include "hal_gpio.h"

class GPIOOutputTest : public ::testing::Test {
protected:
    HAL_GPIO_Handle_t handle{};

    void SetUp() override {
        HAL_GPIO_Config_t cfg{};
        cfg.mode          = HAL_GPIO_MODE_OUTPUT;
        cfg.pull          = HAL_GPIO_PULL_NONE;
        cfg.speed         = HAL_GPIO_SPEED_HIGH;
        cfg.initial_state = 0;
        ASSERT_EQ(HAL_OK, HAL_GPIO_Init(&handle, 0, 13, &cfg));
    }

    void TearDown() override {
        if (handle.initialized)
            HAL_GPIO_Deinit(&handle);
    }
};

class GPIOInputTest : public ::testing::Test {
protected:
    HAL_GPIO_Handle_t handle{};

    void SetUp() override {
        HAL_GPIO_Config_t cfg{};
        cfg.mode  = HAL_GPIO_MODE_INPUT;
        cfg.pull  = HAL_GPIO_PULL_UP;
        ASSERT_EQ(HAL_OK, HAL_GPIO_Init(&handle, 0, 7, &cfg));
    }

    void TearDown() override {
        if (handle.initialized)
            HAL_GPIO_Deinit(&handle);
    }
};

/* ---- Output tests ---- */

TEST_F(GPIOOutputTest, InitialStateIsLow) {
    HAL_GPIO_PinState_t state;
    EXPECT_EQ(HAL_OK, HAL_GPIO_ReadPin(&handle, &state));
    EXPECT_EQ(HAL_GPIO_PIN_RESET, state);
}

TEST_F(GPIOOutputTest, InitialStateHigh) {
    HAL_GPIO_Deinit(&handle);
    HAL_GPIO_Config_t cfg{};
    cfg.mode          = HAL_GPIO_MODE_OUTPUT;
    cfg.initial_state = 1;
    ASSERT_EQ(HAL_OK, HAL_GPIO_Init(&handle, 0, 13, &cfg));

    HAL_GPIO_PinState_t state;
    HAL_GPIO_ReadPin(&handle, &state);
    EXPECT_EQ(HAL_GPIO_PIN_SET, state);
}

TEST_F(GPIOOutputTest, WriteAndReadBack) {
    EXPECT_EQ(HAL_OK, HAL_GPIO_WritePin(&handle, HAL_GPIO_PIN_SET));
    HAL_GPIO_PinState_t state;
    EXPECT_EQ(HAL_OK, HAL_GPIO_ReadPin(&handle, &state));
    EXPECT_EQ(HAL_GPIO_PIN_SET, state);
}

TEST_F(GPIOOutputTest, ToggleFlipsState) {
    HAL_GPIO_PinState_t state;

    HAL_GPIO_TogglePin(&handle);
    HAL_GPIO_ReadPin(&handle, &state);
    EXPECT_EQ(HAL_GPIO_PIN_SET, state);

    HAL_GPIO_TogglePin(&handle);
    HAL_GPIO_ReadPin(&handle, &state);
    EXPECT_EQ(HAL_GPIO_PIN_RESET, state);
}

TEST_F(GPIOOutputTest, WriteToInputConfigReturnsError) {
    /* Reconfigure as input and try to write */
    HAL_GPIO_Deinit(&handle);
    HAL_GPIO_Config_t cfg{};
    cfg.mode = HAL_GPIO_MODE_INPUT;
    HAL_GPIO_Init(&handle, 0, 13, &cfg);
    EXPECT_EQ(HAL_ERROR, HAL_GPIO_WritePin(&handle, HAL_GPIO_PIN_SET));
}

TEST_F(GPIOOutputTest, ToggleInputConfigReturnsError) {
    HAL_GPIO_Deinit(&handle);
    HAL_GPIO_Config_t cfg{};
    cfg.mode = HAL_GPIO_MODE_INPUT;
    HAL_GPIO_Init(&handle, 0, 13, &cfg);
    EXPECT_EQ(HAL_ERROR, HAL_GPIO_TogglePin(&handle));
}

TEST_F(GPIOOutputTest, NullHandleReturnsError) {
    EXPECT_EQ(HAL_ERROR, HAL_GPIO_WritePin(nullptr, HAL_GPIO_PIN_SET));
    EXPECT_EQ(HAL_ERROR, HAL_GPIO_ReadPin(nullptr, nullptr));
    EXPECT_EQ(HAL_ERROR, HAL_GPIO_TogglePin(nullptr));
    EXPECT_EQ(HAL_ERROR, HAL_GPIO_Deinit(nullptr));
}

/* ---- Input / IRQ tests ---- */

TEST_F(GPIOInputTest, IRQRisingEdgeOnly) {
    static int count = 0;
    count = 0;

    HAL_GPIO_EnableIRQ(&handle, HAL_GPIO_IRQ_RISING,
        [](uint32_t, HAL_GPIO_PinState_t, void *) { count++; }, nullptr);

    HAL_GPIO_SimulateEdge(&handle, HAL_GPIO_PIN_SET);   /* rising */
    EXPECT_EQ(1, count);

    HAL_GPIO_SimulateEdge(&handle, HAL_GPIO_PIN_RESET);  /* falling — should NOT fire */
    EXPECT_EQ(1, count);
}

TEST_F(GPIOInputTest, IRQFallingEdgeOnly) {
    static int count = 0;
    count = 0;

    HAL_GPIO_SimulateEdge(&handle, HAL_GPIO_PIN_SET);   /* get to HIGH first */

    HAL_GPIO_EnableIRQ(&handle, HAL_GPIO_IRQ_FALLING,
        [](uint32_t, HAL_GPIO_PinState_t, void *) { count++; }, nullptr);

    HAL_GPIO_SimulateEdge(&handle, HAL_GPIO_PIN_RESET);  /* falling */
    EXPECT_EQ(1, count);

    HAL_GPIO_SimulateEdge(&handle, HAL_GPIO_PIN_SET);   /* rising — should NOT fire */
    EXPECT_EQ(1, count);
}

TEST_F(GPIOInputTest, IRQBothEdges) {
    static int count = 0;
    count = 0;

    HAL_GPIO_EnableIRQ(&handle, HAL_GPIO_IRQ_BOTH,
        [](uint32_t, HAL_GPIO_PinState_t, void *) { count++; }, nullptr);

    HAL_GPIO_SimulateEdge(&handle, HAL_GPIO_PIN_SET);
    HAL_GPIO_SimulateEdge(&handle, HAL_GPIO_PIN_RESET);
    HAL_GPIO_SimulateEdge(&handle, HAL_GPIO_PIN_SET);
    EXPECT_EQ(3, count);
}

TEST_F(GPIOInputTest, CallbackReceivesPinAndState) {
    static uint32_t           last_pin   = 0;
    static HAL_GPIO_PinState_t last_state = HAL_GPIO_PIN_RESET;

    HAL_GPIO_EnableIRQ(&handle, HAL_GPIO_IRQ_RISING,
        [](uint32_t pin, HAL_GPIO_PinState_t st, void *) {
            last_pin   = pin;
            last_state = st;
        }, nullptr);

    HAL_GPIO_SimulateEdge(&handle, HAL_GPIO_PIN_SET);
    EXPECT_EQ(7u,              last_pin);
    EXPECT_EQ(HAL_GPIO_PIN_SET, last_state);
}

TEST_F(GPIOInputTest, DisableIRQStopsFiring) {
    static int count = 0;
    count = 0;

    HAL_GPIO_EnableIRQ(&handle, HAL_GPIO_IRQ_BOTH,
        [](uint32_t, HAL_GPIO_PinState_t, void *) { count++; }, nullptr);

    HAL_GPIO_DisableIRQ(&handle);
    HAL_GPIO_SimulateEdge(&handle, HAL_GPIO_PIN_SET);
    EXPECT_EQ(0, count);
}

TEST_F(GPIOInputTest, IRQOnOutputPinReturnsError) {
    HAL_GPIO_Handle_t out{};
    HAL_GPIO_Config_t cfg{};
    cfg.mode = HAL_GPIO_MODE_OUTPUT;
    HAL_GPIO_Init(&out, 1, 0, &cfg);

    EXPECT_EQ(HAL_ERROR, HAL_GPIO_EnableIRQ(&out, HAL_GPIO_IRQ_RISING,
        [](uint32_t, HAL_GPIO_PinState_t, void *) {}, nullptr));

    HAL_GPIO_Deinit(&out);
}
