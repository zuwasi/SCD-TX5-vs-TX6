#ifndef SCD_DEMO_PLATFORM_H
#define SCD_DEMO_PLATFORM_H

#include <stdint.h>

/* Board-provided UART and QEMU virt lifecycle helpers.
 * Keeping these 4 tiny primitives out of demo_app.c lets the exact same
 * demo_app.c compile and run unchanged on ThreadX 5.7 and ThreadX 6.5.2. */
void platform_puts(const char *s);
void platform_print_kv(const char *key, uint32_t value);
void platform_print_banner(void);
void platform_shutdown(uint32_t exit_code);

#endif /* SCD_DEMO_PLATFORM_H */
