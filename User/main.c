/*
 * Hardware test firmware for CH32V307.
 *
 * RMII Ethernet stays active. Non-bus GPIOs toggle at 1 kHz.
 * SPI1 and SPI3 transmit test patterns on their remapped board pins.
 */

#include "debug.h"
#include "ethernet.h"

#include <stdint.h>

void TIM3_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t pin;
} GpioTestPin;

/*
 * Board signals from schematic АБВГ.123456.001 Э3, sheet 2.
 * RMII pins are reserved by Ethernet. SPI signal pads are configured
 * for their remapped peripheral functions.
 * PA13 and PA14 remain assigned to SWD.
 */
static const GpioTestPin gpioTestPins[] =
{
    {GPIOA, GPIO_Pin_0},                                      /* ВЫКЛ_ЗИ */
    {GPIOA, GPIO_Pin_3}, {GPIOA, GPIO_Pin_4},                 /* К_ГВО01_REF/DET */
    {GPIOA, GPIO_Pin_5}, {GPIOA, GPIO_Pin_6},                 /* К_ГВО02_REF/DET */
    {GPIOA, GPIO_Pin_9}, {GPIOA, GPIO_Pin_10},                /* TX1, RX1 */
    {GPIOA, GPIO_Pin_15},                                     /* На УППБ */

    {GPIOB, GPIO_Pin_6}, {GPIOB, GPIO_Pin_7},                 /* АВАРИЯ_ГМ01-1, TSY1 */
    {GPIOB, GPIO_Pin_9},                                      /* АВАРИЯ_ГМ01-2 */
    {GPIOB, GPIO_Pin_14}, {GPIOB, GPIO_Pin_15},               /* LED1, LED2 */

    {GPIOC, GPIO_Pin_0},                                      /* ВЫКЛ_+6В_ГМ01-4 */
    {GPIOC, GPIO_Pin_2},                                      /* PC2 */
    {GPIOC, GPIO_Pin_3},                                      /* ВЫКЛ_Г1 */
    {GPIOC, GPIO_Pin_13},                                     /* ВЫКЛ_+6В_ГМ01-3 */
    {GPIOC, GPIO_Pin_14},                                     /* TSY3 / OSC32_IN */
    {GPIOC, GPIO_Pin_15},                                     /* АВАРИЯ_ГМ01-4 / OSC32_OUT */

    {GPIOD, GPIO_Pin_0}, {GPIOD, GPIO_Pin_1},
    {GPIOD, GPIO_Pin_2}, {GPIOD, GPIO_Pin_3},                 /* С УППБ 1..4 */
    {GPIOD, GPIO_Pin_4}, {GPIOD, GPIO_Pin_5},                 /* ВЫКЛ +28В, КОНТ_+28В */
    {GPIOD, GPIO_Pin_6},                                      /* КОНТ_-9В */

    {GPIOE, GPIO_Pin_0}, {GPIOE, GPIO_Pin_1},                 /* TSY2, ТЕМП_DQ */
    {GPIOE, GPIO_Pin_4}, {GPIOE, GPIO_Pin_5}, {GPIOE, GPIO_Pin_6}
};

#define GPIO_TEST_PIN_COUNT (sizeof(gpioTestPins) / sizeof(gpioTestPins[0]))

static volatile uint8_t gpioTestState = 0;
static volatile uint32_t testTimerTicks = 0;

static void DisableLSEForGPIO(void)
{
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_PWR | RCC_APB1Periph_BKP, ENABLE);
    PWR_BackupAccessCmd(ENABLE);
    RCC_LSEConfig(RCC_LSE_OFF);

    while(RCC_GetFlagStatus(RCC_FLAG_LSERDY) != RESET)
    {
    }

    PWR_BackupAccessCmd(DISABLE);
}

static void GPIO_TestInit(void)
{
    GPIO_InitTypeDef gpio = {0};
    uint8_t i;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
                           RCC_APB2Periph_GPIOB |
                           RCC_APB2Periph_GPIOC |
                           RCC_APB2Periph_GPIOD |
                           RCC_APB2Periph_GPIOE |
                           RCC_APB2Periph_AFIO, ENABLE);

    DisableLSEForGPIO();

    /*
     * Disable JTAG only. SWD remains available on PA13 and PA14.
     * PA15 is released from JTAG for board testing.
     * The CH32V30x SDK variant does not define the JTAG-disable alias,
     * so SWJ_CFG is programmed directly: 010 keeps SW-DP enabled.
     */
    /*
     * Disable JTAG only. SWD remains available on PA13 and PA14.
     * SWJ_CFG 010 disables JTAG-DP while keeping SW-DP enabled.
     *
     * SPI1 remap: PCFR1 bit 0, PB3/PB4/PB5.
     * SPI3 remap: PCFR1 bit 28, PC10/PC11/PC12.
     */
    AFIO->PCFR1 = (AFIO->PCFR1 & ~0x07000000UL) |
                  0x02000000UL | (1UL << 0) | (1UL << 28);

    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;

    for(i = 0; i < GPIO_TEST_PIN_COUNT; ++i)
    {
        gpio.GPIO_Pin = gpioTestPins[i].pin;
        GPIO_Init(gpioTestPins[i].port, &gpio);
        GPIO_ResetBits(gpioTestPins[i].port, gpioTestPins[i].pin);
    }
}

static void GPIO_TestTimerInit(void)
{
    TIM_TimeBaseInitTypeDef timer = {0};
    uint32_t apb1Prescaler;
    uint32_t apb1Clock;
    uint32_t timerClock;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    apb1Prescaler = (RCC->CFGR0 >> 8) & 0x07;
    if(apb1Prescaler < 4)
    {
        apb1Prescaler = 1;
    }
    else
    {
        apb1Prescaler = 1UL << (apb1Prescaler - 3);
    }

    apb1Clock = SystemCoreClock / apb1Prescaler;
    timerClock = (apb1Prescaler == 1) ? apb1Clock : (apb1Clock * 2UL);

    timer.TIM_Prescaler = (uint16_t)(timerClock / 1000000UL - 1UL);
    timer.TIM_Period = 499;
    timer.TIM_ClockDivision = TIM_CKD_DIV1;
    timer.TIM_CounterMode = TIM_CounterMode_Up;

    TIM_TimeBaseInit(TIM3, &timer);
    TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
    TIM_ITConfig(TIM3, TIM_IT_Update, ENABLE);
    NVIC_EnableIRQ(TIM3_IRQn);
    TIM_Cmd(TIM3, ENABLE);
}

static void SPI_TestInit(void)
{
    GPIO_InitTypeDef gpio = {0};
    SPI_InitTypeDef spi = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB |
                           RCC_APB2Periph_GPIOC |
                           RCC_APB2Periph_SPI1, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_SPI3, ENABLE);

    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Pin = GPIO_Pin_3 | GPIO_Pin_5;
    GPIO_Init(GPIOB, &gpio);

    gpio.GPIO_Pin = GPIO_Pin_4;
    gpio.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOB, &gpio);

    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Pin = GPIO_Pin_10 | GPIO_Pin_12;
    GPIO_Init(GPIOC, &gpio);

    gpio.GPIO_Pin = GPIO_Pin_11;
    gpio.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOC, &gpio);

    spi.SPI_Direction = SPI_Direction_2Lines_FullDuplex;
    spi.SPI_Mode = SPI_Mode_Master;
    spi.SPI_DataSize = SPI_DataSize_8b;
    spi.SPI_CPOL = SPI_CPOL_Low;
    spi.SPI_CPHA = SPI_CPHA_1Edge;
    spi.SPI_NSS = SPI_NSS_Soft;
    spi.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_64;
    spi.SPI_FirstBit = SPI_FirstBit_MSB;
    spi.SPI_CRCPolynomial = 7;

    SPI_Init(SPI1, &spi);
    SPI_NSSInternalSoftwareConfig(SPI1, SPI_NSSInternalSoft_Set);
    SPI_Cmd(SPI1, ENABLE);

    SPI_Init(SPI3, &spi);
    SPI_NSSInternalSoftwareConfig(SPI3, SPI_NSSInternalSoft_Set);
    SPI_Cmd(SPI3, ENABLE);
}

static uint8_t SPI_WaitForFlag(SPI_TypeDef *spi, uint16_t flag, FlagStatus state)
{
    uint32_t timeout = 100000UL;

    while(SPI_I2S_GetFlagStatus(spi, flag) != state)
    {
        if(timeout-- == 0)
        {
            return 0;
        }
    }

    return 1;
}

static void SPI_TestTransfer(SPI_TypeDef *spi)
{
    static const uint8_t testPattern[] = {0xA5, 0x5A, 0xC3, 0x3C};
    uint8_t i;

    for(i = 0; i < sizeof(testPattern); ++i)
    {
        if(!SPI_WaitForFlag(spi, SPI_I2S_FLAG_TXE, SET))
        {
            return;
        }
        SPI_I2S_SendData(spi, testPattern[i]);

        if(!SPI_WaitForFlag(spi, SPI_I2S_FLAG_RXNE, SET))
        {
            return;
        }
        (void)SPI_I2S_ReceiveData(spi);
    }

    (void)SPI_WaitForFlag(spi, SPI_I2S_FLAG_BSY, RESET);
}

static void SPI_TestTask(void)
{
    static uint32_t lastTransferTick = 0;

    if((uint32_t)(testTimerTicks - lastTransferTick) >= 20UL)
    {
        lastTransferTick = testTimerTicks;
        SPI_TestTransfer(SPI1);
        SPI_TestTransfer(SPI3);
    }
}

int main(void)
{
    SystemCoreClockUpdate();
    Delay_Init();

    GPIO_TestInit();
    SPI_TestInit();

    /*
     * Start the GPIO timer before Ethernet initialization. Even if PHY
     * initialization stalls, the hardware test outputs keep running.
     */
    GPIO_TestTimerInit();

    ETHERNET_Init();

    while(1)
    {
        SPI_TestTask();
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
        ++testTimerTicks;

        for(i = 0; i < GPIO_TEST_PIN_COUNT; ++i)
        {
            GPIO_WriteBit(gpioTestPins[i].port,
                          gpioTestPins[i].pin,
                          gpioTestState ? Bit_SET : Bit_RESET);
        }

        TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
    }
}
