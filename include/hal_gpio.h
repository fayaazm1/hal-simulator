#ifndef HAL_GPIO_H
#define HAL_GPIO_H

#include "hal_common.h"
#include <stdint.h>

typedef enum {
    HAL_GPIO_MODE_INPUT  = 0,
    HAL_GPIO_MODE_OUTPUT,
    HAL_GPIO_MODE_ALT,     /* peripheral-controlled, e.g. UART TX pin */
    HAL_GPIO_MODE_ANALOG,
} HAL_GPIO_Mode_t;

typedef enum {
    HAL_GPIO_PULL_NONE = 0,
    HAL_GPIO_PULL_UP,
    HAL_GPIO_PULL_DOWN,
} HAL_GPIO_Pull_t;

typedef enum {
    HAL_GPIO_SPEED_LOW = 0,
    HAL_GPIO_SPEED_MEDIUM,
    HAL_GPIO_SPEED_HIGH,
} HAL_GPIO_Speed_t;

typedef enum {
    HAL_GPIO_PIN_RESET = 0,
    HAL_GPIO_PIN_SET   = 1,
} HAL_GPIO_PinState_t;

typedef enum {
    HAL_GPIO_IRQ_RISING  = 0x01,
    HAL_GPIO_IRQ_FALLING = 0x02,
    HAL_GPIO_IRQ_BOTH    = 0x03,
} HAL_GPIO_IRQEdge_t;

typedef void (*HAL_GPIO_IRQCallback_t)(uint32_t pin, HAL_GPIO_PinState_t state,
                                        void *user_data);

typedef struct {
    HAL_GPIO_Mode_t  mode;
    HAL_GPIO_Pull_t  pull;
    HAL_GPIO_Speed_t speed;
    uint8_t          initial_state;  /* only meaningful for OUTPUT */
} HAL_GPIO_Config_t;

typedef struct HAL_GPIO_Handle {
    uint32_t               port;
    uint32_t               pin;
    HAL_GPIO_Config_t      config;
    HAL_GPIO_IRQCallback_t irq_cb;
    void                  *cb_user_data;
    uint8_t                initialized;
    void                  *priv;
} HAL_GPIO_Handle_t;

HAL_Status_t HAL_GPIO_Init(HAL_GPIO_Handle_t *handle, uint32_t port,
                            uint32_t pin, const HAL_GPIO_Config_t *config);
HAL_Status_t HAL_GPIO_Deinit(HAL_GPIO_Handle_t *handle);

HAL_Status_t HAL_GPIO_WritePin(HAL_GPIO_Handle_t *handle, HAL_GPIO_PinState_t state);
HAL_Status_t HAL_GPIO_ReadPin(HAL_GPIO_Handle_t *handle, HAL_GPIO_PinState_t *state);
HAL_Status_t HAL_GPIO_TogglePin(HAL_GPIO_Handle_t *handle);

HAL_Status_t HAL_GPIO_EnableIRQ(HAL_GPIO_Handle_t *handle,
                                  HAL_GPIO_IRQEdge_t edge,
                                  HAL_GPIO_IRQCallback_t cb,
                                  void *user_data);
HAL_Status_t HAL_GPIO_DisableIRQ(HAL_GPIO_Handle_t *handle);

/* Test/simulation helper — triggers edge detection logic without real hardware */
HAL_Status_t HAL_GPIO_SimulateEdge(HAL_GPIO_Handle_t *handle,
                                    HAL_GPIO_PinState_t new_state);

#endif /* HAL_GPIO_H */
