#ifndef OS_LAB_COMMON_H
#define OS_LAB_COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ARRAY_LEN(a) ((int)(sizeof(a) / sizeof((a)[0])))

int read_int(const char *prompt, int min_value, int max_value);
void read_string(const char *prompt, char *buffer, size_t size);
void clear_input(void);
void init_console_encoding(void);
int os_printf(const char *format, ...);
int os_puts(const char *text);

#ifndef OS_LAB_COMMON_IMPLEMENTATION
#define printf os_printf
#define puts os_puts
#endif

#endif
