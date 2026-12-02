#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <limits.h>
#include "main.h"
#include "i2c.h"
#include "scheduler.h"
#include "software_timer.h"
#include "button.h"
#include "traffic_light.h"
#include "lcd.h"
#include "dht20.h"
#include "global.h"
#include "fsm_mode.h"
#include "fsm_automatic.h"
#include "fsm_manual.h"
#include "fsm_tuning.h"
#include "display.h"

/* ---------- Mock Hardware ---------- */
GPIO_TypeDef MOCK_GPIOA = {0}, MOCK_GPIOB = {1}, MOCK_GPIOC = {2};
I2C_HandleTypeDef hi2c1 = {0};

static uint32_t mock_tick_ms = 0;
static uint8_t  mock_btn_pressed[5] = {0};
static uint8_t  mock_tl1_a = 0, mock_tl1_b = 0, mock_tl2_a = 0, mock_tl2_b = 0;
static uint8_t  mock_lcd_present = 1;
static uint8_t  mock_dht_present = 1;
static uint8_t  mock_dht_busy    = 0;
static uint8_t  mock_dht_bad_crc = 0;
static uint32_t mock_i2c_recover_calls = 0;

uint32_t __get_PRIMASK(void) { return 0; }
void __disable_irq(void) {}
void __set_PRIMASK(uint32_t v) { (void)v; }

void HAL_Delay(uint32_t ms) { mock_tick_ms += ms; }
uint32_t HAL_GetTick(void) { return mock_tick_ms; }

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state)
{
    uint8_t v = (state == GPIO_PIN_SET) ? 1 : 0;
    if (port == TL1_A_GPIO_Port && pin == TL1_A_Pin) mock_tl1_a = v;
    if (port == TL1_B_GPIO_Port && pin == TL1_B_Pin) mock_tl1_b = v;
    if (port == TL2_A_GPIO_Port && pin == TL2_A_Pin) mock_tl2_a = v;
    if (port == TL2_B_GPIO_Port && pin == TL2_B_Pin) mock_tl2_b = v;
    /* Assert at hardware-pin level: NEVER both GREEN (A=1, B=0) simultaneously */
    assert(!((mock_tl1_a == 1 && mock_tl1_b == 0) && (mock_tl2_a == 1 && mock_tl2_b == 0)));
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin)
{
    int idx = -1;
    if (port == BTN_1_GPIO_Port && pin == BTN_1_Pin) idx = 0;
    else if (port == BTN_2_GPIO_Port && pin == BTN_2_Pin) idx = 1;
    else if (port == BTN_3_GPIO_Port && pin == BTN_3_Pin) idx = 2;
    else if (port == BTN_4_GPIO_Port && pin == BTN_4_Pin) idx = 3;
    else if (port == USER_BTN_GPIO_Port && pin == USER_BTN_Pin) idx = 4;
    if (idx >= 0) return mock_btn_pressed[idx] ? GPIO_PIN_RESET : GPIO_PIN_SET;
    return GPIO_PIN_SET;
}

static uint8_t crc8_ref(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0xFF;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
    }
    return crc;
}

void i2c1_recover(void) { mock_i2c_recover_calls++; }

HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint32_t Trials, uint32_t Timeout)
{
    (void)hi2c; (void)Trials; (void)Timeout;
    uint8_t addr = (uint8_t)(DevAddress >> 1);
    if (addr == 0x21 && mock_lcd_present) return HAL_OK;
    if (addr == 0x38 && mock_dht_present) return HAL_OK;
    return HAL_ERROR;
}

HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint8_t *pData, uint16_t Size, uint32_t Timeout)
{
    (void)hi2c; (void)pData; (void)Size; (void)Timeout;
    uint8_t addr = (uint8_t)(DevAddress >> 1);
    if (addr == 0x21) return mock_lcd_present ? HAL_OK : HAL_ERROR;
    if (addr == 0x38) return mock_dht_present ? HAL_OK : HAL_ERROR;
    return HAL_ERROR;
}

HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint8_t *pData, uint16_t Size, uint32_t Timeout)
{
    (void)hi2c; (void)Timeout;
    uint8_t addr = (uint8_t)(DevAddress >> 1);
    if (addr != 0x38 || !mock_dht_present) return HAL_ERROR;
    if (Size == 1) { pData[0] = 0x18; return HAL_OK; }
    if (Size == 7) {
        /* 28.5 C -> raw_t = ((28.5+50)/200)*2^20 = 411566; 65.2% -> raw_h = 0.652*2^20 = 683671 */
        uint32_t raw_h = 683671;
        uint32_t raw_t = 411566;
        pData[0] = mock_dht_busy ? 0x98 : 0x18;
        pData[1] = (uint8_t)(raw_h >> 12);
        pData[2] = (uint8_t)(raw_h >> 4);
        pData[3] = (uint8_t)(((raw_h & 0x0F) << 4) | ((raw_t >> 16) & 0x0F));
        pData[4] = (uint8_t)(raw_t >> 8);
        pData[5] = (uint8_t)(raw_t & 0xFF);
        pData[6] = crc8_ref(pData, 6) ^ (mock_dht_bad_crc ? 0xFF : 0x00);
        return HAL_OK;
    }
    return HAL_OK;
}

static void step_10ms(int n)
{
    for (int i = 0; i < n; i++) {
        mock_tick_ms += 10;
        SCH_Update();
        SCH_Dispatch_Tasks();
        assert(!(traffic_get(TL_ROAD_1) == TL_GREEN && traffic_get(TL_ROAD_2) == TL_GREEN));
        assert(times_are_valid(g_time_red, g_time_green, g_time_amber));
    }
}

static void tap_button(int idx)
{
    mock_btn_pressed[idx] = 1;
    step_10ms(5);
    mock_btn_pressed[idx] = 0;
    step_10ms(5);
}

static void task_btn(void) { button_read(); }
static void task_tmr(void) { timer_run(); }

int main(void)
{
    /* 1. Init all modules */
    SCH_Init();
    timer_init();
    button_init();
    traffic_init();
    assert(lcd_init() == 1);
    assert(lcd_get_address() == 0x21);
    assert(dht20_init() == 1);
    /* Verify exact 2-bit signal mapping: 00=OFF, 01=AMBER, 10=GREEN, 11=RED */
    traffic_set(TL_ROAD_1, TL_OFF);   assert(mock_tl1_a == 0 && mock_tl1_b == 0);
    traffic_set(TL_ROAD_1, TL_AMBER); assert(mock_tl1_a == 0 && mock_tl1_b == 1);
    traffic_set(TL_ROAD_1, TL_GREEN); assert(mock_tl1_a == 1 && mock_tl1_b == 0);
    traffic_set(TL_ROAD_1, TL_RED);   assert(mock_tl1_a == 1 && mock_tl1_b == 1);
    /* Verify OFF -> RED on Road 1 while Road 2 is GREEN never glitches dual-GREEN */
    traffic_set(TL_ROAD_1, TL_OFF);
    traffic_set(TL_ROAD_2, TL_GREEN); assert(mock_tl2_a == 1 && mock_tl2_b == 0);
    traffic_set(TL_ROAD_1, TL_RED);   assert(mock_tl1_a == 1 && mock_tl1_b == 1);
    traffic_init();

    fsm_mode_init();

    /* Test lcd_print_x10 edge cases including INT32_MIN */
    lcd_print_x10(285);
    lcd_print_x10(-5);
    lcd_print_x10(INT32_MIN);

    /* Test DHT20 read & recovery */
    assert(dht20_start_measure() == DHT20_OK);
    mock_tick_ms += 100;
    assert(dht20_read_measure() == DHT20_OK);
    assert(dht20_is_valid() == 1);
    assert(dht20_get_temp_x10() >= 284 && dht20_get_temp_x10() <= 286);
    assert(dht20_get_humi_x10() >= 651 && dht20_get_humi_x10() <= 653);

    /* Stuck busy timeout -> fail & re-init */
    mock_dht_busy = 1;
    assert(dht20_start_measure() == DHT20_OK);
    assert(dht20_read_measure() == DHT20_ERR_BUSY);
    mock_tick_ms += 1100;
    uint32_t err_before = dht20_get_err_count();
    assert(dht20_start_measure() == DHT20_OK);
    assert(dht20_get_err_count() == err_before + 1);
    mock_dht_busy = 0;
    assert(dht20_read_measure() == DHT20_OK);

    /* Unplug LCD & DHT20 -> recovery calls */
    mock_lcd_present = 0;
    lcd_print_line(0, "test unplug");
    assert(lcd_is_ready() == 0);
    assert(mock_i2c_recover_calls >= 1);
    mock_lcd_present = 1;
    assert(lcd_init() == 1);
    assert(lcd_is_ready() == 1);

    /* 2. Schedule system tasks */
    SCH_Add_Task(task_btn, 0, 1);
    SCH_Add_Task(task_tmr, 0, 1);
    SCH_Add_Task(fsm_mode_run, 0, 1);
    SCH_Add_Task(display_run, 5, 10);

    /* T1 & T2: AUTO cycle: ALL_RED 2s -> R1_G2 3s -> R1_A2 2s -> G1_R2 3s -> A1_R2 2s */
    assert(g_mode == MODE_AUTO && g_phase == PHASE_ALL_RED);
    step_10ms(200);
    assert(g_phase == PHASE_R1_G2);
    step_10ms(300);
    assert(g_phase == PHASE_R1_A2);
    step_10ms(200);
    assert(g_phase == PHASE_G1_R2);
    step_10ms(300);
    assert(g_phase == PHASE_A1_R2);
    step_10ms(200);
    assert(g_phase == PHASE_R1_G2);

    /* T8: AUTO -> MANUAL during AMBER finishes amber then stops in G1_R2 */
    step_10ms(350); /* midway through R1_A2 */
    assert(g_phase == PHASE_R1_A2);
    tap_button(BTN_MODE);
    assert(g_mode == MODE_MANUAL && g_phase == PHASE_R1_A2);
    step_10ms(200);
    assert(g_mode == MODE_MANUAL && g_phase == PHASE_G1_R2);
    step_10ms(500);
    assert(g_phase == PHASE_G1_R2); /* stays stopped */

    /* T13: MANUAL idle 60s on G1_R2 -> AUTO starts with A1_R2 */
    /* Already elapsed ~7s in MANUAL (200 + 500 ticks), so remaining idle is ~53s */
    step_10ms(5310);
    assert(g_mode == MODE_AUTO && g_phase == PHASE_A1_R2);

    /* T15..T25: TUNING invalid save + hold during ERR + valid save */
    tap_button(BTN_MODE); /* -> MANUAL */
    tap_button(BTN_MODE); /* -> TUNING */
    assert(g_mode == MODE_TUNING && g_tune_state == TUNE_EDIT);
    tap_button(BTN_INC);  /* R = 6, G = 3, A = 2 (invalid) */
    assert(g_edit_red == 6);
    tap_button(BTN_OK);
    assert(g_tune_state == TUNE_ERROR);
    /* Hold BTN_INC during TUNE_ERROR -> must NOT jump when returning to TUNE_EDIT */
    mock_btn_pressed[BTN_INC] = 1;
    step_10ms(205);
    assert(g_tune_state == TUNE_EDIT);
    assert(g_edit_red == 6);
    mock_btn_pressed[BTN_INC] = 0;
    step_10ms(5);

    /* Fix G = 4 so R(6) = G(4) + A(2), save */
    tap_button(BTN_NEXT); /* select GREEN */
    tap_button(BTN_INC);  /* G = 4 */
    tap_button(BTN_OK);
    assert(g_tune_state == TUNE_SAVED);
    assert(g_time_red == 6 && g_time_green == 4 && g_time_amber == 2);
    step_10ms(110);
    assert(g_mode == MODE_AUTO && g_phase == PHASE_ALL_RED);

    /* Fuzz test: 100,000 ticks (~16.6 min) of random button presses */
    srand(42);
    for (int t = 0; t < 100000; t++) {
        if ((rand() % 100) < 5) {
            int b = rand() % 5;
            mock_btn_pressed[b] = !mock_btn_pressed[b];
        }
        step_10ms(1);
    }

    printf("ALL HOST VERIFICATION TESTS PASSED! (ticks=%u, i2c_recover=%u)\n",
           mock_tick_ms, mock_i2c_recover_calls);
    return 0;
}
