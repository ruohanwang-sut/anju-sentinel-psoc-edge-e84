#include <rtthread.h>
#include <rtdevice.h>
#include <board.h>

struct probe_pin
{
    const char *name;
    rt_base_t pin;
};

static const struct probe_pin pins[] =
{
    {"P13/GPIO9/key-test",  GET_PIN(11, 5)}, /* CN5 Pin13 */
    {"P15/GPIO8/key-test",  GET_PIN(11, 7)}, /* CN5 Pin15 */
    {"P29/GPIO3",           GET_PIN(13, 4)},
    {"P31/GPIO18",          GET_PIN(21, 4)},
    {"P32/GPIO19",          GET_PIN(0, 0)},
    {"P33/GPIO1",           GET_PIN(13, 6)},
    {"P35/GPIO0",           GET_PIN(13, 7)},
    {"P36/GPIO6/DHT-test",  GET_PIN(3, 0)},
    {"P37/GPIO16",          GET_PIN(8, 2)},
    {"P38/GPIO5/sound",     GET_PIN(3, 1)},
    {"P40/GPIO4",           GET_PIN(13, 3)},
};

int main(void)
{
    unsigned int i;
    unsigned int tick = 0;

    rt_kprintf("\r\nCN5 pin probe start\r\n");
    rt_kprintf("All listed pins use INPUT_PULLUP. Short one signal hole to GND and watch which item becomes 0.\r\n");
    rt_kprintf("Expected tests: CN5 Pin36 -> P36/GPIO6/DHT-test, KY-004 S -> one key-test item.\r\n");

    for (i = 0; i < sizeof(pins) / sizeof(pins[0]); i++)
    {
        rt_pin_mode(pins[i].pin, PIN_MODE_INPUT_PULLUP);
    }

    while (1)
    {
        rt_kprintf("\r\n[%u] ", tick++);

        for (i = 0; i < sizeof(pins) / sizeof(pins[0]); i++)
        {
            rt_kprintf("%s=%d  ", pins[i].name, rt_pin_read(pins[i].pin));
        }

        rt_kprintf("\r\n");
        rt_thread_mdelay(500);
    }
}
