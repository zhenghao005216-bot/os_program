#include "common.h"
#include "advanced.h"
#include "memory.h"
#include "scheduler.h"
#include "sync_demo.h"
#include "vfs.h"

static void print_menu(void)
{
    puts("\n====== 操作系统基础实验 ======");
    puts("1. 处理机调度");
    puts("2. 内存管理");
    puts("3. 进程同步与并发控制");
    puts("4. 文件系统");
    puts("5. 综合探索与创新实验");
    puts("0. 退出");
}

int main(void)
{
    init_console_encoding();

    for (;;) {
        print_menu();
        switch (read_int("请选择实验模块: ", 0, 5)) {
        case 1:
            scheduler_menu();
            break;
        case 2:
            memory_menu();
            break;
        case 3:
            sync_menu();
            break;
        case 4:
            vfs_menu();
            break;
        case 5:
            advanced_menu();
            break;
        case 0:
            puts("已退出。");
            return 0;
        default:
            break;
        }
    }
}
