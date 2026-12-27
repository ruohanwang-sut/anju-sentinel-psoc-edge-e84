#include <rtthread.h>
#include <rtdevice.h>
#include <board.h>

struct input_pin
{
    const char *name;
    rt_base_t pin;
};

static const struct input_pin pins[] =
{
    {"P07/GPIO11", GET_PIN(11, 1)},
    {"P11/GPIO10", GET_PIN(11, 3)},
    {"P12/GPIO15", GET_PIN(14, 7)},
    {"P13/GPIO9",  GET_PIN(11, 5)},
    {"P15/GPIO8",  GET_PIN(11, 7)},
    {"P16/GPIO14", GET_PIN(14, 6)},
    {"P18/GPIO13", GET_PIN(10, 5)},
    {"P22/GPIO12", GET_PIN(10, 7)},

    {"P29/GPIO3",  GET_PIN(13, 4)},
    {"P31/GPIO18", GET_PIN(21, 4)},
    {"P32/GPIO19", GET_PIN(0, 0)},
    {"P33/GPIO1",  GET_PIN(13, 6)},
    {"P35/GPIO0",  GET_PIN(13, 7)},
    {"P36/GPIO6",  GET_PIN(3, 0)},
    {"P37/GPIO16", GET_PIN(8, 2)},
    {"P38/GPIO5",  GET_PIN(3, 1)},
    {"P40/GPIO4",  GET_PIN(13, 3)},
};

int main(void)
{
    unsigned int i;
    unsigned int tick = 0;

    rt_kprintf("\r\nCN5 INPUT_PULLDOWN scan start\r\n");
    rt_kprintf("Unplug relay/RGB/sound/DHT signal wires first. Keep only KY-004 + to 3.3V and - to GND.\r\n");
    rt_kprintf("A usable key pin should be 0 when KY-004 S is not connected, and become 1 when S is connected and pressed.\r\n");

    for (i = 0; i < sizeof(pins) / sizeof(pins[0]); i++)
    {
        rt_pin_mode(pins[i].pin, PIN_MODE_INPUT_PULLDOWN);
    }

    while (1)
    {
        rt_kprintf("\r\n[%u]\r\n", tick++);

        for (i = 0; i < sizeof(pins) / sizeof(pins[0]); i++)
        {
            rt_kprintf("%s=%d  ", pins[i].name, rt_pin_read(pins[i].pin));

            if ((i % 4) == 3)
            {
                rt_kprintf("\r\n");
            }
        }

        rt_kprintf("\r\n");
        rt_thread_mdelay(800);
    }
}
