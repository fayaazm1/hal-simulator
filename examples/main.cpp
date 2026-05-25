#include <cstdio>
#include <cstring>

#include "hal_uart.h"
#include "hal_i2c.h"
#include "hal_spi.h"
#include "hal_can.h"
#include "hal_gpio.h"

extern "C" {
HAL_Status_t HAL_UART_MockInjectRx(HAL_UART_Handle_t *h,
                                    const uint8_t *d, size_t n);
HAL_Status_t HAL_I2C_MockAddSlave(HAL_I2C_Handle_t *h, uint16_t addr,
                                   const uint8_t *regs, size_t n);
HAL_Status_t HAL_SPI_MockSetMISO(HAL_SPI_Handle_t *h,
                                  const uint8_t *d, size_t n);
HAL_Status_t HAL_CAN_MockInjectFrame(HAL_CAN_Handle_t *h,
                                      const HAL_CAN_Frame_t *f);
}

static void print_sep(const char *title)
{
    printf("\n=== %s ===\n", title);
}

/* ------------------------------------------------------------------ */
static void demo_uart(void)
{
    print_sep("UART  115200-8N1");

    HAL_UART_Handle_t uart{};
    HAL_UART_Config_t cfg{};
    cfg.baud      = HAL_UART_BAUD_115200;
    cfg.parity    = HAL_UART_PARITY_NONE;
    cfg.stop_bits = HAL_UART_STOPBITS_1;
    cfg.data_bits = 8;

    if (HAL_UART_Init(&uart, 0, &cfg) != HAL_OK) {
        printf("[UART] init failed\n");
        return;
    }

    /* Register a simple RX callback — fires once per injected byte */
    static int rx_bytes = 0;
    HAL_UART_RegisterRxCallback(&uart,
        [](uint8_t b, void *) {
            rx_bytes++;
            printf("[UART] RX byte via callback: 0x%02X\n", b);
        }, nullptr);

    const char *msg = "AT+RST\r\n";
    HAL_UART_Transmit(&uart, (const uint8_t *)msg, strlen(msg), 100);
    printf("[UART] TX: %s", msg);

    /* Simulate the module sending back "OK\r\n" */
    const uint8_t ack[] = {'O', 'K', '\r', '\n'};
    HAL_UART_MockInjectRx(&uart, ack, sizeof(ack));

    uint8_t buf[32];
    size_t  got = 0;
    if (HAL_UART_Receive(&uart, buf, sizeof(buf), &got, 100) == HAL_OK) {
        buf[got] = '\0';
        printf("[UART] RX (%zu bytes): %s", got, buf);
    }

    printf("[UART] total callback fires: %d\n", rx_bytes);
    HAL_UART_Deinit(&uart);
}

/* ------------------------------------------------------------------ */
static void demo_i2c(void)
{
    print_sep("I2C   BME280 @ 0x76  400kHz");

    HAL_I2C_Handle_t i2c{};
    HAL_I2C_Config_t cfg{};
    cfg.speed     = HAL_I2C_SPEED_FAST;
    cfg.addr_mode = HAL_I2C_ADDR_7BIT;
    HAL_I2C_Init(&i2c, 0, &cfg);

    /* Pre-populate register map mimicking a real BME280 */
    uint8_t regs[256] = {};
    regs[0xD0] = 0x60;    /* chip ID */
    regs[0xF3] = 0x00;    /* status — not measuring */
    regs[0xF7] = 0x51;    /* press_msb — fake reading */
    regs[0xF8] = 0x80;
    HAL_I2C_MockAddSlave(&i2c, 0x76, regs, sizeof(regs));

    if (HAL_I2C_IsDeviceReady(&i2c, 0x76, 3, 100) == HAL_OK)
        printf("[I2C]  BME280 found at 0x76\n");

    uint8_t id = 0;
    HAL_I2C_ReadReg(&i2c, 0x76, 0xD0, &id, 1, 100);
    printf("[I2C]  Chip ID: 0x%02X  (expected 0x60)\n", id);

    /* Write forced-mode config: osrs_t=1, osrs_p=1, mode=01 */
    const uint8_t ctrl = 0x27;
    HAL_I2C_WriteReg(&i2c, 0x76, 0xF4, &ctrl, 1, 100);

    uint8_t readback = 0;
    HAL_I2C_ReadReg(&i2c, 0x76, 0xF4, &readback, 1, 100);
    printf("[I2C]  ctrl_meas wrote 0x%02X, read back 0x%02X\n", ctrl, readback);

    HAL_I2C_Deinit(&i2c);
}

/* ------------------------------------------------------------------ */
static void demo_spi(void)
{
    print_sep("SPI   W25Q32 flash  4MHz MODE0");

    HAL_SPI_Handle_t spi{};
    HAL_SPI_Config_t cfg{};
    cfg.clock_hz  = 4000000;
    cfg.mode      = HAL_SPI_MODE_0;
    cfg.bit_order = HAL_SPI_BITORDER_MSB;
    cfg.data_bits = 8;
    HAL_SPI_Init(&spi, 0, &cfg);

    /* JEDEC Read ID (0x9F) — W25Q32 responds EF 40 16 */
    const uint8_t jedec_resp[] = {0xEF, 0x40, 0x16};
    HAL_SPI_MockSetMISO(&spi, jedec_resp, sizeof(jedec_resp));

    const uint8_t rdid_cmd[] = {0x9F, 0x00, 0x00};
    uint8_t rx[3] = {};

    HAL_SPI_CS_Assert(&spi);
    HAL_SPI_TransferFull(&spi, rdid_cmd, rx, sizeof(rdid_cmd), 100);
    HAL_SPI_CS_Deassert(&spi);

    printf("[SPI]  JEDEC ID: %02X %02X %02X  (W25Q32 = EF 40 16)\n",
           rx[0], rx[1], rx[2]);

    /* Write-Enable then status-register read */
    const uint8_t wren = 0x06;
    HAL_SPI_CS_Assert(&spi);
    HAL_SPI_Transmit(&spi, &wren, 1, 100);
    HAL_SPI_CS_Deassert(&spi);
    printf("[SPI]  WREN sent\n");

    HAL_SPI_Deinit(&spi);
}

/* ------------------------------------------------------------------ */
static void demo_can(void)
{
    print_sep("CAN   500kbps loopback");

    HAL_CAN_Handle_t can{};
    HAL_CAN_Config_t cfg{};
    cfg.speed    = HAL_CAN_SPEED_500K;
    cfg.loopback = 1;
    HAL_CAN_Init(&can, 0, &cfg);

    /* Count frames received through the callback */
    static int frame_count = 0;
    HAL_CAN_RegisterRxCallback(&can,
        [](const HAL_CAN_Frame_t *f, void *) {
            frame_count++;
            printf("[CAN]  callback: ID=0x%03X  DLC=%d  data=%02X %02X %02X %02X\n",
                   f->id, f->dlc, f->data[0], f->data[1], f->data[2], f->data[3]);
        }, nullptr);

    HAL_CAN_Start(&can);

    HAL_CAN_Frame_t tx{};
    tx.id      = 0x1A2;
    tx.dlc     = 4;
    tx.data[0] = 0xDE;
    tx.data[1] = 0xAD;
    tx.data[2] = 0xBE;
    tx.data[3] = 0xEF;
    HAL_CAN_Transmit(&can, &tx, 100);
    printf("[CAN]  TX ID=0x%03X  DLC=%d\n", tx.id, tx.dlc);

    /* Also inject an external frame (simulates something on the bus) */
    HAL_CAN_Frame_t ext{};
    ext.id      = 0x3FF;
    ext.dlc     = 2;
    ext.data[0] = 0xAB;
    ext.data[1] = 0xCD;
    HAL_CAN_MockInjectFrame(&can, &ext);

    /* Drain the FIFO */
    HAL_CAN_Frame_t rx{};
    while (HAL_CAN_Receive(&can, &rx, 0) == HAL_OK) {
        printf("[CAN]  RX FIFO: ID=0x%03X  DLC=%d\n", rx.id, rx.dlc);
    }

    printf("[CAN]  total callback fires: %d\n", frame_count);
    HAL_CAN_Stop(&can);
    HAL_CAN_Deinit(&can);
}

/* ------------------------------------------------------------------ */
static void demo_gpio(void)
{
    print_sep("GPIO  LED output + button IRQ");

    /* Output pin — simulates an LED on PA5 */
    HAL_GPIO_Handle_t led{};
    HAL_GPIO_Config_t out_cfg{};
    out_cfg.mode  = HAL_GPIO_MODE_OUTPUT;
    out_cfg.speed = HAL_GPIO_SPEED_LOW;
    HAL_GPIO_Init(&led, 0, 5, &out_cfg);

    HAL_GPIO_PinState_t st;
    HAL_GPIO_WritePin(&led, HAL_GPIO_PIN_SET);
    HAL_GPIO_ReadPin(&led, &st);
    printf("[GPIO] LED  PA5 = %s\n", st == HAL_GPIO_PIN_SET ? "HIGH" : "LOW");

    HAL_GPIO_TogglePin(&led);
    HAL_GPIO_ReadPin(&led, &st);
    printf("[GPIO] LED  PA5 after toggle = %s\n", st == HAL_GPIO_PIN_SET ? "HIGH" : "LOW");

    /* Input pin — simulates a button on PC13 with IRQ */
    HAL_GPIO_Handle_t btn{};
    HAL_GPIO_Config_t in_cfg{};
    in_cfg.mode = HAL_GPIO_MODE_INPUT;
    in_cfg.pull = HAL_GPIO_PULL_UP;
    HAL_GPIO_Init(&btn, 2, 13, &in_cfg);

    static int press_count = 0;
    HAL_GPIO_EnableIRQ(&btn, HAL_GPIO_IRQ_FALLING,
        [](uint32_t pin, HAL_GPIO_PinState_t, void *) {
            press_count++;
            printf("[GPIO] EXTI pin %u fired  (press #%d)\n", pin, press_count);
        }, nullptr);

    /* Simulate button presses (active-low, so press = falling edge) */
    HAL_GPIO_SimulateEdge(&btn, HAL_GPIO_PIN_RESET);
    HAL_GPIO_SimulateEdge(&btn, HAL_GPIO_PIN_SET);
    HAL_GPIO_SimulateEdge(&btn, HAL_GPIO_PIN_RESET);

    printf("[GPIO] button pressed %d times\n", press_count);

    HAL_GPIO_Deinit(&led);
    HAL_GPIO_Deinit(&btn);
}

/* ------------------------------------------------------------------ */
int main(void)
{
    printf("HAL Simulator — host demo\n");
    printf("Drivers: UART | I2C | SPI | CAN | GPIO\n");

    demo_uart();
    demo_i2c();
    demo_spi();
    demo_can();
    demo_gpio();

    printf("\nDone.\n");
    return 0;
}
