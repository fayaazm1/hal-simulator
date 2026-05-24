#include "hal_gpio.h"
#include <cstring>

#define GPIO_MAX_PORTS  4
#define GPIO_MAX_PINS   32

struct PinState {
    HAL_GPIO_Config_t      config;
    HAL_GPIO_PinState_t    state;
    HAL_GPIO_IRQEdge_t     irq_edge;
    HAL_GPIO_IRQCallback_t irq_cb;
    void                  *cb_data;
    uint8_t                irq_enabled;
    uint8_t                initialized;
};

static PinState s_pins[GPIO_MAX_PORTS][GPIO_MAX_PINS];

static PinState *get_pin(uint32_t port, uint32_t pin)
{
    if (port >= GPIO_MAX_PORTS || pin >= GPIO_MAX_PINS)
        return nullptr;
    return &s_pins[port][pin];
}

HAL_Status_t HAL_GPIO_Init(HAL_GPIO_Handle_t *handle, uint32_t port,
                            uint32_t pin, const HAL_GPIO_Config_t *config)
{
    if (!handle || !config)
        return HAL_ERROR;

    PinState *ps = get_pin(port, pin);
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
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_Deinit(HAL_GPIO_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    PinState *ps    = (PinState *)handle->priv;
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

    PinState *ps = (PinState *)handle->priv;
    ps->state    = state;
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_ReadPin(HAL_GPIO_Handle_t *handle, HAL_GPIO_PinState_t *state)
{
    if (!handle || !state)
        return HAL_ERROR;
    if (!handle->initialized)
        return HAL_ERROR;

    PinState *ps = (PinState *)handle->priv;
    *state       = ps->state;
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_TogglePin(HAL_GPIO_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;
    if (handle->config.mode != HAL_GPIO_MODE_OUTPUT)
        return HAL_ERROR;

    PinState *ps = (PinState *)handle->priv;
    ps->state    = (ps->state == HAL_GPIO_PIN_SET) ? HAL_GPIO_PIN_RESET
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

    PinState *ps         = (PinState *)handle->priv;
    ps->irq_edge         = edge;
    ps->irq_cb           = cb;
    ps->cb_data          = user_data;
    ps->irq_enabled      = 1;
    handle->irq_cb       = cb;
    handle->cb_user_data = user_data;
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_DisableIRQ(HAL_GPIO_Handle_t *handle)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    PinState *ps    = (PinState *)handle->priv;
    ps->irq_enabled = 0;
    ps->irq_cb      = nullptr;
    return HAL_OK;
}

HAL_Status_t HAL_GPIO_SimulateEdge(HAL_GPIO_Handle_t *handle,
                                    HAL_GPIO_PinState_t new_state)
{
    HAL_CHECK_HANDLE(handle);
    if (!handle->initialized)
        return HAL_ERROR;

    PinState           *ps        = (PinState *)handle->priv;
    HAL_GPIO_PinState_t old_state = ps->state;
    ps->state                     = new_state;

    if (!ps->irq_enabled || !ps->irq_cb)
        return HAL_OK;

    bool rising  = (old_state == HAL_GPIO_PIN_RESET && new_state == HAL_GPIO_PIN_SET);
    bool falling = (old_state == HAL_GPIO_PIN_SET   && new_state == HAL_GPIO_PIN_RESET);

    if ((rising  && (ps->irq_edge & HAL_GPIO_IRQ_RISING))  ||
        (falling && (ps->irq_edge & HAL_GPIO_IRQ_FALLING))) {
        ps->irq_cb(handle->pin, new_state, ps->cb_data);
    }

    return HAL_OK;
}
