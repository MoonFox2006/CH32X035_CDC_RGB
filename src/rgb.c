#include <string.h>
#include <ch32x035.h>
#include <ch32x035_rcc.h>
#include <ch32x035_dma.h>
#include <ch32x035_gpio.h>
#include <ch32x035_spi.h>
#include "rgb.h"

//#define FORCE_MOSI_LOW

#define RGB_BUF     4

static uint8_t _rgb[RGB_LEDS * 3];
static volatile uint8_t _spi_buf[RGB_BUF * 12];
static volatile uint16_t _rgb_pos;

void RGB_Init(void) {
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_SPI1 | RCC_APB2Periph_GPIOA, ENABLE);

    {
        GPIO_InitTypeDef GPIO_InitStructure = { 0 };

        GPIO_InitStructure.GPIO_Pin = GPIO_Pin_7;
        GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
        GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
        GPIO_Init(GPIOA, &GPIO_InitStructure);
    }

    {
        SPI_InitTypeDef SPI_InitStructure = { 0 };

        SPI_InitStructure.SPI_Direction = SPI_Direction_1Line_Tx;
        SPI_InitStructure.SPI_Mode = SPI_Mode_Master;
        SPI_InitStructure.SPI_DataSize = SPI_DataSize_8b;
        SPI_InitStructure.SPI_CPOL = SPI_CPOL_Low;
        SPI_InitStructure.SPI_CPHA = SPI_CPHA_1Edge;
        SPI_InitStructure.SPI_NSS = SPI_NSS_Soft;
        SPI_InitStructure.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_16;
        SPI_InitStructure.SPI_FirstBit = SPI_FirstBit_MSB;
        SPI_InitStructure.SPI_CRCPolynomial = 7;
        SPI_Init(SPI1, &SPI_InitStructure);
    }

    {
        DMA_InitTypeDef DMA_InitStructure = { 0 };

        DMA_DeInit(DMA1_Channel3);

        DMA_InitStructure.DMA_PeripheralBaseAddr = (uint32_t)&SPI1->DATAR;
        DMA_InitStructure.DMA_MemoryBaseAddr = (uint32_t)&_spi_buf;
        DMA_InitStructure.DMA_DIR = DMA_DIR_PeripheralDST;
        DMA_InitStructure.DMA_BufferSize = sizeof(_spi_buf);
        DMA_InitStructure.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
        DMA_InitStructure.DMA_MemoryInc = DMA_MemoryInc_Enable;
        DMA_InitStructure.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte;
        DMA_InitStructure.DMA_MemoryDataSize = DMA_MemoryDataSize_Byte;
        DMA_InitStructure.DMA_Mode = DMA_Mode_Circular;
        DMA_InitStructure.DMA_Priority = DMA_Priority_VeryHigh;
        DMA_InitStructure.DMA_M2M = DMA_M2M_Disable;
        DMA_Init(DMA1_Channel3, &DMA_InitStructure);
    }

    {
        NVIC_InitTypeDef NVIC_InitStructure = { 0 };

        NVIC_InitStructure.NVIC_IRQChannel = DMA1_Channel3_IRQn;
        NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
        NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
        NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
        NVIC_Init(&NVIC_InitStructure);
    }

    DMA_ITConfig(DMA1_Channel3, DMA_IT_HT | DMA_IT_TC, ENABLE);

    SPI_I2S_DMACmd(SPI1, SPI_I2S_DMAReq_Tx, ENABLE);

    SPI_Cmd(SPI1, ENABLE);

    memset(_rgb, 0, sizeof(_rgb));
    memset((void*)_spi_buf, 0, sizeof(_spi_buf));
}

void RGB_Set(uint16_t index, uint8_t r, uint8_t g, uint8_t b) {
    if (index >= RGB_LEDS)
        return;
    index *= 3;
#ifdef RGB_GRB
    _rgb[index++] = g;
    _rgb[index++] = r;
#else
    _rgb[index++] = r;
    _rgb[index++] = g;
#endif
    _rgb[index] = b;
}

inline __attribute__((always_inline)) void RGB_Clear(void) {
    memset(_rgb, 0, sizeof(_rgb));
}

static void RGB_Bits(const uint8_t *src, uint8_t *dest, uint8_t count) {
    const uint8_t RGB_ONE = 0x0E;
    const uint8_t RGB_ZERO = 0x08;

    while (count--) {
        uint8_t bits = *src++;

        for (uint8_t bit = 0; bit < 8; ++bit) {
            if (bits & (0x80 >> bit)) {
                if (bit & 1)
                    *dest++ |= RGB_ONE;
                else
                    *dest = RGB_ONE << 4;
            } else {
                if (bit & 1)
                    *dest++ |= RGB_ZERO;
                else
                    *dest = RGB_ZERO << 4;
            }
        }
    }
}

void RGB_Update(void) {
    DMA_Cmd(DMA1_Channel3, DISABLE);

    memset((void*)_spi_buf, 0, 12 * 2);
    RGB_Bits(_rgb, (uint8_t*)&_spi_buf[12 * 2], 3 * (RGB_BUF - 2));
    _rgb_pos = RGB_BUF - 2;

    DMA1_Channel3->MADDR = (uint32_t)_spi_buf;
    DMA1_Channel3->CNTR = sizeof(_spi_buf);

    DMA_ClearITPendingBit(DMA1_IT_HT3 | DMA1_IT_TC3);
    DMA_Cmd(DMA1_Channel3, ENABLE);
#ifdef FORCE_MOSI_LOW
    GPIOA->CFGLR = (GPIOA->CFGLR & ~0xF0000000) | 0xB0000000; // A7 as MOSI
#endif
}

#if RGB_HEIGHT > 1
uint16_t RGB_MatrixXY(uint8_t x, uint8_t y) {
    uint16_t result;

    result = x * RGB_HEIGHT;
    if (x & 1)
        result += ((RGB_HEIGHT - 1) - y);
    else
        result += y;
    return result;
}
#endif

inline __attribute__((always_inline)) uint8_t *RGB_GetPtr(void) {
    return _rgb;
}

void __attribute__((interrupt("WCH-Interrupt-fast"))) DMA1_Channel3_IRQHandler() {
    int16_t rgb_left = RGB_LEDS - _rgb_pos;

    if (DMA1->INTFR & DMA_HTIF3) { // DMA_GetITStatus(DMA1_IT_HT3)
        if (rgb_left > 0) {
            if (rgb_left > RGB_BUF / 2)
                rgb_left = RGB_BUF / 2;
            RGB_Bits(&_rgb[_rgb_pos * 3], (uint8_t*)_spi_buf, rgb_left * 3);
            if (rgb_left < RGB_BUF / 2)
                memset((void*)&_spi_buf[12 * rgb_left], 0, 12 * (RGB_BUF / 2 - rgb_left));
            _rgb_pos += rgb_left;
        } else if (rgb_left == 0) {
            memset((void*)_spi_buf, 0, 12 * (RGB_BUF / 2));
        }
    } else { // if (DMA1->INTFR & DMA_TCIF3) // DMA_GetITStatus(DMA1_IT_TC3)
        if (rgb_left > 0) {
            if (rgb_left > RGB_BUF / 2)
                rgb_left = RGB_BUF / 2;
            RGB_Bits(&_rgb[_rgb_pos * 3], (uint8_t*)&_spi_buf[12 * (RGB_BUF / 2)], rgb_left * 3);
            if (rgb_left < RGB_BUF / 2) {
                memset((void*)&_spi_buf[12 * (RGB_BUF / 2 + rgb_left)], 0, 12 * (RGB_BUF / 2 - rgb_left));
                ++_rgb_pos; // End of buffer
            }
            _rgb_pos += rgb_left;
        } else if (rgb_left == 0) {
            memset((void*)&_spi_buf[12 * (RGB_BUF / 2)], 0, 12 * (RGB_BUF / 2));
            ++_rgb_pos; // End of buffer
        } else { // All data sent
            DMA1_Channel3->CFGR &= (uint16_t)(~DMA_CFGR1_EN); // DMA_Cmd(DMA1_Channel3, DISABLE)
#ifdef FORCE_MOSI_LOW
            while (! (SPI1->STATR & SPI_STATR_TXE)) {}
            GPIOA->CFGLR = (GPIOA->CFGLR & ~0xF0000000) | 0x30000000; // A7 as GPIO
            GPIOA->BCR = GPIO_Pin_7; // A7 = LOW
#endif
        }
    }
    DMA1->INTFCR = DMA_CHTIF3 | DMA_CTCIF3; // DMA_ClearITPendingBit(DMA1_IT_HT3 | DMA1_IT_TC3)
}
