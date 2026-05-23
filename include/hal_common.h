#ifndef HAL_COMMON_H
#define HAL_COMMON_H

#include <stdint.h>

/*
 * Return codes match the convention used in STM32 HAL — makes it easier
 * to swap this simulator layer out for the real thing on target.
 */
typedef enum {
    HAL_OK      = 0,
    HAL_ERROR   = 1,
    HAL_BUSY    = 2,
    HAL_TIMEOUT = 3,
} HAL_Status_t;

/* Guard against NULL handles at the top of every public function */
#define HAL_CHECK_HANDLE(h) \
    do { if ((h) == NULL) return HAL_ERROR; } while (0)

#define HAL_UNUSED(x) ((void)(x))

#endif /* HAL_COMMON_H */
