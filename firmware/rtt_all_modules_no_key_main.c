#include <rtthread.h>
#include <rtdevice.h>
#include <rthw.h>
#include <board.h>
#include <string.h>

/*
 * No-key integrated demo for CN5 40-pin header.
 *
 * CN5 mapping used here:
 * - Relay IN1 / buzzer relay : CN5 Pin33, GPIO_1  -> GET_PIN(13, 6)
 * - Relay IN2 / temp alarm   : CN5 Pin31, GPIO_18 -> GET_PIN(21, 4)
 * - Relay IN3 / humidity     : CN5 Pin32, GPIO_19 -> GET_PIN(0, 0)
 * - Relay IN4 / sound alarm  : CN5 Pin29, GPIO_3  -> GET_PIN(13, 4)
 * - RGB R                    : CN5 Pin35, GPIO_0  -> GET_PIN(13, 7)
 * - RGB G                    : CN5 Pin37, GPIO_16 -> GET_PIN(8, 2)
 * - RGB B                    : CN5 Pin40, GPIO_4  -> GET_PIN(13, 3)
 * - Sound sensor DO          : CN5 Pin38, GPIO_5  -> GET_PIN(3, 1)
 * - DHT11 DATA               : CN5 Pin36, GPIO_6  -> GET_PIN(3, 0)
 */

#define RELAY_BUZZER_PIN        GET_PIN(13, 6)  /* CN5 Pin33, relay IN1 */
#define RELAY_TEMP_PIN          GET_PIN(21, 4)  /* CN5 Pin31, relay IN2 */
#define RELAY_HUMI_PIN          GET_PIN(0, 0)   /* CN5 Pin32, relay IN3 */
#define RELAY_SOUND_PIN         GET_PIN(13, 4)  /* CN5 Pin29, relay IN4 */

#define RGB_R_PIN               GET_PIN(13, 7)  /* CN5 Pin35 */
#define RGB_G_PIN               GET_PIN(8, 2)   /* CN5 Pin37 */
#define RGB_B_PIN               GET_PIN(13, 3)  /* CN5 Pin40 */

#define SOUND_DO_PIN            GET_PIN(3, 1)   /* CN5 Pin38 */
#define DHT11_PIN               GET_PIN(3, 0)   /* CN5 Pin36 */

/* Most 5V optocoupler relay boards are active-low. Swap these two if yours is active-high. */
#define RELAY_ON_LEVEL          PIN_LOW
#define RELAY_OFF_LEVEL         PIN_HIGH

/* The high-sensitivity sound sensor DO was active-low in the previous successful serial test. */
#define SOUND_DETECTED_LEVEL    PIN_LOW

#define TEMP_LIMIT_C            30
#define HUMI_LIMIT_PERCENT      75

#define DHT11_TIMEOUT_US        120
#define LOOP_DELAY_MS           20
#define DHT11_PERIOD_MS         2000
#define SOUND_BEEP_MS           300
#define SOUND_ALARM_HOLD_MS     600
#define SOUND_COOLDOWN_MS       1000
#define SCREEN_PERIOD_MS        500

extern void rt_hw_us_delay(rt_uint32_t us);

static int dht_dbg_idle = 0;
static int dht_dbg_drive_low = 0;
static int dht_dbg_release = 0;
static rt_device_t lcd_dev = RT_NULL;
static struct rt_device_graphic_info lcd_info;

#define LCD_COLOR_BLACK         0x0000
#define LCD_COLOR_WHITE         0xFFFF
#define LCD_COLOR_GREEN         0x07E0
#define LCD_COLOR_RED           0xF800
#define LCD_COLOR_BLUE          0x001F
#define LCD_COLOR_YELLOW        0xFFE0
#define LCD_COLOR_CYAN          0x07FF
#define LCD_COLOR_GRAY          0x8410
#define LCD_COLOR_DARK          0x18E3

static const rt_uint8_t *font5x7_get(char c)
{
    static const rt_uint8_t sp[5] = {0x00, 0x00, 0x00, 0x00, 0x00};
    static const rt_uint8_t colon[5] = {0x00, 0x36, 0x36, 0x00, 0x00};
    static const rt_uint8_t dash[5] = {0x08, 0x08, 0x08, 0x08, 0x08};
    static const rt_uint8_t slash[5] = {0x20, 0x10, 0x08, 0x04, 0x02};
    static const rt_uint8_t percent[5] = {0x62, 0x64, 0x08, 0x13, 0x23};
    static const rt_uint8_t dot[5] = {0x00, 0x60, 0x60, 0x00, 0x00};
    static const rt_uint8_t qmark[5] = {0x02, 0x01, 0x51, 0x09, 0x06};
    static const rt_uint8_t nums[10][5] =
    {
        {0x3E, 0x51, 0x49, 0x45, 0x3E},
        {0x00, 0x42, 0x7F, 0x40, 0x00},
        {0x42, 0x61, 0x51, 0x49, 0x46},
        {0x21, 0x41, 0x45, 0x4B, 0x31},
        {0x18, 0x14, 0x12, 0x7F, 0x10},
        {0x27, 0x45, 0x45, 0x45, 0x39},
        {0x3C, 0x4A, 0x49, 0x49, 0x30},
        {0x01, 0x71, 0x09, 0x05, 0x03},
        {0x36, 0x49, 0x49, 0x49, 0x36},
        {0x06, 0x49, 0x49, 0x29, 0x1E},
    };
    static const rt_uint8_t caps[26][5] =
    {
        {0x7E, 0x11, 0x11, 0x11, 0x7E},
        {0x7F, 0x49, 0x49, 0x49, 0x36},
        {0x3E, 0x41, 0x41, 0x41, 0x22},
        {0x7F, 0x41, 0x41, 0x22, 0x1C},
        {0x7F, 0x49, 0x49, 0x49, 0x41},
        {0x7F, 0x09, 0x09, 0x09, 0x01},
        {0x3E, 0x41, 0x49, 0x49, 0x7A},
        {0x7F, 0x08, 0x08, 0x08, 0x7F},
        {0x00, 0x41, 0x7F, 0x41, 0x00},
        {0x20, 0x40, 0x41, 0x3F, 0x01},
        {0x7F, 0x08, 0x14, 0x22, 0x41},
        {0x7F, 0x40, 0x40, 0x40, 0x40},
        {0x7F, 0x02, 0x0C, 0x02, 0x7F},
        {0x7F, 0x04, 0x08, 0x10, 0x7F},
        {0x3E, 0x41, 0x41, 0x41, 0x3E},
        {0x7F, 0x09, 0x09, 0x09, 0x06},
        {0x3E, 0x41, 0x51, 0x21, 0x5E},
        {0x7F, 0x09, 0x19, 0x29, 0x46},
        {0x46, 0x49, 0x49, 0x49, 0x31},
        {0x01, 0x01, 0x7F, 0x01, 0x01},
        {0x3F, 0x40, 0x40, 0x40, 0x3F},
        {0x1F, 0x20, 0x40, 0x20, 0x1F},
        {0x3F, 0x40, 0x38, 0x40, 0x3F},
        {0x63, 0x14, 0x08, 0x14, 0x63},
        {0x07, 0x08, 0x70, 0x08, 0x07},
        {0x61, 0x51, 0x49, 0x45, 0x43},
    };

    if (c >= 'a' && c <= 'z')
    {
        c = (char)(c - 'a' + 'A');
    }
    if (c >= '0' && c <= '9')
    {
        return nums[c - '0'];
    }
    if (c >= 'A' && c <= 'Z')
    {
        return caps[c - 'A'];
    }
    if (c == ':')
    {
        return colon;
    }
    if (c == '-')
    {
        return dash;
    }
    if (c == '/')
    {
        return slash;
    }
    if (c == '%')
    {
        return percent;
    }
    if (c == '.')
    {
        return dot;
    }
    if (c == '?')
    {
        return qmark;
    }
    return sp;
}

static void lcd_fill_rect(int x, int y, int w, int h, rt_uint16_t color)
{
    rt_uint16_t *fb;
    int x0;
    int y0;
    int xx;
    int yy;

    if ((lcd_dev == RT_NULL) || (lcd_info.framebuffer == RT_NULL))
    {
        return;
    }

    if (x < 0)
    {
        w += x;
        x = 0;
    }
    if (y < 0)
    {
        h += y;
        y = 0;
    }
    if ((w <= 0) || (h <= 0))
    {
        return;
    }
    if (x + w > (int)lcd_info.width)
    {
        w = (int)lcd_info.width - x;
    }
    if (y + h > (int)lcd_info.height)
    {
        h = (int)lcd_info.height - y;
    }

    fb = (rt_uint16_t *)lcd_info.framebuffer;
    for (yy = 0; yy < h; yy++)
    {
        y0 = y + yy;
        for (xx = 0; xx < w; xx++)
        {
            x0 = x + xx;
            fb[y0 * lcd_info.width + x0] = color;
        }
    }
}

static void lcd_draw_char(int x, int y, char c, rt_uint16_t color, int scale)
{
    const rt_uint8_t *glyph = font5x7_get(c);
    int col;
    int row;

    for (col = 0; col < 5; col++)
    {
        for (row = 0; row < 7; row++)
        {
            if (glyph[col] & (1U << row))
            {
                lcd_fill_rect(x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

static void lcd_draw_text(int x, int y, const char *text, rt_uint16_t color, int scale)
{
    while (*text)
    {
        lcd_draw_char(x, y, *text, color, scale);
        x += 6 * scale;
        text++;
    }
}

static void lcd_flush(void)
{
    if (lcd_dev != RT_NULL)
    {
        rt_device_control(lcd_dev, RTGRAPHIC_CTRL_RECT_UPDATE, RT_NULL);
    }
}

static int lcd_console_init(void)
{
    int retry;

    memset(&lcd_info, 0, sizeof(lcd_info));

    for (retry = 0; retry < 20; retry++)
    {
        lcd_dev = rt_device_find("lcd");
        if (lcd_dev != RT_NULL)
        {
            break;
        }
        rt_thread_mdelay(100);
    }

    if (lcd_dev == RT_NULL)
    {
        rt_kprintf("LCD device not found, screen output disabled\r\n");
        return -1;
    }

    if (rt_device_control(lcd_dev, RTGRAPHIC_CTRL_GET_INFO, &lcd_info) != RT_EOK)
    {
        rt_kprintf("LCD get info failed\r\n");
        lcd_dev = RT_NULL;
        return -1;
    }

    rt_kprintf("LCD ready: %dx%d bpp=%d\r\n",
               lcd_info.width,
               lcd_info.height,
               lcd_info.bits_per_pixel);
    return 0;
}

static void lcd_status_update(rt_uint8_t temperature,
                              rt_uint8_t humidity,
                              int dht_ret,
                              int sound_pin,
                              int sound_alarm,
                              int temp_alarm,
                              int humi_alarm,
                              int buzzer_on)
{
    char line[48];

    if (lcd_dev == RT_NULL)
    {
        return;
    }

    lcd_fill_rect(0, 0, lcd_info.width, lcd_info.height, LCD_COLOR_BLACK);
    lcd_fill_rect(0, 0, lcd_info.width, 72, LCD_COLOR_DARK);
    lcd_draw_text(24, 18, "PSOC EDGE MONITOR", LCD_COLOR_CYAN, 4);

    if (dht_ret == 0)
    {
        rt_snprintf(line, sizeof(line), "TEMP: %d C", temperature);
        lcd_draw_text(28, 110, line, temp_alarm ? LCD_COLOR_RED : LCD_COLOR_GREEN, 4);

        rt_snprintf(line, sizeof(line), "HUMI: %d %%", humidity);
        lcd_draw_text(28, 170, line, humi_alarm ? LCD_COLOR_BLUE : LCD_COLOR_GREEN, 4);
    }
    else
    {
        rt_snprintf(line, sizeof(line), "DHT11 ERR: %d", dht_ret);
        lcd_draw_text(28, 110, line, LCD_COLOR_YELLOW, 4);
        lcd_draw_text(28, 170, "CHECK 3V3 GND DATA", LCD_COLOR_YELLOW, 3);
    }

    rt_snprintf(line, sizeof(line), "SOUND PIN: %d", sound_pin);
    lcd_draw_text(28, 250, line, LCD_COLOR_WHITE, 3);

    rt_snprintf(line, sizeof(line), "SOUND: %s", sound_alarm ? "DETECTED" : "IDLE");
    lcd_draw_text(28, 300, line, sound_alarm ? LCD_COLOR_YELLOW : LCD_COLOR_GRAY, 3);

    rt_snprintf(line, sizeof(line), "R1 BUZZER: %s", buzzer_on ? "ON" : "OFF");
    lcd_draw_text(28, 380, line, buzzer_on ? LCD_COLOR_YELLOW : LCD_COLOR_WHITE, 3);

    rt_snprintf(line, sizeof(line), "R2 TEMP: %s", temp_alarm ? "ON" : "OFF");
    lcd_draw_text(28, 430, line, temp_alarm ? LCD_COLOR_RED : LCD_COLOR_WHITE, 3);

    rt_snprintf(line, sizeof(line), "R3 HUMI: %s", humi_alarm ? "ON" : "OFF");
    lcd_draw_text(28, 480, line, humi_alarm ? LCD_COLOR_BLUE : LCD_COLOR_WHITE, 3);

    rt_snprintf(line, sizeof(line), "R4 SOUND: %s", sound_alarm ? "ON" : "OFF");
    lcd_draw_text(28, 530, line, sound_alarm ? LCD_COLOR_YELLOW : LCD_COLOR_WHITE, 3);

    lcd_draw_text(28, 650, "SERIAL DATA ON SCREEN", LCD_COLOR_CYAN, 3);
    lcd_flush();
}

static void relay_write(rt_base_t pin, int on)
{
    rt_pin_write(pin, on ? RELAY_ON_LEVEL : RELAY_OFF_LEVEL);
}

static void relays_init(void)
{
    rt_pin_mode(RELAY_BUZZER_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(RELAY_TEMP_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(RELAY_HUMI_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(RELAY_SOUND_PIN, PIN_MODE_OUTPUT);

    relay_write(RELAY_BUZZER_PIN, 0);
    relay_write(RELAY_TEMP_PIN, 0);
    relay_write(RELAY_HUMI_PIN, 0);
    relay_write(RELAY_SOUND_PIN, 0);
}

static void rgb_set(int r, int g, int b)
{
    rt_pin_write(RGB_R_PIN, r ? PIN_HIGH : PIN_LOW);
    rt_pin_write(RGB_G_PIN, g ? PIN_HIGH : PIN_LOW);
    rt_pin_write(RGB_B_PIN, b ? PIN_HIGH : PIN_LOW);
}

static void rgb_init(void)
{
    rt_pin_mode(RGB_R_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(RGB_G_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(RGB_B_PIN, PIN_MODE_OUTPUT);
    rgb_set(0, 0, 0);
}

static void dht11_output(void)
{
    rt_pin_mode(DHT11_PIN, PIN_MODE_OUTPUT);
}

static void dht11_input(void)
{
    rt_pin_mode(DHT11_PIN, PIN_MODE_INPUT_PULLUP);
}

static int dht11_wait_state(rt_base_t state, int timeout_us)
{
    while (timeout_us-- > 0)
    {
        if (rt_pin_read(DHT11_PIN) == state)
        {
            return 0;
        }
        rt_hw_us_delay(1);
    }

    return -1;
}

static int dht11_read_bit(void)
{
    if (dht11_wait_state(PIN_LOW, DHT11_TIMEOUT_US) != 0)
    {
        return -1;
    }

    if (dht11_wait_state(PIN_HIGH, DHT11_TIMEOUT_US) != 0)
    {
        return -1;
    }

    rt_hw_us_delay(40);

    return rt_pin_read(DHT11_PIN) == PIN_HIGH ? 1 : 0;
}

static int dht11_read_byte(rt_uint8_t *data)
{
    int i;
    int bit;
    rt_uint8_t value = 0;

    for (i = 0; i < 8; i++)
    {
        bit = dht11_read_bit();
        if (bit < 0)
        {
            return -1;
        }

        value <<= 1;
        value |= bit;
    }

    *data = value;
    return 0;
}

static int dht11_read(rt_uint8_t *temperature, rt_uint8_t *humidity)
{
    rt_uint8_t buf[5] = {0};
    rt_base_t level;
    int i;

    dht11_input();
    dht_dbg_idle = rt_pin_read(DHT11_PIN);

    dht11_output();
    rt_pin_write(DHT11_PIN, PIN_LOW);
    rt_thread_mdelay(20);
    dht_dbg_drive_low = rt_pin_read(DHT11_PIN);

    level = rt_hw_interrupt_disable();

    rt_pin_write(DHT11_PIN, PIN_HIGH);
    rt_hw_us_delay(30);
    dht11_input();
    dht_dbg_release = rt_pin_read(DHT11_PIN);

    if (dht11_wait_state(PIN_LOW, DHT11_TIMEOUT_US) != 0)
    {
        rt_hw_interrupt_enable(level);
        return -1;
    }

    if (dht11_wait_state(PIN_HIGH, DHT11_TIMEOUT_US) != 0)
    {
        rt_hw_interrupt_enable(level);
        return -1;
    }

    for (i = 0; i < 5; i++)
    {
        if (dht11_read_byte(&buf[i]) != 0)
        {
            rt_hw_interrupt_enable(level);
            return -1;
        }
    }

    rt_hw_interrupt_enable(level);

    if ((rt_uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4])
    {
        return -2;
    }

    *humidity = buf[0];
    *temperature = buf[2];

    return 0;
}

static void apply_idle_rgb(int index)
{
    switch (index)
    {
    case 0:
        rgb_set(1, 0, 0);
        break;
    case 1:
        rgb_set(0, 1, 0);
        break;
    case 2:
        rgb_set(0, 0, 1);
        break;
    case 3:
        rgb_set(1, 1, 0);
        break;
    case 4:
        rgb_set(0, 1, 1);
        break;
    default:
        rgb_set(1, 0, 1);
        break;
    }
}

int main(void)
{
    rt_uint8_t temperature = 0;
    rt_uint8_t humidity = 0;
    int dht_ret = -1;
    int temp_alarm = 0;
    int humi_alarm = 0;
    int sound_now = 0;
    int sound_prev = 0;
    int sound_beep_left = 0;
    int sound_alarm_left = 0;
    int sound_cooldown_left = 0;
    int dht_timer = DHT11_PERIOD_MS;
    int rgb_timer = 0;
    int screen_timer = SCREEN_PERIOD_MS;
    int rgb_index = 0;
    int buzzer_on = 0;

    relays_init();
    rgb_init();
    rt_pin_mode(SOUND_DO_PIN, PIN_MODE_INPUT_PULLUP);
    dht11_input();
    lcd_console_init();

    rt_kprintf("\r\nNo-key integrated demo start\r\n");
    rt_kprintf("Relay: IN1 Pin33(buzzer), IN2 Pin31(temp), IN3 Pin32(humi), IN4 Pin29(sound)\r\n");
    rt_kprintf("RGB: R Pin35, G Pin37, B Pin40\r\n");
    rt_kprintf("Sound DO: Pin38, DHT11 DATA: Pin36\r\n");
    rt_kprintf("Relay active level=%d, sound detected level=%d\r\n",
               RELAY_ON_LEVEL,
               SOUND_DETECTED_LEVEL);

    rt_thread_mdelay(1000);

    while (1)
    {
        if (dht_timer >= DHT11_PERIOD_MS)
        {
            dht_timer = 0;
            dht_ret = dht11_read(&temperature, &humidity);

            if (dht_ret == 0)
            {
                temp_alarm = (temperature >= TEMP_LIMIT_C);
                humi_alarm = (humidity >= HUMI_LIMIT_PERCENT);
                rt_kprintf("DHT11 OK: T=%dC H=%d%% sound=%d\r\n",
                           temperature,
                           humidity,
                           rt_pin_read(SOUND_DO_PIN));
            }
            else
            {
                temp_alarm = 0;
                humi_alarm = 0;
                rt_kprintf("DHT11 err=%d pin=%d sound=%d\r\n",
                           dht_ret,
                           rt_pin_read(DHT11_PIN),
                           rt_pin_read(SOUND_DO_PIN));
                rt_kprintf("DHT debug: idle=%d drive_low=%d release=%d\r\n",
                           dht_dbg_idle,
                           dht_dbg_drive_low,
                           dht_dbg_release);
            }
        }

        sound_now = (rt_pin_read(SOUND_DO_PIN) == SOUND_DETECTED_LEVEL);

        if (sound_now && !sound_prev && sound_cooldown_left <= 0)
        {
            sound_beep_left = SOUND_BEEP_MS;
            sound_alarm_left = SOUND_ALARM_HOLD_MS;
            sound_cooldown_left = SOUND_COOLDOWN_MS;
            rt_kprintf("sound detected\r\n");
        }
        sound_prev = sound_now;

        buzzer_on = (sound_beep_left > 0);

        relay_write(RELAY_BUZZER_PIN, buzzer_on);
        relay_write(RELAY_TEMP_PIN, temp_alarm);
        relay_write(RELAY_HUMI_PIN, humi_alarm);
        relay_write(RELAY_SOUND_PIN, sound_alarm_left > 0);

        if (sound_alarm_left > 0)
        {
            rgb_set(1, 1, 1);
        }
        else if (temp_alarm && humi_alarm)
        {
            rgb_set(1, 0, 1);
        }
        else if (temp_alarm)
        {
            rgb_set(1, 0, 0);
        }
        else if (humi_alarm)
        {
            rgb_set(0, 0, 1);
        }
        else
        {
            if (rgb_timer >= DHT11_PERIOD_MS)
            {
                rgb_timer = 0;
                rgb_index = (rgb_index + 1) % 6;
            }

            apply_idle_rgb(rgb_index);
        }

        if (screen_timer >= SCREEN_PERIOD_MS)
        {
            screen_timer = 0;
            lcd_status_update(temperature,
                              humidity,
                              dht_ret,
                              rt_pin_read(SOUND_DO_PIN),
                              sound_alarm_left > 0,
                              temp_alarm,
                              humi_alarm,
                              buzzer_on);
        }

        rt_thread_mdelay(LOOP_DELAY_MS);

        dht_timer += LOOP_DELAY_MS;
        rgb_timer += LOOP_DELAY_MS;
        screen_timer += LOOP_DELAY_MS;

        if (sound_beep_left > 0)
        {
            sound_beep_left -= LOOP_DELAY_MS;
        }
        if (sound_alarm_left > 0)
        {
            sound_alarm_left -= LOOP_DELAY_MS;
        }
        if (sound_cooldown_left > 0)
        {
            sound_cooldown_left -= LOOP_DELAY_MS;
        }
    }
}
