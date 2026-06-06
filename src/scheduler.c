#include "scheduler.h"
#include "common.h"

#define MAX_PROC 32
#define MAX_EVENTS 512

typedef struct {
    int pid;
    int arrival;
    int burst;
    int priority;
    int remaining;
    int completion;
    int turnaround;
    int waiting;
    int done;
} Process;

typedef struct {
    int pid;
    int start;
    int end;
} RunEvent;

static void input_processes(Process processes[], int *count)
{
    puts("\n单位说明: 调度实验的时间为抽象时间片/时间单位，可理解为 ms 或 tick。");
    puts("示例: 到达时间 0，服务时间 5，优先级 1。优先级数值越小表示越高。");
    int n = read_int("进程数量(1-32，示例: 3): ", 1, MAX_PROC);
    for (int i = 0; i < n; i++) {
        processes[i].pid = i + 1;
        printf("\nP%d:\n", i + 1);
        processes[i].arrival = read_int("  到达时间(时间单位，示例: 0): ", 0, 100000);
        processes[i].burst = read_int("  服务时间/运行时长(时间单位，示例: 5): ", 1, 100000);
        processes[i].priority = read_int("  优先级(数值越小越高，示例: 1): ", 0, 100000);
        processes[i].remaining = processes[i].burst;
        processes[i].completion = 0;
        processes[i].turnaround = 0;
        processes[i].waiting = 0;
        processes[i].done = 0;
    }
    *count = n;
}

static void add_event(RunEvent events[], int *event_count, int pid, int start, int end)
{
    if (start == end) {
        return;
    }
    if (*event_count > 0) {
        RunEvent *last = &events[*event_count - 1];
        if (last->pid == pid && last->end == start) {
            last->end = end;
            return;
        }
    }
    if (*event_count < MAX_EVENTS) {
        events[*event_count].pid = pid;
        events[*event_count].start = start;
        events[*event_count].end = end;
        (*event_count)++;
    }
}

static void finalize_stats(Process processes[], int n)
{
    for (int i = 0; i < n; i++) {
        processes[i].turnaround = processes[i].completion - processes[i].arrival;
        processes[i].waiting = processes[i].turnaround - processes[i].burst;
    }
}

static void print_result(const char *name, Process processes[], int n, RunEvent events[], int event_count)
{
    double total_turnaround = 0.0;
    double total_waiting = 0.0;

    puts("");
    printf("算法: %s\n", name);
    puts("运行顺序:");
    for (int i = 0; i < event_count; i++) {
        printf("  [%d, %d) P%d\n", events[i].start, events[i].end, events[i].pid);
    }

    puts("\nPID  到达  服务  优先级  完成  周转  等待");
    for (int i = 0; i < n; i++) {
        total_turnaround += processes[i].turnaround;
        total_waiting += processes[i].waiting;
        printf("P%-3d %-5d %-5d %-7d %-5d %-5d %-5d\n",
               processes[i].pid,
               processes[i].arrival,
               processes[i].burst,
               processes[i].priority,
               processes[i].completion,
               processes[i].turnaround,
               processes[i].waiting);
    }
    printf("平均周转时间: %.2f\n", total_turnaround / n);
    printf("平均等待时间: %.2f\n", total_waiting / n);
}

static int earliest_undone_arrival(const Process processes[], int n)
{
    int earliest = 1000000000;
    for (int i = 0; i < n; i++) {
        if (!processes[i].done && processes[i].arrival < earliest) {
            earliest = processes[i].arrival;
        }
    }
    return earliest;
}

static void run_non_preemptive(Process original[], int n, const char *name, int mode)
{
    Process processes[MAX_PROC];
    RunEvent events[MAX_EVENTS];
    int event_count = 0;
    int time = 0;
    int finished = 0;

    memcpy(processes, original, sizeof(Process) * n);

    while (finished < n) {
        int selected = -1;
        for (int i = 0; i < n; i++) {
            if (processes[i].done || processes[i].arrival > time) {
                continue;
            }
            if (selected == -1) {
                selected = i;
                continue;
            }
            if (mode == 0) {
                if (processes[i].arrival < processes[selected].arrival ||
                    (processes[i].arrival == processes[selected].arrival &&
                     processes[i].pid < processes[selected].pid)) {
                    selected = i;
                }
            } else if (mode == 1) {
                if (processes[i].burst < processes[selected].burst ||
                    (processes[i].burst == processes[selected].burst &&
                     processes[i].arrival < processes[selected].arrival)) {
                    selected = i;
                }
            } else {
                if (processes[i].priority < processes[selected].priority ||
                    (processes[i].priority == processes[selected].priority &&
                     processes[i].arrival < processes[selected].arrival)) {
                    selected = i;
                }
            }
        }

        if (selected == -1) {
            time = earliest_undone_arrival(processes, n);
            continue;
        }

        add_event(events, &event_count, processes[selected].pid, time, time + processes[selected].burst);
        time += processes[selected].burst;
        processes[selected].completion = time;
        processes[selected].done = 1;
        finished++;
    }

    finalize_stats(processes, n);
    print_result(name, processes, n, events, event_count);
}

static int queue_contains(const int queue[], int head, int tail, int value)
{
    for (int i = head; i < tail; i++) {
        if (queue[i % MAX_EVENTS] == value) {
            return 1;
        }
    }
    return 0;
}

static void enqueue_arrivals(Process processes[], int n, int time, int queue[], int head, int *tail, int skip)
{
    for (int i = 0; i < n; i++) {
        if (i == skip) {
            continue;
        }
        if (!processes[i].done && processes[i].arrival <= time && processes[i].remaining > 0 &&
            !queue_contains(queue, head, *tail, i)) {
            queue[*tail % MAX_EVENTS] = i;
            (*tail)++;
        }
    }
}

static void run_rr(Process original[], int n)
{
    Process processes[MAX_PROC];
    RunEvent events[MAX_EVENTS];
    int queue[MAX_EVENTS];
    int event_count = 0;
    int head = 0;
    int tail = 0;
    int time = 0;
    int finished = 0;
    int quantum = read_int("时间片大小(时间单位，示例: 2): ", 1, 100000);

    memcpy(processes, original, sizeof(Process) * n);

    while (finished < n) {
        enqueue_arrivals(processes, n, time, queue, head, &tail, -1);
        if (head == tail) {
            time = earliest_undone_arrival(processes, n);
            enqueue_arrivals(processes, n, time, queue, head, &tail, -1);
        }

        int idx = queue[head % MAX_EVENTS];
        int run_time = processes[idx].remaining < quantum ? processes[idx].remaining : quantum;
        head++;

        add_event(events, &event_count, processes[idx].pid, time, time + run_time);
        time += run_time;
        processes[idx].remaining -= run_time;

        enqueue_arrivals(processes, n, time, queue, head, &tail, idx);
        if (processes[idx].remaining == 0) {
            processes[idx].completion = time;
            processes[idx].done = 1;
            finished++;
        } else {
            queue[tail % MAX_EVENTS] = idx;
            tail++;
        }
    }

    finalize_stats(processes, n);
    print_result("时间片轮转 RR", processes, n, events, event_count);
}

void scheduler_menu(void)
{
    Process processes[MAX_PROC];
    int count = 0;

    puts("\n====== 处理机调度 ======");
    input_processes(processes, &count);

    for (;;) {
        puts("\n1. FCFS 先来先服务");
        puts("2. SJF 短作业优先");
        puts("3. RR 时间片轮转");
        puts("4. 优先级调度");
        puts("5. 运行全部算法");
        puts("0. 返回主菜单");
        switch (read_int("请选择调度算法: ", 0, 5)) {
        case 1:
            run_non_preemptive(processes, count, "先来先服务 FCFS", 0);
            break;
        case 2:
            run_non_preemptive(processes, count, "短作业优先 SJF", 1);
            break;
        case 3:
            run_rr(processes, count);
            break;
        case 4:
            run_non_preemptive(processes, count, "优先级调度", 2);
            break;
        case 5:
            run_non_preemptive(processes, count, "先来先服务 FCFS", 0);
            run_non_preemptive(processes, count, "短作业优先 SJF", 1);
            run_rr(processes, count);
            run_non_preemptive(processes, count, "优先级调度", 2);
            break;
        case 0:
            return;
        default:
            break;
        }
    }
}
