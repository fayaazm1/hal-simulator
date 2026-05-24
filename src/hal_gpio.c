/*
 * GPIO HAL — reference skeleton for porting to a real target.
 *
 * On STM32: GPIO_InitTypeDef maps directly to HAL_GPIO_Config_t fields.
 * IRQ callbacks tie into the EXTI interrupt handler via HAL_GPIO_EXTI_Callback.
 */
#include "hal_gpio.h"
#include <string.h>

#define GPIO_PORTS  4
#define GPIO_PINS   32

typedef struct {
    HAL_GPIO_Config_t      config;
    HAL_GPIO_PinState_t    state;
    HAL_GPIO_IRQEdge_t     irq_edge;
    HAL_GPIO_IRQCallback_t irq_cb;
    void                  *cb_data;
    uint8_t                irq_enabled;
    uint8_t                initialized;
} pin_state_t;

static pin_state_t s_pins[GPIO_PORTS][GPIO_PINS];

static pin_state_t *get_pin(uint32_t port, uint32_t pin)
{
    if (port >= GPIO_PORTS || pin >= GPIO_PINS)
        return NULL;
    return &s_pins[port][pin];
}

HAL_Status_t HAL_GPIO_Init(HAL_GPIO_Handle_t *handle, uint32_t port,
                            uint32_t pin, const HAL_GPIO_Config_t *config)
{
    if (!handle || !config)
        return HAL_ERROR;

    pin_state_t *ps = get_pin(port, pin);
    if (!ps)
        return HAL_ERROR;

    memset(ps, 0, sizeof(*ps));
    ps->config      = *config;
    ps->initialized = 1;

    if (config->mode == HAL_GPIO_MODE_OUTPUT)
        ps->state = config->initial_state ? HAL_GPIO_PIN_SET : HAL_GPIO_PIN_RESET;

    handle->port        = port;
    handle->pin         = pin;
    handle->config      = *config;
    handle->initialized = 1;
    handle->priv        = ps;

    /* On real hardware: configure GPIO_InitTypeDef and call HAL_GPIO_Init */
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_Deinit(HAL_GPIO_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    pin_state_t *ps = (pin_state_t *)handle->priv;
    ps->initialized = 0;
    memset(handle, 0, sizeof(*handle));
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_WritePin(HAL_GPIO_Handle_t *handle, HAL_GPIO_PinState_t state)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;
    if (handle->config.mode != HAL_GPIO_MODE_OUTPUT)
        return HAL_ERROR;

    pin_state_t *ps = (pin_state_t *)handle->priv;
    ps->state       = state;

    /* On real hardware: HAL_GPIO_WritePin(GPIOx, pin, state) */
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_ReadPin(HAL_GPIO_Handle_t *handle, HAL_GPIO_PinState_t *state)
{
    if (!handle || !state)
        return HAL_ERROR;
    if (!handle->initialized)
        return HAL_ERROR;

    pin_state_t *ps = (pin_state_t *)handle->priv;
    *state          = ps->state;
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_TogglePin(HAL_GPIO_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;
    if (handle->config.mode != HAL_GPIO_MODE_OUTPUT)
        return HAL_ERROR;

    pin_state_t *ps = (pin_state_t *)handle->priv;
    ps->state = (ps->state == HAL_GPIO_PIN_SET) ? HAL_GPIO_PIN_RESET
                                                 : HAL_GPIO_PIN_SET;
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_EnableIRQ(HAL_GPIO_Handle_t *handle,
                                  HAL_GPIO_IRQEdge_t edge,
                                  HAL_GPIO_IRQCallback_t cb,
                                  void *user_data)
{
    if (!handle || !cb)
        return HAL_ERROR;
    if (!handle->initialized)
        return HAL_ERROR;
    if (handle->config.mode != HAL_GPIO_MODE_INPUT)
        return HAL_ERROR;

    pin_state_t *ps      = (pin_state_t *)handle->priv;
    ps->irq_edge         = edge;
    ps->irq_cb           = cb;
    ps->cb_data          = user_data;
    ps->irq_enabled      = 1;
    handle->irq_cb       = cb;
    handle->cb_user_data = user_data;

    /* On real hardware: configure EXTI line, NVIC priority, and unmask */
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_DisableIRQ(HAL_GPIO_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    pin_state_t *ps = (pin_state_t *)handle->priv;
    ps->irq_enabled = 0;
    ps->irq_cb      = NULL;

    /* On real hardware: mask EXTI line, HAL_NVIC_DisableIRQ */
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_SimulateEdge(HAL_GPIO_Handle_t *handle,
                                    HAL_GPIO_PinState_t new_state)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    pin_state_t        *ps        = (pin_state_t *)handle->priv;
    HAL_GPIO_PinState_t old_state = ps->state;
    ps->state                     = new_state;

    if (!ps->irq_enabled || !ps->irq_cb)
        return HAL_OK;

    int rising  = (old_state == HAL_GPIO_PIN_RESET && new_state == HAL_GPIO_PIN_SET);
    int falling = (old_state == HAL_GPIO_PIN_SET   && new_state == HAL_GPIO_PIN_RESET);

    if ((rising  && (ps->irq_edge & HAL_GPIO_IRQ_RISING))  ||
        (falling && (ps->irq_edge & HAL_GPIO_IRQ_FALLING))) {
        ps->irq_cb(handle->pin, new_state, ps->cb_data);
    }

    return HAL_OK;
}
