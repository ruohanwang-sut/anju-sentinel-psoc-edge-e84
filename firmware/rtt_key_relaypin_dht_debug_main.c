#include <rtthread.h>
#include <rtdevice.h>
#include <rthw.h>
#include <board.h>

#define KEY29_PIN           GET_PIN(13, 4)  /* CN5 Pin29, test KY-004 S here first */
#define KEY31_PIN           GET_PIN(21, 4)  /* CN5 Pin31 */
#define KEY32_PIN           GET_PIN(0, 0)   /* CN5 Pin32 */
#define DHT11_PIN           GET_PIN(3, 0)   /* CN5 Pin36 */

#define DHT11_TIMEOUT_US    200

extern void rt_hw_us_delay(rt_uint32_t us);

static int key29_debounced(void)
{
    static int score = 0;
    int raw = rt_pin_read(KEY29_PIN);

    if (raw)
    {
        if (score < 10)
        {
            score++;
        }
    }
    else
    {
        if (score > 0)
        {
            score--;
        }
    }

    return score >= 3;
}

static int dht_idle_before = 0;
static int dht_drive_low = 0;
static int dht_release_level = 0;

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
    dht_idle_before = rt_pin_read(DHT11_PIN);

    dht11_output();
    rt_pin_write(DHT11_PIN, PIN_LOW);
    rt_thread_mdelay(30);
    dht_drive_low = rt_pin_read(DHT11_PIN);

    level = rt_hw_interrupt_disable();

    rt_pin_write(DHT11_PIN, PIN_HIGH);
    rt_hw_us_delay(35);
    dht11_input();
    dht_release_level = rt_pin_read(DHT11_PIN);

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

int main(void)
{
    rt_uint8_t temperature = 0;
    rt_uint8_t humidity = 0;
    int ret;

    rt_pin_mode(KEY29_PIN, PIN_MODE_INPUT_PULLDOWN);
    rt_pin_mode(KEY31_PIN, PIN_MODE_INPUT_PULLDOWN);
    rt_pin_mode(KEY32_PIN, PIN_MODE_INPUT_PULLDOWN);
    dht11_input();

    rt_kprintf("\r\nKEY relay-pin + DHT11 debug start\r\n");
    rt_kprintf("Unplug relay IN2/IN3/IN4 while testing key. Connect KY-004 S to Pin29 first.\r\n");
    rt_kprintf("KEY pins use INPUT_PULLDOWN: released should be 0, pressed should be 1.\r\n");
    rt_kprintf("DHT debug: idle should be 1, low should be 0, rel should be 1. If ret=-1 with those values, DHT11 did not answer.\r\n");

    rt_thread_mdelay(2500);

    while (1)
    {
        ret = dht11_read(&temperature, &humidity);

        if (ret == 0)
        {
            rt_kprintf("K29_raw=%d K29_deb=%d K31=%d K32=%d  DHT OK: T=%dC H=%d%%\r\n",
                       rt_pin_read(KEY29_PIN),
                       key29_debounced(),
                       rt_pin_read(KEY31_PIN),
                       rt_pin_read(KEY32_PIN),
                       temperature,
                       humidity);
        }
        else
        {
            rt_kprintf("K29_raw=%d K29_deb=%d K31=%d K32=%d  DHT err=%d idle=%d low=%d rel=%d now=%d\r\n",
                       rt_pin_read(KEY29_PIN),
                       key29_debounced(),
                       rt_pin_read(KEY31_PIN),
                       rt_pin_read(KEY32_PIN),
                       ret,
                       dht_idle_before,
                       dht_drive_low,
                       dht_release_level,
                       rt_pin_read(DHT11_PIN));
        }

        rt_thread_mdelay(1000);
    }
}
