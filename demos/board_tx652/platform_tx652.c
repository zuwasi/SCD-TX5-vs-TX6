/* QEMU virt board adapter for Eclipse ThreadX 6.5.2 (RV32IMA, GCC) */
#include <stdint.h>
#include "tx_api.h"
#include "uart.h"
#include "platform.h"

#define QEMU_SIFIVE_TEST_BASE   0x00100000UL
#define SIFIVE_FINISHER_PASS    0x00005555UL
#define SIFIVE_FINISHER_FAIL    0x00003333UL

void platform_puts(const char *s)
{
    uart_puts(s);
}

static void print_u32(uint32_t v)
{
    char buf[12];
    int  i = 0;

    if (v == 0U)
    {
        uart_putc('0');
        return;
    }
    while (v > 0U)
    {
        buf[i++] = (char)('0' + (v % 10U));
        v /= 10U;
    }
    while (i > 0)
    {
        uart_putc(buf[--i]);
    }
}

void platform_print_kv(const char *key, uint32_t value)
{
    const char *p = key;
    while (*p != '\0')
    {
        uart_putc(*p++);
    }
    uart_putc(':');
    uart_putc(' ');
    print_u32(value);
    uart_putc('\n');
}

void platform_print_banner(void)
{
    const char *p = "Kernel: ";
    while (*p != '\0')
    {
        uart_putc(*p++);
    }
    uart_puts(_tx_version_id);
}

void platform_shutdown(uint32_t exit_code)
{
    volatile uint32_t *finisher = (volatile uint32_t *)QEMU_SIFIVE_TEST_BASE;
    if (exit_code == 0U)
    {
        *finisher = SIFIVE_FINISHER_PASS;
    }
    else
    {
        *finisher = ((exit_code & 0xFFFFU) << 16) | SIFIVE_FINISHER_FAIL;
    }
    for (;;)
    {
        __asm__ volatile ("wfi");
    }
}

int main(void)
{
    tx_kernel_enter();
    return 0;
}
