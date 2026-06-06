#define OS_LAB_COMMON_IMPLEMENTATION
#include "common.h"

#include <stdarg.h>
#include <locale.h>

#ifdef _WIN32
#include <windows.h>
#endif

void init_console_encoding(void)
{
    setlocale(LC_ALL, "");
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

static int write_utf8_text(const char *text)
{
#ifdef _WIN32
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;

    if (output != INVALID_HANDLE_VALUE && GetConsoleMode(output, &mode)) {
        int wide_len = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
        if (wide_len > 0) {
            WCHAR *wide = (WCHAR *)malloc((size_t)wide_len * sizeof(WCHAR));
            if (wide != NULL) {
                DWORD written = 0;
                MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, wide_len);
                WriteConsoleW(output, wide, (DWORD)(wide_len - 1), &written, NULL);
                free(wide);
                return (int)written;
            }
        }
    }
#endif
    fputs(text, stdout);
    return (int)strlen(text);
}

int os_printf(const char *format, ...)
{
    va_list args;
    va_list copy;
    int needed;
    char stack_buffer[1024];
    char *buffer = stack_buffer;
    int result;

    va_start(args, format);
    va_copy(copy, args);
    needed = vsnprintf(stack_buffer, sizeof(stack_buffer), format, args);
    va_end(args);

    if (needed < 0) {
        va_end(copy);
        return needed;
    }

    if ((size_t)needed >= sizeof(stack_buffer)) {
        buffer = (char *)malloc((size_t)needed + 1);
        if (buffer == NULL) {
            va_end(copy);
            return -1;
        }
        vsnprintf(buffer, (size_t)needed + 1, format, copy);
    }
    va_end(copy);

    result = write_utf8_text(buffer);
    if (buffer != stack_buffer) {
        free(buffer);
    }
    return result;
}

int os_puts(const char *text)
{
    int written = write_utf8_text(text);
    written += write_utf8_text("\n");
    return written;
}

void clear_input(void)
{
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {
    }
}

int read_int(const char *prompt, int min_value, int max_value)
{
    int value;
    int scanned;

    for (;;) {
        os_printf("%s", prompt);
        scanned = scanf("%d", &value);
        if (scanned == EOF) {
            os_puts("\n输入结束，程序退出。");
            exit(0);
        }
        if (scanned == 1 && value >= min_value && value <= max_value) {
            clear_input();
            return value;
        }
        os_printf("输入无效，请输入 [%d, %d] 范围内的整数。\n", min_value, max_value);
        clear_input();
    }
}

void read_string(const char *prompt, char *buffer, size_t size)
{
    os_printf("%s", prompt);
    if (fgets(buffer, (int)size, stdin) == NULL) {
        buffer[0] = '\0';
        return;
    }
    buffer[strcspn(buffer, "\n")] = '\0';
}
