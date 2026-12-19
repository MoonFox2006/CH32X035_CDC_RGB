#include "debug.h"
#include "ch32x035_usbfs_device.h"
#include "rgb.h"
#include "font.h"

#define RENDER_WIDTH    (RGB_WIDTH * 10)

#define BRIGHT_SCALE    3 // bright >> scale
#define BRIGHT(c)       ((c) >> BRIGHT_SCALE)

#define SCROLL_DURATION 100
#define SCROLL_PAUSE    500

#define PROPORTIONAL

static uint8_t render_buf[RENDER_WIDTH];
static uint16_t render_len = 0;
#ifdef PROPORTIONAL
static char str[(RENDER_WIDTH / (FONT_WIDTH / 2 + FONT_GAP)) * 2];
#else
static char str[(RENDER_WIDTH / (FONT_WIDTH + FONT_GAP)) * 2 + 1];
#endif
static uint16_t str_len = 0;
static uint8_t r = 0, g = BRIGHT(255), b = 0;

static int16_t from_hex(char c) {
    if ((c >= '0') && (c <= '9'))
        return c - '0';
    if ((c >= 'A') && (c <= 'F'))
        return c - 'A' + 10;
    if ((c >= 'a') && (c <= 'f'))
        return c - 'a' + 10;
    return -1;
}

static uint8_t process_meta(const char **str) {
    const char *s = *str;

    ++s; // Skip '\\'
    if (*s == '#') { // Color ("\#RRGGBB")
        uint32_t color = 0;

        ++s; // Skip '#'
        for (uint8_t i = 0; i < 6; ++i) {
            int16_t d = from_hex(*s++);

            if (d < 0)
                return 0;
            color <<= 4;
            color |= (uint8_t)d;
        }
        r = BRIGHT((color >> 16) & 0xFF);
        g = BRIGHT((color >> 8) & 0xFF);
        b = BRIGHT(color & 0xFF);
        *str = s;
        return 1; // Processed
    } // else if (*s == '?') { ... }
    return 0;
}

static uint16_t render_str(const char *str) {
    render_len = 0;
    while ((render_len < RENDER_WIDTH) && *str) {
        const uint8_t *pattern;
        utf8_t c = 0;

        if (*str == '\\') { // Meta symbol
            if (process_meta(&str))
                continue;
        }
        if (*str & 0x80) {
            if ((*str & 0B11100000) == 0B11000000) {
                c = (uint16_t)(*str & 0B00011111) << 6;
                ++str;
                if ((*str & 0B11000000) == 0B10000000)
                    c |= (*str & 0B00111111);
                else
                    break;
            } else if ((*str & 0B11110000) == 0B11100000) {
                c = (uint16_t)(*str & 0B00001111) << 12;
                ++str;
                if ((*str & 0B11000000) == 0B10000000) {
                    c |= (uint16_t)(*str & 0B00111111) << 6;
                    ++str;
                    if ((*str & 0B11000000) == 0B10000000)
                        c |= (*str & 0B00111111);
                    else
                        break;
                } else
                    break;
            }
        } else
            c = *str;
        ++str;
        pattern = charPattern(c);
        if (pattern) {
            if (render_len) { // Gap needed
                for (uint8_t i = 0; (i < FONT_GAP) && (render_len < RENDER_WIDTH); ++i) {
                    render_buf[render_len++] = 0;
                }
            }

#ifdef PROPORTIONAL
            uint8_t from, to;

            if (c == 0x0020) { // ' '
                from = 1;
                to = 2;
            } else {
                from = 0;
                while ((from < FONT_WIDTH - 1) && (pattern[from] == 0))
                    ++from;
                to = FONT_WIDTH - 1;
                while ((to > from) && (pattern[to] == 0))
                    --to;
            }
            while ((from <= to) && (render_len < RENDER_WIDTH)) {
                render_buf[render_len++] = pattern[from++];
            }
#else
            for (uint8_t i = 0; (i < FONT_WIDTH) && (render_len < RENDER_WIDTH); ++i) {
                render_buf[render_len++] = pattern[i];
            }
#endif
        }
    }
    return render_len;
}

static void draw_rendered(uint16_t offset) {
    RGB_Clear();
    for (uint8_t x = 0; (x < RGB_WIDTH) && (offset < render_len); ++x) {
        uint8_t data = render_buf[offset++];

        for (uint8_t y = 0; y < 8; ++y) {
            if (data & (1 << y))
                RGB_Set(RGB_MatrixXY(x, y), r, g, b);
        }
    }
}

static void led_init(void) {
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    {
        GPIO_InitTypeDef GPIO_InitStructure = { 0 };

        GPIO_InitStructure.GPIO_Pin = GPIO_Pin_12;
        GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
        GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
        GPIO_Init(GPIOB, &GPIO_InitStructure);
    }

    GPIO_ResetBits(GPIOB, GPIO_Pin_12);
}

static inline void led_on(void) {
    GPIO_SetBits(GPIOB, GPIO_Pin_12);
}

static inline void led_off(void) {
    GPIO_ResetBits(GPIOB, GPIO_Pin_12);
}

int main(void) {
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
    SystemCoreClockUpdate();
    Delay_Init();

    /* USB CDC device init (PC16/PC17) */
    USBFS_RCC_Init();
    USBFS_Device_Init(ENABLE, PWR_VDD_SupplyVoltage());

    led_init();
//    while ((USBFS_DevEnumStatus == 0) || (USBFS_DtrActive == 0)) {
    while (USBFS_DevEnumStatus == 0) {
        led_on();
        Delay_Ms(25);
        led_off();
        Delay_Ms(250 - 25);
    }

    printf("LED Matrix CDC Echo\r\n");
    fflush(stdout);

    RGB_Init();

    uint16_t step = 0;
    uint8_t complete = 0;

    while (1) {
        {
            int c;

            while ((c = getchar()) != EOF) {
                if (c != '\r') {
                    if ((c >= ' ') && (str_len < sizeof(str) - 1))
                        str[str_len++] = c;
                } else { // c == '\r'
                    str[str_len] = '\0';
                    str_len = 0;
                    render_str(str);
                    puts(str);
                    fflush(stdout);
                    led_on();
                    Delay_Ms(25);
                    led_off();
                    step = 0;
                    complete = 0;
                }
            }
        }

        if (! complete) {
            if (render_len)
                draw_rendered(step);
            else
                RGB_Clear();
            RGB_Update();
            complete = render_len <= RGB_WIDTH;
            if (! complete) {
                Delay_Ms((step > 0) && (step <= render_len - RGB_WIDTH - 1) ? SCROLL_DURATION : SCROLL_PAUSE);
                if (++step > render_len - RGB_WIDTH)
                    step = 0;
            }
        }
    }
}
