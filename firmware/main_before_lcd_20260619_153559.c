#include <rtthread.h>
#include <rtdevice.h>
#include <rthw.h>
#include <board.h>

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

extern void rt_hw_us_delay(rt_uint32_t us);

static int dht_dbg_idle = 0;
static int dht_dbg_drive_low = 0;
static int dht_dbg_release = 0;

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
    int rgb_index = 0;

    relays_init();
    rgb_init();
    rt_pin_mode(SOUND_DO_PIN, PIN_MODE_INPUT_PULLUP);
    dht11_input();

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

        relay_write(RELAY_BUZZER_PIN, sound_beep_left > 0);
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

        rt_thread_mdelay(LOOP_DELAY_MS);

        dht_timer += LOOP_DELAY_MS;
        rgb_timer += LOOP_DELAY_MS;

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
