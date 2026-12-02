#ifndef __MAIN_H
#define __MAIN_H
#include <stdint.h>

typedef enum { GPIO_PIN_RESET = 0, GPIO_PIN_SET = 1 } GPIO_PinState;
typedef enum { HAL_OK = 0, HAL_ERROR = 1, HAL_BUSY = 2, HAL_TIMEOUT = 3 } HAL_StatusTypeDef;

typedef struct { int id; } GPIO_TypeDef;
extern GPIO_TypeDef MOCK_GPIOA, MOCK_GPIOB, MOCK_GPIOC;

#define GPIOA (&MOCK_GPIOA)
#define GPIOB (&MOCK_GPIOB)
#define GPIOC (&MOCK_GPIOC)

#define USER_BTN_Pin (1U << 13)
#define USER_BTN_GPIO_Port GPIOC
#define LED_1_Pin (1U << 5)
#define LED_1_GPIO_Port GPIOA
#define TL2_B_Pin (1U << 10)
#define TL2_B_GPIO_Port GPIOB
#define BTN_3_Pin (1U << 7)
#define BTN_3_GPIO_Port GPIOC
#define LED_2_Pin (1U << 9)
#define LED_2_GPIO_Port GPIOC
#define BTN_1_Pin (1U << 8)
#define BTN_1_GPIO_Port GPIOA
#define BTN_2_Pin (1U << 9)
#define BTN_2_GPIO_Port GPIOA
#define TL1_A_Pin (1U << 3)
#define TL1_A_GPIO_Port GPIOB
#define TL2_A_Pin (1U << 4)
#define TL2_A_GPIO_Port GPIOB
#define TL1_B_Pin (1U << 5)
#define TL1_B_GPIO_Port GPIOB
#define BTN_4_Pin (1U << 6)
#define BTN_4_GPIO_Port GPIOB

uint32_t __get_PRIMASK(void);
void __disable_irq(void);
void __set_PRIMASK(uint32_t v);

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin);
void HAL_Delay(uint32_t ms);
uint32_t HAL_GetTick(void);

#endif
