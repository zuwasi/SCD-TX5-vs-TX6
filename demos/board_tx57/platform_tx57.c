/* QEMU virt board support for Express Logic ThreadX 5.7 (RV32IMA, GCC) */
#include <stdint.h>
#include <stddef.h>
#include "tx_api.h"
#include "platform.h"

/* QEMU virt MMIO addresses */
#define QEMU_UART0_BASE         0x10000000UL
#define QEMU_SIFIVE_TEST_BASE   0x00100000UL
#define SIFIVE_FINISHER_PASS    0x00005555UL
#define SIFIVE_FINISHER_FAIL    0x00003333UL

#define UART_REG(off)           (*(volatile uint8_t *)(QEMU_UART0_BASE + (off)))
#define UART_THR                0U
#define UART_IER                1U
#define UART_FCR                2U
#define UART_LCR                3U
#define UART_LSR                5U
#define UART_LSR_TX_IDLE        (1U << 5)

/* QEMU virt CLINT runs at 10 MHz -> 100,000 cycles = 10 ms tick (100 Hz) */
UINT _systick_increment = 100000U;

static void uart_init_qemu(void)
{
    UART_REG(UART_IER) = 0x00U;
    UART_REG(UART_LCR) = 0x80U;
    UART_REG(0U)       = 0x03U;
    UART_REG(1U)       = 0x00U;
    UART_REG(UART_LCR) = 0x03U;
    UART_REG(UART_FCR) = 0x07U;
}

static void uart_putc_raw(char ch)
{
    while ((UART_REG(UART_LSR) & UART_LSR_TX_IDLE) == 0U)
    {
    }
    UART_REG(UART_THR) = (uint8_t)ch;
}

void platform_puts(const char *s)
{
    while (*s != '\0')
    {
        uart_putc_raw(*s++);
    }
    uart_putc_raw('\n');
}

static void print_u32(uint32_t v)
{
    char buf[12];
    int  i = 0;

    if (v == 0U)
    {
        uart_putc_raw('0');
        return;
    }
    while (v > 0U)
    {
        buf[i++] = (char)('0' + (v % 10U));
        v /= 10U;
    }
    while (i > 0)
    {
        uart_putc_raw(buf[--i]);
    }
}

void platform_print_kv(const char *key, uint32_t value)
{
    const char *p = key;
    while (*p != '\0')
    {
        uart_putc_raw(*p++);
    }
    uart_putc_raw(':');
    uart_putc_raw(' ');
    print_u32(value);
    uart_putc_raw('\n');
}

void platform_print_banner(void)
{
    const char *p = "Kernel: ";
    while (*p != '\0')
    {
        uart_putc_raw(*p++);
    }
    platform_puts(_tx_version_id);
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

/* Required by TX 5.7 tx_initialize_low_level.S */
void _tx_external_interrupt(int irq)
{
    (void)irq;
}

void _tx_software_interrupt(void)
{
}

int main(void)
{
    uart_init_qemu();
    tx_kernel_enter();
    return 0;
}
