/*
 * Hardware test firmware for CH32V307.
 *
 * Ethernet RMII remains active. All selected board GPIOs toggle at 1 kHz
 * (2 kHz timer interrupt, output state changes on each interrupt).
 */

#include "debug.h"
#include "ethernet.h"

#include <stdint.h>

void TIM3_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

uint8_t ackFramesCounter = 0;

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t pin;
} GpioTestPin;

/*
 * Board signals from schematic АБВГ.123456.001 Э3, sheet 2.
 *
 * Deliberately excluded:
 *  - RMII: PA1, PA2, PA7, PC1 (MDC), PC4, PC5, PB11, PB12, PB13
 *  - USART1 console: PA9/PA10
 *  - SWD/JTAG/boot: PA13/PA14, PA15, PB2, PB3/PB4
 *
 * GPIOs are exercised as push-pull outputs. External equipment is assumed
 * disconnected during this hardware test.
 */
static const GpioTestPin gpioTestPins[] =
{
    {GPIOA, GPIO_Pin_0},                                      /* ВЫКЛ_ЗИ */
    {GPIOA, GPIO_Pin_3}, {GPIOA, GPIO_Pin_4},                 /* К_ГВО01_REF/DET */
    {GPIOA, GPIO_Pin_5}, {GPIOA, GPIO_Pin_6},                 /* К_ГВО02_REF/DET */

    {GPIOB, GPIO_Pin_6}, {GPIOB, GPIO_Pin_7},                 /* АВАРИЯ_ГМ01-1, TSY1 */
    {GPIOB, GPIO_Pin_8}, {GPIOB, GPIO_Pin_9},                 /* SPI1_CS2, АВАРИЯ_ГМ01-2 */
    {GPIOB, GPIO_Pin_14}, {GPIOB, GPIO_Pin_15},               /* LED1, LED2 */

    {GPIOC, GPIO_Pin_0},                                      /* ВЫКЛ_+6В_ГМ01-4 */
    {GPIOC, GPIO_Pin_3},                                      /* ВЫКЛ_Г1 */
    {GPIOC, GPIO_Pin_10}, {GPIOC, GPIO_Pin_11}, {GPIOC, GPIO_Pin_12}, /* SPI2 */
    {GPIOC, GPIO_Pin_13},                                      /* ВЫКЛ_+6В_ГМ01-3 */
    {GPIOC, GPIO_Pin_14},                                      /* TSY3 */
    {GPIOC, GPIO_Pin_15},                                      /* АВАРИЯ_ГМ01-4 */

    {GPIOD, GPIO_Pin_0}, {GPIOD, GPIO_Pin_1},
    {GPIOD, GPIO_Pin_2}, {GPIOD, GPIO_Pin_3},                 /* С УППБ 1..4 */
    {GPIOD, GPIO_Pin_4}, {GPIOD, GPIO_Pin_5},                 /* ВЫКЛ +28В, КОНТ_+28В */
    {GPIOD, GPIO_Pin_6}, {GPIOD, GPIO_Pin_7},                 /* КОНТ_-9В, SPI1_CS1 */

    {GPIOE, GPIO_Pin_0}, {GPIOE, GPIO_Pin_1},                 /* TSY2, ТЕМП_DQ */
    {GPIOE, GPIO_Pin_2}, {GPIOE, GPIO_Pin_3},
    {GPIOE, GPIO_Pin_4}, {GPIOE, GPIO_Pin_5}, {GPIOE, GPIO_Pin_6}
};

#define GPIO_TEST_PIN_COUNT (sizeof(gpioTestPins) / sizeof(gpioTestPins[0]))

static volatile uint8_t gpioTestState = 0;

static void GPIO_TestInit(void)
{
    GPIO_InitTypeDef gpio = {0};
    uint8_t i;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
                           RCC_APB2Periph_GPIOB |
                           RCC_APB2Periph_GPIOC |
                           RCC_APB2Periph_GPIOD |
                           RCC_APB2Periph_GPIOE, ENABLE);

    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;

    for(i = 0; i < GPIO_TEST_PIN_COUNT; ++i)
    {
        gpio.GPIO_Pin = gpioTestPins[i].pin;
        GPIO_Init(gpioTestPins[i].port, &gpio);
        GPIO_ResetBits(gpioTestPins[i].port, gpioTestPins[i].pin);
    }
}

/*
 * TIM3 input clock is HCLK for the configured APB1 timer clocking.
 * A 1 MHz counter and ARR=499 produce a 2 kHz update interrupt.
 * Toggling on each interrupt gives a 1 kHz square wave on every test pin.
 */
static void GPIO_TestTimerInit(void)
{
    TIM_TimeBaseInitTypeDef timer = {0};
    uint32_t timerClockHz = SystemCoreClock;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    timer.TIM_Prescaler = (uint16_t)(timerClockHz / 1000000UL - 1UL);
    timer.TIM_Period = 499;
    timer.TIM_ClockDivision = TIM_CKD_DIV1;
    timer.TIM_CounterMode = TIM_CounterMode_Up;

    TIM_TimeBaseInit(TIM3, &timer);
    TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
    TIM_ITConfig(TIM3, TIM_IT_Update, ENABLE);
    NVIC_EnableIRQ(TIM3_IRQn);
    TIM_Cmd(TIM3, ENABLE);
}

int main(void)
{
    SystemCoreClockUpdate();
    Delay_Init();
    USART_Printf_Init(115200);

    printf("\r\nUPPM hardware GPIO test\r\n");
    printf("System clock: %lu Hz\r\n", (unsigned long)SystemCoreClock);
    printf("GPIO test pins: %lu; output frequency: 1 kHz\r\n",
           (unsigned long)GPIO_TEST_PIN_COUNT);

    GPIO_TestInit();

    /* Initialize Ethernet only; do not initialize UPPM/actuator modules. */
    ETHERNET_Init();

    GPIO_TestTimerInit();

    while(1)
    {
        ETHDRV_MainTask();

        if(recievedFrameData.frameLength > 0)
        {
            uint16_t frameType =
                ((uint16_t)recievedFrameData.frameData[POS_FRAME_TYPE_HW] << 8) |
                recievedFrameData.frameData[POS_FRAME_TYPE_LW];

            if(frameType == FRAME_TYPE_ARP)
            {
                ETHERNET_ParseArpFrame(&recievedFrameData);
            }
            else if(frameType == FRAME_TYPE_IPv4)
            {
                uint8_t protocol = recievedFrameData.frameData[POS_PROTOCOL];

                if(protocol == IPv4_PROTOCOL_ICMP)
                {
                    ETHERNET_ParseIcmpFrame(&recievedFrameData);
                }
                else if(protocol == IPv4_PROTOCOL_UDP)
                {
                    /* UDP is received and classified; application commands
                     * are intentionally not dispatched in hardware-test mode. */
                }
            }

            recievedFrameData.frameLength = 0;
        }
    }
}

void TIM3_IRQHandler(void)
{
    uint8_t i;

    if(TIM_GetITStatus(TIM3, TIM_IT_Update) != RESET)
    {
        gpioTestState = !gpioTestState;

        for(i = 0; i < GPIO_TEST_PIN_COUNT; ++i)
        {
            GPIO_WriteBit(gpioTestPins[i].port,
                          gpioTestPins[i].pin,
                          gpioTestState ? Bit_SET : Bit_RESET);
        }

        TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
    }
}
