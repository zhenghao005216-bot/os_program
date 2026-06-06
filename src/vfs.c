#include "vfs.h"
#include "common.h"

#define VFS_BLOCK_SIZE 32
#define VFS_BLOCK_COUNT 64
#define VFS_MAX_FILES 16
#define VFS_MAX_FILE_BLOCKS 16
#define VFS_MAX_NAME 32
#define VFS_MAX_CONTENT (VFS_BLOCK_SIZE * VFS_MAX_FILE_BLOCKS)

typedef struct {
    char name[VFS_MAX_NAME];
    int size;
    int block_count;
    int blocks[VFS_MAX_FILE_BLOCKS];
    int used;
} FileEntry;

typedef struct {
    unsigned char data[VFS_BLOCK_COUNT][VFS_BLOCK_SIZE];
    int bitmap[VFS_BLOCK_COUNT];
    FileEntry files[VFS_MAX_FILES];
} VirtualFileSystem;

static void vfs_init(VirtualFileSystem *fs)
{
    memset(fs, 0, sizeof(*fs));
}

static int find_file(VirtualFileSystem *fs, const char *name)
{
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (fs->files[i].used && strcmp(fs->files[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

static int find_free_entry(VirtualFileSystem *fs)
{
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (!fs->files[i].used) {
            return i;
        }
    }
    return -1;
}

static int free_block_count(VirtualFileSystem *fs)
{
    int count = 0;
    for (int i = 0; i < VFS_BLOCK_COUNT; i++) {
        if (!fs->bitmap[i]) {
            count++;
        }
    }
    return count;
}

static void release_file_blocks(VirtualFileSystem *fs, FileEntry *file)
{
    for (int i = 0; i < file->block_count; i++) {
        int block = file->blocks[i];
        fs->bitmap[block] = 0;
        memset(fs->data[block], 0, VFS_BLOCK_SIZE);
    }
    file->block_count = 0;
    file->size = 0;
}

static int allocate_blocks(VirtualFileSystem *fs, FileEntry *file, int needed)
{
    file->block_count = 0;
    for (int i = 0; i < VFS_BLOCK_COUNT && file->block_count < needed; i++) {
        if (!fs->bitmap[i]) {
            fs->bitmap[i] = 1;
            file->blocks[file->block_count++] = i;
        }
    }

    if (file->block_count != needed) {
        release_file_blocks(fs, file);
        return 0;
    }
    return 1;
}

static void write_file_content(VirtualFileSystem *fs, FileEntry *file, const char *content)
{
    int remaining = file->size;
    int offset = 0;
    for (int i = 0; i < file->block_count; i++) {
        int block = file->blocks[i];
        int bytes = remaining < VFS_BLOCK_SIZE ? remaining : VFS_BLOCK_SIZE;
        memset(fs->data[block], 0, VFS_BLOCK_SIZE);
        memcpy(fs->data[block], content + offset, (size_t)bytes);
        offset += bytes;
        remaining -= bytes;
    }
}

static void print_bitmap(VirtualFileSystem *fs)
{
    puts("\n空闲空间位图(1=占用, 0=空闲):");
    for (int i = 0; i < VFS_BLOCK_COUNT; i++) {
        printf("%d", fs->bitmap[i]);
        if ((i + 1) % 8 == 0) {
            printf(" ");
        }
        if ((i + 1) % 32 == 0) {
            puts("");
        }
    }
    printf("空闲块数: %d/%d\n", free_block_count(fs), VFS_BLOCK_COUNT);
}

static void list_files(VirtualFileSystem *fs)
{
    puts("\n文件名                          大小    块号");
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (!fs->files[i].used) {
            continue;
        }
        printf("%-30s %-7d ", fs->files[i].name, fs->files[i].size);
        for (int j = 0; j < fs->files[i].block_count; j++) {
            printf("%d ", fs->files[i].blocks[j]);
        }
        puts("");
    }
}

static void create_file(VirtualFileSystem *fs)
{
    char name[VFS_MAX_NAME];
    int entry;

    read_string("文件名: ", name, sizeof(name));
    if (name[0] == '\0') {
        puts("创建失败：文件名不能为空。");
        return;
    }
    if (find_file(fs, name) != -1) {
        puts("创建失败：文件已存在。");
        return;
    }
    entry = find_free_entry(fs);
    if (entry == -1) {
        puts("创建失败：目录项已满。");
        return;
    }

    fs->files[entry].used = 1;
    fs->files[entry].size = 0;
    fs->files[entry].block_count = 0;
    snprintf(fs->files[entry].name, sizeof(fs->files[entry].name), "%s", name);
    puts("创建成功。");
}

static void write_file(VirtualFileSystem *fs)
{
    char name[VFS_MAX_NAME];
    char content[VFS_MAX_CONTENT + 1];
    int index;
    int size;
    int needed;
    int available;

    read_string("文件名: ", name, sizeof(name));
    index = find_file(fs, name);
    if (index == -1) {
        puts("写入失败：文件不存在。");
        return;
    }

    read_string("写入内容(覆盖原内容，最长512字节): ", content, sizeof(content));
    size = (int)strlen(content);
    needed = (size + VFS_BLOCK_SIZE - 1) / VFS_BLOCK_SIZE;
    available = free_block_count(fs) + fs->files[index].block_count;

    if (needed > VFS_MAX_FILE_BLOCKS || needed > available) {
        puts("写入失败：空闲空间不足或超过单文件最大块数。");
        return;
    }

    release_file_blocks(fs, &fs->files[index]);
    if (!allocate_blocks(fs, &fs->files[index], needed)) {
        puts("写入失败：块分配失败。");
        return;
    }
    fs->files[index].size = size;
    write_file_content(fs, &fs->files[index], content);
    puts("写入成功。");
    list_files(fs);
}

static void read_file(VirtualFileSystem *fs)
{
    char name[VFS_MAX_NAME];
    int index;
    int remaining;

    read_string("文件名: ", name, sizeof(name));
    index = find_file(fs, name);
    if (index == -1) {
        puts("读取失败：文件不存在。");
        return;
    }

    remaining = fs->files[index].size;
    printf("文件内容: ");
    for (int i = 0; i < fs->files[index].block_count; i++) {
        int block = fs->files[index].blocks[i];
        int bytes = remaining < VFS_BLOCK_SIZE ? remaining : VFS_BLOCK_SIZE;
        for (int j = 0; j < bytes; j++) {
            putchar(fs->data[block][j]);
        }
        remaining -= bytes;
    }
    puts("");
}

static void delete_file(VirtualFileSystem *fs)
{
    char name[VFS_MAX_NAME];
    int index;

    read_string("文件名: ", name, sizeof(name));
    index = find_file(fs, name);
    if (index == -1) {
        puts("删除失败：文件不存在。");
        return;
    }
    release_file_blocks(fs, &fs->files[index]);
    memset(&fs->files[index], 0, sizeof(fs->files[index]));
    puts("删除成功。");
    print_bitmap(fs);
}

void vfs_menu(void)
{
    VirtualFileSystem fs;
    vfs_init(&fs);

    puts("\n单位说明: 文件系统实验使用内存模拟磁盘，块大小固定为 32 字节，共 64 块。");
    puts("写文件时直接输入文本内容，系统会自动按块分配空间。");

    for (;;) {
        puts("\n====== 简易文件系统 ======");
        puts("1. 创建文件");
        puts("2. 写文件");
        puts("3. 读文件");
        puts("4. 删除文件");
        puts("5. 查看目录");
        puts("6. 查看空闲空间位图");
        puts("0. 返回主菜单");
        switch (read_int("请选择操作: ", 0, 6)) {
        case 1:
            create_file(&fs);
            break;
        case 2:
            write_file(&fs);
            break;
        case 3:
            read_file(&fs);
            break;
        case 4:
            delete_file(&fs);
            break;
        case 5:
            list_files(&fs);
            break;
        case 6:
            print_bitmap(&fs);
            break;
        case 0:
            return;
        default:
            break;
        }
    }
}
