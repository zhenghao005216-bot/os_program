#include "memory.h"
#include "common.h"

#define MAX_BLOCKS 64
#define MAX_REFS 128
#define MAX_FRAMES 16

typedef struct {
    int start;
    int size;
    int pid;
    int free;
} Block;

static void print_blocks(Block blocks[], int count)
{
    puts("\n起址    大小    状态");
    for (int i = 0; i < count; i++) {
        if (blocks[i].free) {
            printf("%-7d %-7d 空闲\n", blocks[i].start, blocks[i].size);
        } else {
            printf("%-7d %-7d P%d\n", blocks[i].start, blocks[i].size, blocks[i].pid);
        }
    }
}

static void merge_free_blocks(Block blocks[], int *count)
{
    int i = 0;
    while (i < *count - 1) {
        if (blocks[i].free && blocks[i + 1].free) {
            blocks[i].size += blocks[i + 1].size;
            for (int j = i + 1; j < *count - 1; j++) {
                blocks[j] = blocks[j + 1];
            }
            (*count)--;
        } else {
            i++;
        }
    }
}

static void allocate_partition(Block blocks[], int *count, int best_fit)
{
    int pid = read_int("进程号: ", 1, 100000);
    int size = read_int("申请内存大小(KB，示例: 256 表示 256KB): ", 1, 100000000);
    int selected = -1;

    for (int i = 0; i < *count; i++) {
        if (!blocks[i].free || blocks[i].size < size) {
            continue;
        }
        if (selected == -1 ||
            (!best_fit) ||
            (best_fit && blocks[i].size < blocks[selected].size)) {
            selected = i;
            if (!best_fit) {
                break;
            }
        }
    }

    if (selected == -1) {
        puts("分配失败：没有足够大的连续空闲分区。");
        return;
    }

    if (blocks[selected].size == size) {
        blocks[selected].free = 0;
        blocks[selected].pid = pid;
    } else {
        if (*count >= MAX_BLOCKS) {
            puts("分配失败：分区表已满。");
            return;
        }
        for (int i = *count; i > selected + 1; i--) {
            blocks[i] = blocks[i - 1];
        }
        blocks[selected + 1].start = blocks[selected].start + size;
        blocks[selected + 1].size = blocks[selected].size - size;
        blocks[selected + 1].pid = -1;
        blocks[selected + 1].free = 1;
        blocks[selected].size = size;
        blocks[selected].pid = pid;
        blocks[selected].free = 0;
        (*count)++;
    }
    puts("分配成功。");
    print_blocks(blocks, *count);
}

static void free_partition(Block blocks[], int *count)
{
    int pid = read_int("释放进程号: ", 1, 100000);
    for (int i = 0; i < *count; i++) {
        if (!blocks[i].free && blocks[i].pid == pid) {
            blocks[i].free = 1;
            blocks[i].pid = -1;
            merge_free_blocks(blocks, count);
            puts("释放成功。");
            print_blocks(blocks, *count);
            return;
        }
    }
    puts("释放失败：未找到该进程占用的分区。");
}

static void partition_menu(void)
{
    Block blocks[MAX_BLOCKS];
    int count = 1;
    int total;

    puts("\n单位说明: 动态分区实验统一使用 KB。");
    puts("示例: 1024 表示 1MB，1048576 表示 1GB，10485760 表示 10GB。");
    total = read_int("内存总容量(KB，建议课堂测试输入 1024 或 4096): ", 1, 100000000);

    blocks[0].start = 0;
    blocks[0].size = total;
    blocks[0].pid = -1;
    blocks[0].free = 1;

    for (;;) {
        puts("\n====== 动态分区管理 ======");
        puts("1. 首次适应 FF 分配");
        puts("2. 最佳适应 BF 分配");
        puts("3. 回收分区");
        puts("4. 查看分区表");
        puts("0. 返回");
        switch (read_int("请选择操作: ", 0, 4)) {
        case 1:
            allocate_partition(blocks, &count, 0);
            break;
        case 2:
            allocate_partition(blocks, &count, 1);
            break;
        case 3:
            free_partition(blocks, &count);
            break;
        case 4:
            print_blocks(blocks, count);
            break;
        case 0:
            return;
        default:
            break;
        }
    }
}

static int find_page(const int frames[], int frame_count, int page)
{
    for (int i = 0; i < frame_count; i++) {
        if (frames[i] == page) {
            return i;
        }
    }
    return -1;
}

static void print_frames(const int frames[], int frame_count)
{
    printf("页框: ");
    for (int i = 0; i < frame_count; i++) {
        if (frames[i] == -1) {
            printf("[ ] ");
        } else {
            printf("[%d] ", frames[i]);
        }
    }
}

static void run_fifo(int refs[], int ref_count, int frame_count)
{
    int frames[MAX_FRAMES];
    int faults = 0;
    int next = 0;

    for (int i = 0; i < frame_count; i++) {
        frames[i] = -1;
    }

    puts("\nFIFO 页面置换:");
    for (int i = 0; i < ref_count; i++) {
        int hit = find_page(frames, frame_count, refs[i]) != -1;
        if (!hit) {
            frames[next] = refs[i];
            next = (next + 1) % frame_count;
            faults++;
        }
        printf("访问 %-4d ", refs[i]);
        print_frames(frames, frame_count);
        printf("%s\n", hit ? "命中" : "缺页");
    }
    printf("缺页次数: %d, 缺页率: %.2f%%\n", faults, faults * 100.0 / ref_count);
}

static void run_lru(int refs[], int ref_count, int frame_count)
{
    int frames[MAX_FRAMES];
    int last_used[MAX_FRAMES];
    int faults = 0;

    for (int i = 0; i < frame_count; i++) {
        frames[i] = -1;
        last_used[i] = -1;
    }

    puts("\nLRU 页面置换:");
    for (int i = 0; i < ref_count; i++) {
        int pos = find_page(frames, frame_count, refs[i]);
        int hit = pos != -1;
        if (hit) {
            last_used[pos] = i;
        } else {
            int replace = -1;
            for (int j = 0; j < frame_count; j++) {
                if (frames[j] == -1) {
                    replace = j;
                    break;
                }
                if (replace == -1 || last_used[j] < last_used[replace]) {
                    replace = j;
                }
            }
            frames[replace] = refs[i];
            last_used[replace] = i;
            faults++;
        }
        printf("访问 %-4d ", refs[i]);
        print_frames(frames, frame_count);
        printf("%s\n", hit ? "命中" : "缺页");
    }
    printf("缺页次数: %d, 缺页率: %.2f%%\n", faults, faults * 100.0 / ref_count);
}

static void paging_menu(void)
{
    int refs[MAX_REFS];
    puts("\n单位说明: 页面置换实验输入的是页框个数和页面号，不需要输入 KB/GB。");
    puts("示例引用串: 7 0 1 2 0 3 0 4 2 3 0 0，页框数可输入 3。");
    int frame_count = read_int("物理页框数(1-16，示例: 3): ", 1, MAX_FRAMES);
    int ref_count = read_int("页面访问序列长度(1-128，示例: 12): ", 1, MAX_REFS);

    for (int i = 0; i < ref_count; i++) {
        char prompt[64];
        snprintf(prompt, sizeof(prompt), "第 %d 个页面号(非负整数，例如 0、1、7): ", i + 1);
        refs[i] = read_int(prompt, 0, 100000);
    }

    for (;;) {
        puts("\n====== 页面置换 ======");
        puts("1. FIFO");
        puts("2. LRU");
        puts("3. 同时运行 FIFO 与 LRU");
        puts("0. 返回");
        switch (read_int("请选择算法: ", 0, 3)) {
        case 1:
            run_fifo(refs, ref_count, frame_count);
            break;
        case 2:
            run_lru(refs, ref_count, frame_count);
            break;
        case 3:
            run_fifo(refs, ref_count, frame_count);
            run_lru(refs, ref_count, frame_count);
            break;
        case 0:
            return;
        default:
            break;
        }
    }
}

void memory_menu(void)
{
    for (;;) {
        puts("\n====== 内存管理 ======");
        puts("1. 动态分区管理 FF/BF");
        puts("2. 页面置换 FIFO/LRU");
        puts("0. 返回主菜单");
        switch (read_int("请选择实验: ", 0, 2)) {
        case 1:
            partition_menu();
            break;
        case 2:
            paging_menu();
            break;
        case 0:
            return;
        default:
            break;
        }
    }
}
