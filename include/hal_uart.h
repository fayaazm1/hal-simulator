#ifndef HAL_UART_H
#define HAL_UART_H

#include "hal_common.h"
#include <stdint.h>
#include <stddef.h>

#define HAL_UART_MAX_DEVICES  4
#define HAL_UART_FIFO_SIZE    256

typedef enum {
    HAL_UART_BAUD_9600   = 9600,
    HAL_UART_BAUD_19200  = 19200,
    HAL_UART_BAUD_38400  = 38400,
    HAL_UART_BAUD_115200 = 115200,
} HAL_UART_Baud_t;

typedef enum {
    HAL_UART_PARITY_NONE = 0,
    HAL_UART_PARITY_EVEN,
    HAL_UART_PARITY_ODD,
} HAL_UART_Parity_t;

typedef enum {
    HAL_UART_STOPBITS_1 = 1,
    HAL_UART_STOPBITS_2 = 2,
} HAL_UART_StopBits_t;

/* Callbacks fire in ISR context on real hardware — keep them short */
typedef void (*HAL_UART_RxCallback_t)(uint8_t byte, void *user_data);
typedef void (*HAL_UART_TxDoneCallback_t)(void *user_data);

typedef struct {
    HAL_UART_Baud_t     baud;
    HAL_UART_Parity_t   parity;
    HAL_UART_StopBits_t stop_bits;
    uint8_t             data_bits;
} HAL_UART_Config_t;

typedef struct HAL_UART_Handle {
    uint32_t                  port;
    HAL_UART_Config_t         config;
    HAL_UART_RxCallback_t     rx_cb;
    HAL_UART_TxDoneCallback_t tx_done_cb;
    void                     *cb_user_data;
    uint8_t                   initialized;
    void                     *priv;
} HAL_UART_Handle_t;

HAL_Status_t HAL_UART_Init(HAL_UART_Handle_t *handle, uint32_t port,
                            const HAL_UART_Config_t *config);
HAL_Status_t HAL_UART_Deinit(HAL_UART_Handle_t *handle);

HAL_Status_t HAL_UART_Transmit(HAL_UART_Handle_t *handle,
                                const uint8_t *data, size_t len,
                                uint32_t timeout_ms);
HAL_Status_t HAL_UART_Receive(HAL_UART_Handle_t *handle,
                               uint8_t *data, size_t len,
                               size_t *received, uint32_t timeout_ms);

HAL_Status_t HAL_UART_RegisterRxCallback(HAL_UART_Handle_t *handle,
                                          HAL_UART_RxCallback_t cb,
                                          void *user_data);
HAL_Status_t HAL_UART_FlushRx(HAL_UART_Handle_t *handle);

#endif /* HAL_UART_H */
