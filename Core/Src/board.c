#include "board.h"
#include "app_config.h"
#include "stm32g0xx_hal.h"

/*  Net           MCU pin   Destination
 *  PWM1_M        PA3       ULN2803 I1..I3 -> pump (P2)
 *  PWM2_S        PA2       ULN2803 I6..I8 -> solenoid (P5)
 *  LED_1         PB1       status LED DS2, active high
 *  out_HX_I2C    PA6       HX710 DOUT
 *  sck_hx_I2C    PA7       HX710 PD_SCK
 *  RS/RW/Enable  PB6/PB5/PB8   LCD
 *  D0..D3        PC6/PA9/PA8/PB2   header P4 -> LCD DB4..DB7
 *  NRST          PA1       reset net is wired here by mistake, left as input
 */
#define PUMP_PORT   GPIOA
#define PUMP_PIN    GPIO_PIN_3
#define VALVE_PORT  GPIOA
#define VALVE_PIN   GPIO_PIN_2
#define LED_PORT    GPIOB
#define LED_PIN     GPIO_PIN_1
#define DOUT_PORT   GPIOA
#define DOUT_PIN    GPIO_PIN_6
#define SCK_PORT    GPIOA
#define SCK_PIN     GPIO_PIN_7
#define RS_PORT     GPIOB
#define RS_PIN      GPIO_PIN_6
#define RW_PORT     GPIOB
#define RW_PIN      GPIO_PIN_5
#define EN_PORT     GPIOB
#define EN_PIN      GPIO_PIN_8
#define TX_PORT     GPIOA
#define TX_PIN      GPIO_PIN_9

static UART_HandleTypeDef huart1;
static IWDG_HandleTypeDef hiwdg;

static void fatal(void)
{
    /* The watchdog, or the user, restarts the board. */
    __disable_irq();
    HAL_GPIO_WritePin(PUMP_PORT, PUMP_PIN, GPIO_PIN_RESET);
    for (;;) {
    }
}

static void clock_init(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    /* Internal 16 MHz oscillator. Crystal Y1 sits on the 32 kHz pins and is
     * not needed. */
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc.HSIState = RCC_HSI_ON;
    osc.HSIDiv = RCC_HSI_DIV1;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLState = RCC_PLL_NONE;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        fatal();
    }
    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_0) != HAL_OK) {
        fatal();
    }
}

static void output_init(GPIO_TypeDef *port, uint32_t pin, GPIO_PinState level)
{
    GPIO_InitTypeDef io = {0};

    HAL_GPIO_WritePin(port, pin, level);
    io.Pin = pin;
    io.Mode = GPIO_MODE_OUTPUT_PP;
    io.Pull = GPIO_NOPULL;
    io.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(port, &io);
}

static void gpio_init(void)
{
    GPIO_InitTypeDef io = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    output_init(PUMP_PORT, PUMP_PIN, GPIO_PIN_RESET);
    output_init(VALVE_PORT, VALVE_PIN, GPIO_PIN_RESET);
    output_init(LED_PORT, LED_PIN, GPIO_PIN_RESET);
    output_init(SCK_PORT, SCK_PIN, GPIO_PIN_RESET);
    output_init(RS_PORT, RS_PIN, GPIO_PIN_RESET);
    output_init(EN_PORT, EN_PIN, GPIO_PIN_RESET);
    /* Always write: the 5 V display must never drive the bus. */
    output_init(RW_PORT, RW_PIN, GPIO_PIN_RESET);
    output_init(GPIOC, GPIO_PIN_6, GPIO_PIN_SET);
    output_init(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);
    output_init(GPIOB, GPIO_PIN_2, GPIO_PIN_SET);

    /* PA1 carries the board's NRST net with its pull-up R11. */
    io.Pin = DOUT_PIN | GPIO_PIN_1;
    io.Mode = GPIO_MODE_INPUT;
    io.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &io);
}

static void uart_init(void)
{
    __HAL_RCC_USART1_CLK_ENABLE();
    board_lcd_bus_release();

    huart1.Instance = USART1;
    huart1.Init.BaudRate = UART_BAUDRATE;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    huart1.Init.ClockPrescaler = UART_PRESCALER_DIV1;
    huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
    if (HAL_UART_Init(&huart1) != HAL_OK) {
        fatal();
    }
}

static void watchdog_init(void)
{
    __HAL_RCC_DBGMCU_CLK_ENABLE();
    __HAL_DBGMCU_FREEZE_IWDG();
    hiwdg.Instance = IWDG;
    hiwdg.Init.Prescaler = IWDG_PRESCALER_32;   /* 32 kHz / 32 = 1 ms */
    hiwdg.Init.Reload = 2000;
    hiwdg.Init.Window = IWDG_WINDOW_DISABLE;
    if (HAL_IWDG_Init(&hiwdg) != HAL_OK) {
        fatal();
    }
}

void board_init(void)
{
    HAL_Init();
    clock_init();
    gpio_init();
    uart_init();
    watchdog_init();
}

uint32_t board_millis(void)
{
    return HAL_GetTick();
}

void board_delay_ms(uint32_t ms)
{
    HAL_Delay(ms);
}

void board_delay_us(uint32_t us)
{
    /* Count SysTick cycles; the counter runs down and reloads every 1 ms. */
    uint32_t reload = SysTick->LOAD + 1U;
    uint32_t target = us * (SystemCoreClock / 1000000U);
    uint32_t last = SysTick->VAL;
    uint32_t elapsed = 0;

    while (elapsed < target) {
        uint32_t now = SysTick->VAL;
        elapsed += last >= now ? last - now : last + reload - now;
        last = now;
    }
}

uint32_t board_irq_lock(void)
{
    uint32_t saved = __get_PRIMASK();
    __disable_irq();
    return saved;
}

void board_irq_unlock(uint32_t saved)
{
    __set_PRIMASK(saved);
}

void board_watchdog_refresh(void)
{
    (void)HAL_IWDG_Refresh(&hiwdg);
}

static void write_pin(GPIO_TypeDef *port, uint16_t pin, bool high)
{
    HAL_GPIO_WritePin(port, pin, high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void board_pump(bool on)     { write_pin(PUMP_PORT, PUMP_PIN, on); }
void board_valve(bool on)    { write_pin(VALVE_PORT, VALVE_PIN, on); }
void board_led(bool on)      { write_pin(LED_PORT, LED_PIN, on); }
void board_hx_sck(bool high) { write_pin(SCK_PORT, SCK_PIN, high); }
void board_lcd_rs(bool high) { write_pin(RS_PORT, RS_PIN, high); }
void board_lcd_en(bool high) { write_pin(EN_PORT, EN_PIN, high); }

bool board_hx_dout(void)
{
    return HAL_GPIO_ReadPin(DOUT_PORT, DOUT_PIN) == GPIO_PIN_SET;
}

void board_lcd_nibble(uint8_t nibble)
{
    write_pin(GPIOC, GPIO_PIN_6, nibble & 1U);
    write_pin(TX_PORT, TX_PIN, nibble & 2U);
    write_pin(GPIOA, GPIO_PIN_8, nibble & 4U);
    write_pin(GPIOB, GPIO_PIN_2, nibble & 8U);
}

void board_lcd_bus_acquire(void)
{
    output_init(TX_PORT, TX_PIN, GPIO_PIN_SET);
}

void board_lcd_bus_release(void)
{
    GPIO_InitTypeDef io = {0};

    io.Pin = TX_PIN;
    io.Mode = GPIO_MODE_AF_PP;
    io.Pull = GPIO_PULLUP;
    io.Speed = GPIO_SPEED_FREQ_LOW;
    io.Alternate = GPIO_AF1_USART1;
    HAL_GPIO_Init(TX_PORT, &io);
}

void board_uart_send(const char *data, size_t len)
{
    /* Returns after the last stop bit, so PA9 is free for the LCD again. */
    (void)HAL_UART_Transmit(&huart1, (const uint8_t *)data, (uint16_t)len, 200);
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}

void HardFault_Handler(void)
{
    fatal();
}
