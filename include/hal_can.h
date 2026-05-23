#ifndef HAL_CAN_H
#define HAL_CAN_H

#include "hal_common.h"
#include <stdint.h>
#include <stddef.h>

#define HAL_CAN_MAX_DLC       8    /* classic CAN payload limit */
#define HAL_CAN_STD_ID_MASK   0x7FFU
#define HAL_CAN_EXT_ID_MASK   0x1FFFFFFFU
#define HAL_CAN_RX_FIFO_SIZE  32
#define HAL_CAN_MAX_FILTERS   8

typedef enum {
    HAL_CAN_SPEED_125K = 125000,
    HAL_CAN_SPEED_250K = 250000,
    HAL_CAN_SPEED_500K = 500000,
    HAL_CAN_SPEED_1M   = 1000000,
} HAL_CAN_Speed_t;

typedef struct {
    uint32_t id;
    uint8_t  extended;   /* 1 = 29-bit extended ID */
    uint8_t  rtr;        /* remote transmission request */
    uint8_t  dlc;
    uint8_t  data[HAL_CAN_MAX_DLC];
} HAL_CAN_Frame_t;

/* Set mask=0 to accept all IDs from a given address — useful for broadcast */
typedef struct {
    uint32_t id;
    uint32_t mask;
    uint8_t  extended;
} HAL_CAN_Filter_t;

typedef void (*HAL_CAN_RxCallback_t)(const HAL_CAN_Frame_t *frame, void *user_data);
typedef void (*HAL_CAN_ErrorCallback_t)(uint32_t error_flags, void *user_data);

typedef struct {
    HAL_CAN_Speed_t speed;
    uint8_t         loopback;   /* routes TX back into RX — great for unit tests */
    uint8_t         silent;     /* listen-only, no ACK transmitted */
} HAL_CAN_Config_t;

typedef struct HAL_CAN_Handle {
    uint32_t                bus;
    HAL_CAN_Config_t        config;
    HAL_CAN_RxCallback_t    rx_cb;
    HAL_CAN_ErrorCallback_t err_cb;
    void                   *cb_user_data;
    uint8_t                 initialized;
    uint8_t                 started;
    void                   *priv;
} HAL_CAN_Handle_t;

HAL_Status_t HAL_CAN_Init(HAL_CAN_Handle_t *handle, uint32_t bus,
                           const HAL_CAN_Config_t *config);
HAL_Status_t HAL_CAN_Deinit(HAL_CAN_Handle_t *handle);
HAL_Status_t HAL_CAN_Start(HAL_CAN_Handle_t *handle);
HAL_Status_t HAL_CAN_Stop(HAL_CAN_Handle_t *handle);

HAL_Status_t HAL_CAN_Transmit(HAL_CAN_Handle_t *handle,
                               const HAL_CAN_Frame_t *frame,
                               uint32_t timeout_ms);
HAL_Status_t HAL_CAN_Receive(HAL_CAN_Handle_t *handle,
                              HAL_CAN_Frame_t *frame,
                              uint32_t timeout_ms);

HAL_Status_t HAL_CAN_AddFilter(HAL_CAN_Handle_t *handle,
                                const HAL_CAN_Filter_t *filter);
HAL_Status_t HAL_CAN_RegisterRxCallback(HAL_CAN_Handle_t *handle,
                                         HAL_CAN_RxCallback_t cb,
                                         void *user_data);

#endif /* HAL_CAN_H */
