#include <rtthread.h>
#include <rtdevice.h>
#include <rthw.h>
#include <board.h>

#define KEY13_PIN           GET_PIN(11, 5)  /* CN5 Pin13 */
#define KEY15_PIN           GET_PIN(11, 7)  /* CN5 Pin15 */
#define DHT11_PIN           GET_PIN(3, 0)   /* CN5 Pin36 */
#define DHT11_TIMEOUT_US    120

extern void rt_hw_us_delay(rt_uint32_t us);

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

    dht11_output();
    rt_pin_write(DHT11_PIN, PIN_LOW);
    rt_thread_mdelay(20);

    level = rt_hw_interrupt_disable();

    rt_pin_write(DHT11_PIN, PIN_HIGH);
    rt_hw_us_delay(30);
    dht11_input();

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

    rt_pin_mode(KEY13_PIN, PIN_MODE_INPUT_PULLDOWN);
    rt_pin_mode(KEY15_PIN, PIN_MODE_INPUT_PULLDOWN);
    dht11_input();

    rt_kprintf("\r\nKEY + DHT11 probe start\r\n");
    rt_kprintf("KEY P13/P15 use INPUT_PULLDOWN: released should be 0, pressed should be 1 for common KY-004.\r\n");
    rt_kprintf("DHT11 DATA is CN5 Pin36. Short Pin36 to GND should show dht_pin=0 in this print.\r\n");

    rt_thread_mdelay(1000);

    while (1)
    {
        ret = dht11_read(&temperature, &humidity);

        if (ret == 0)
        {
            rt_kprintf("KEY13=%d KEY15=%d  DHT11 OK: T=%dC H=%d%%\r\n",
                       rt_pin_read(KEY13_PIN),
                       rt_pin_read(KEY15_PIN),
                       temperature,
                       humidity);
        }
        else
        {
            rt_kprintf("KEY13=%d KEY15=%d  DHT11 err=%d dht_pin=%d\r\n",
                       rt_pin_read(KEY13_PIN),
                       rt_pin_read(KEY15_PIN),
                       ret,
                       rt_pin_read(DHT11_PIN));
        }

        rt_thread_mdelay(1000);
    }
}
