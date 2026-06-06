#include "advanced.h"
#include "common.h"

#include <pthread.h>
#include <time.h>

#define ADV_MAX_PROC 64
#define ADV_MAX_EVENTS 2048
#define ADV_MAX_TASKS 16
#define ADV_MAX_JOBS 512
#define ADV_MAX_THREADS 16

typedef struct {
    int pid;
    int arrival;
    int burst;
    int priority;
    int remaining;
    int completion;
    int done;
} AdvProcess;

typedef struct {
    int pid;
    int start;
    int end;
} AdvEvent;

typedef struct {
    double avg_turnaround;
    double avg_waiting;
    double cpu_utilization;
    int makespan;
} SchedMetric;

static void add_adv_event(AdvEvent events[], int *event_count, int pid, int start, int end)
{
    if (start == end) {
        return;
    }
    if (*event_count > 0 && events[*event_count - 1].pid == pid &&
        events[*event_count - 1].end == start) {
        events[*event_count - 1].end = end;
        return;
    }
    if (*event_count < ADV_MAX_EVENTS) {
        events[*event_count].pid = pid;
        events[*event_count].start = start;
        events[*event_count].end = end;
        (*event_count)++;
    }
}

static void input_adv_processes(AdvProcess processes[], int *count)
{
    puts("\n单位说明: 扩展调度实验的时间为抽象时间单位，可理解为 ms 或 tick。");
    puts("示例: 到达时间 0，服务时间 8，静态优先级 4。");
    int n = read_int("进程数量(1-64，示例: 4): ", 1, ADV_MAX_PROC);
    for (int i = 0; i < n; i++) {
        processes[i].pid = i + 1;
        printf("\nP%d:\n", i + 1);
        processes[i].arrival = read_int("  到达时间(时间单位，示例: 0): ", 0, 100000);
        processes[i].burst = read_int("  服务时间/运行时长(时间单位，示例: 8): ", 1, 100000);
        processes[i].priority = read_int("  静态优先级(数值越小越高，示例: 4): ", 0, 100000);
        processes[i].remaining = processes[i].burst;
        processes[i].completion = 0;
        processes[i].done = 0;
    }
    *count = n;
}

static int earliest_pending_arrival(const AdvProcess processes[], int n)
{
    int earliest = 1000000000;
    for (int i = 0; i < n; i++) {
        if (!processes[i].done && processes[i].arrival < earliest) {
            earliest = processes[i].arrival;
        }
    }
    return earliest;
}

static void print_adv_result(const char *name, AdvProcess processes[], int n,
                             AdvEvent events[], int event_count)
{
    double total_turnaround = 0.0;
    double total_waiting = 0.0;

    printf("\n算法: %s\n", name);
    puts("运行顺序:");
    for (int i = 0; i < event_count; i++) {
        printf("  [%d, %d) P%d\n", events[i].start, events[i].end, events[i].pid);
    }

    puts("\nPID  到达  服务  完成  周转  等待");
    for (int i = 0; i < n; i++) {
        int turnaround = processes[i].completion - processes[i].arrival;
        int waiting = turnaround - processes[i].burst;
        total_turnaround += turnaround;
        total_waiting += waiting;
        printf("P%-3d %-5d %-5d %-5d %-5d %-5d\n",
               processes[i].pid,
               processes[i].arrival,
               processes[i].burst,
               processes[i].completion,
               turnaround,
               waiting);
    }
    printf("平均周转时间: %.2f\n", total_turnaround / n);
    printf("平均等待时间: %.2f\n", total_waiting / n);
}

static void run_hrrn(AdvProcess original[], int n)
{
    AdvProcess processes[ADV_MAX_PROC];
    AdvEvent events[ADV_MAX_EVENTS];
    int event_count = 0;
    int time = 0;
    int finished = 0;

    memcpy(processes, original, sizeof(AdvProcess) * n);

    while (finished < n) {
        int selected = -1;
        double best_ratio = -1.0;

        for (int i = 0; i < n; i++) {
            if (processes[i].done || processes[i].arrival > time) {
                continue;
            }
            double wait = (double)(time - processes[i].arrival);
            double ratio = (wait + processes[i].burst) / processes[i].burst;
            if (selected == -1 || ratio > best_ratio ||
                (ratio == best_ratio && processes[i].arrival < processes[selected].arrival)) {
                selected = i;
                best_ratio = ratio;
            }
        }

        if (selected == -1) {
            time = earliest_pending_arrival(processes, n);
            continue;
        }

        add_adv_event(events, &event_count, processes[selected].pid,
                      time, time + processes[selected].burst);
        time += processes[selected].burst;
        processes[selected].completion = time;
        processes[selected].done = 1;
        finished++;
    }

    print_adv_result("HRRN 最高响应比优先", processes, n, events, event_count);
}

static void run_aging_priority(AdvProcess original[], int n)
{
    AdvProcess processes[ADV_MAX_PROC];
    AdvEvent events[ADV_MAX_EVENTS];
    int event_count = 0;
    int aging_interval = read_int("老化间隔(等待多少时间单位优先级提升1级，示例: 3): ", 1, 100000);
    int time = 0;
    int finished = 0;

    memcpy(processes, original, sizeof(AdvProcess) * n);

    while (finished < n) {
        int selected = -1;
        int best_effective_priority = 1000000000;

        for (int i = 0; i < n; i++) {
            if (processes[i].done || processes[i].arrival > time || processes[i].remaining <= 0) {
                continue;
            }
            int executed = processes[i].burst - processes[i].remaining;
            int waiting = time - processes[i].arrival - executed;
            int effective_priority = processes[i].priority - waiting / aging_interval;
            if (selected == -1 || effective_priority < best_effective_priority ||
                (effective_priority == best_effective_priority &&
                 processes[i].arrival < processes[selected].arrival)) {
                selected = i;
                best_effective_priority = effective_priority;
            }
        }

        if (selected == -1) {
            time = earliest_pending_arrival(processes, n);
            continue;
        }

        add_adv_event(events, &event_count, processes[selected].pid, time, time + 1);
        processes[selected].remaining--;
        time++;
        if (processes[selected].remaining == 0) {
            processes[selected].completion = time;
            processes[selected].done = 1;
            finished++;
        }
    }

    print_adv_result("动态优先级调度(老化)", processes, n, events, event_count);
}

static void improved_scheduling_menu(void)
{
    AdvProcess processes[ADV_MAX_PROC];
    int count;

    puts("\n====== 调度算法改进与优化 ======");
    input_adv_processes(processes, &count);

    for (;;) {
        puts("\n1. HRRN 最高响应比优先");
        puts("2. 动态优先级调度(老化)");
        puts("3. 同时运行两种改进算法");
        puts("0. 返回");
        switch (read_int("请选择算法: ", 0, 3)) {
        case 1:
            run_hrrn(processes, count);
            break;
        case 2:
            run_aging_priority(processes, count);
            break;
        case 3:
            run_hrrn(processes, count);
            run_aging_priority(processes, count);
            break;
        case 0:
            return;
        default:
            break;
        }
    }
}

typedef struct {
    int id;
    int execution;
    int period;
    int deadline;
} RtTask;

typedef struct {
    int task_id;
    int release;
    int deadline;
    int period;
    int remaining;
    int done;
    int missed;
} RtJob;

static void input_rt_tasks(RtTask tasks[], int *count, int *time_limit)
{
    puts("\n单位说明: 实时调度中的 C/T/D 都是时间单位。");
    puts("示例: C=1, T=4, D=4 表示每 4 个时间单位释放一次，需执行 1 个单位并在 4 个单位内完成。");
    int n = read_int("实时任务数量(1-16，示例: 3): ", 1, ADV_MAX_TASKS);
    for (int i = 0; i < n; i++) {
        tasks[i].id = i + 1;
        printf("\nT%d:\n", i + 1);
        tasks[i].execution = read_int("  每周期执行时间 C(示例: 1): ", 1, 1000);
        tasks[i].period = read_int("  周期 T(示例: 4): ", 1, 1000);
        tasks[i].deadline = read_int("  相对截止期 D(示例: 4): ", 1, 1000);
    }
    *count = n;
    *time_limit = read_int("仿真总时间(时间单位，示例: 20): ", 1, 5000);
}

static void simulate_realtime(const char *name, RtTask tasks[], int task_count,
                              int time_limit, int mode)
{
    RtJob jobs[ADV_MAX_JOBS];
    AdvEvent events[ADV_MAX_EVENTS];
    int job_count = 0;
    int event_count = 0;
    int completed = 0;
    int missed = 0;
    int busy_ticks = 0;

    printf("\n算法: %s\n", name);
    for (int t = 0; t < time_limit; t++) {
        for (int i = 0; i < task_count; i++) {
            if (t % tasks[i].period == 0 && job_count < ADV_MAX_JOBS) {
                jobs[job_count].task_id = tasks[i].id;
                jobs[job_count].release = t;
                jobs[job_count].deadline = t + tasks[i].deadline;
                jobs[job_count].period = tasks[i].period;
                jobs[job_count].remaining = tasks[i].execution;
                jobs[job_count].done = 0;
                jobs[job_count].missed = 0;
                job_count++;
            }
        }

        for (int i = 0; i < job_count; i++) {
            if (!jobs[i].done && !jobs[i].missed && t >= jobs[i].deadline &&
                jobs[i].remaining > 0) {
                jobs[i].missed = 1;
                missed++;
                printf("  t=%d: T%d 作业错过截止期 %d, 剩余 %d\n",
                       t, jobs[i].task_id, jobs[i].deadline, jobs[i].remaining);
            }
        }

        int selected = -1;
        for (int i = 0; i < job_count; i++) {
            if (jobs[i].done || jobs[i].missed || jobs[i].remaining <= 0 || t < jobs[i].release) {
                continue;
            }
            if (selected == -1) {
                selected = i;
            } else if (mode == 0) {
                if (jobs[i].deadline < jobs[selected].deadline) {
                    selected = i;
                }
            } else {
                if (jobs[i].period < jobs[selected].period) {
                    selected = i;
                }
            }
        }

        if (selected != -1) {
            add_adv_event(events, &event_count, jobs[selected].task_id, t, t + 1);
            jobs[selected].remaining--;
            busy_ticks++;
            if (jobs[selected].remaining == 0) {
                jobs[selected].done = 1;
                completed++;
            }
        }
    }

    for (int i = 0; i < job_count; i++) {
        if (!jobs[i].done && !jobs[i].missed && jobs[i].deadline <= time_limit &&
            jobs[i].remaining > 0) {
            jobs[i].missed = 1;
            missed++;
        }
    }

    puts("运行片段:");
    for (int i = 0; i < event_count; i++) {
        printf("  [%d, %d) T%d\n", events[i].start, events[i].end, events[i].pid);
    }
    printf("释放作业数: %d, 完成作业数: %d, 截止期错失数: %d\n",
           job_count, completed, missed);
    printf("CPU 利用率: %.2f%%\n", busy_ticks * 100.0 / time_limit);
}

static void realtime_menu(void)
{
    RtTask tasks[ADV_MAX_TASKS];
    int task_count;
    int time_limit;

    puts("\n====== 实时调度机制研究 ======");
    input_rt_tasks(tasks, &task_count, &time_limit);

    for (;;) {
        puts("\n1. EDF 最早截止期优先");
        puts("2. RM 速率单调调度");
        puts("3. 同时运行 EDF 与 RM");
        puts("0. 返回");
        switch (read_int("请选择实时调度算法: ", 0, 3)) {
        case 1:
            simulate_realtime("EDF 最早截止期优先", tasks, task_count, time_limit, 0);
            break;
        case 2:
            simulate_realtime("RM 速率单调调度", tasks, task_count, time_limit, 1);
            break;
        case 3:
            simulate_realtime("EDF 最早截止期优先", tasks, task_count, time_limit, 0);
            simulate_realtime("RM 速率单调调度", tasks, task_count, time_limit, 1);
            break;
        case 0:
            return;
        default:
            break;
        }
    }
}

static void reset_proc_copy(AdvProcess dst[], const AdvProcess src[], int n)
{
    memcpy(dst, src, sizeof(AdvProcess) * n);
    for (int i = 0; i < n; i++) {
        dst[i].remaining = dst[i].burst;
        dst[i].completion = 0;
        dst[i].done = 0;
    }
}

static SchedMetric metric_from_completed(AdvProcess processes[], int n, int busy_time)
{
    SchedMetric metric;
    double total_turnaround = 0.0;
    double total_waiting = 0.0;
    int first_arrival = processes[0].arrival;
    int last_completion = 0;

    for (int i = 0; i < n; i++) {
        int turnaround = processes[i].completion - processes[i].arrival;
        int waiting = turnaround - processes[i].burst;
        total_turnaround += turnaround;
        total_waiting += waiting;
        if (processes[i].arrival < first_arrival) {
            first_arrival = processes[i].arrival;
        }
        if (processes[i].completion > last_completion) {
            last_completion = processes[i].completion;
        }
    }

    metric.avg_turnaround = total_turnaround / n;
    metric.avg_waiting = total_waiting / n;
    metric.makespan = last_completion - first_arrival;
    metric.cpu_utilization = metric.makespan == 0 ? 0.0 : busy_time * 100.0 / metric.makespan;
    return metric;
}

static SchedMetric simulate_non_preemptive_metric(const AdvProcess workload[], int n, int mode)
{
    AdvProcess processes[ADV_MAX_PROC];
    int time = 0;
    int finished = 0;
    int busy_time = 0;
    reset_proc_copy(processes, workload, n);

    while (finished < n) {
        int selected = -1;
        double best_ratio = -1.0;

        for (int i = 0; i < n; i++) {
            if (processes[i].done || processes[i].arrival > time) {
                continue;
            }
            if (selected == -1) {
                selected = i;
                if (mode == 2) {
                    double wait = (double)(time - processes[i].arrival);
                    best_ratio = (wait + processes[i].burst) / processes[i].burst;
                }
                continue;
            }
            if (mode == 0) {
                if (processes[i].arrival < processes[selected].arrival) {
                    selected = i;
                }
            } else if (mode == 1) {
                if (processes[i].burst < processes[selected].burst) {
                    selected = i;
                }
            } else {
                double wait = (double)(time - processes[i].arrival);
                double ratio = (wait + processes[i].burst) / processes[i].burst;
                if (ratio > best_ratio) {
                    selected = i;
                    best_ratio = ratio;
                }
            }
        }

        if (selected == -1) {
            time = earliest_pending_arrival(processes, n);
            continue;
        }

        time += processes[selected].burst;
        busy_time += processes[selected].burst;
        processes[selected].completion = time;
        processes[selected].done = 1;
        finished++;
    }

    return metric_from_completed(processes, n, busy_time);
}

static int bench_queue_contains(const int queue[], int head, int tail, int value)
{
    for (int i = head; i < tail; i++) {
        if (queue[i % ADV_MAX_EVENTS] == value) {
            return 1;
        }
    }
    return 0;
}

static void bench_enqueue_arrivals(AdvProcess processes[], int n, int time,
                                   int queue[], int head, int *tail, int skip)
{
    for (int i = 0; i < n; i++) {
        if (i == skip) {
            continue;
        }
        if (!processes[i].done && processes[i].arrival <= time && processes[i].remaining > 0 &&
            !bench_queue_contains(queue, head, *tail, i)) {
            queue[*tail % ADV_MAX_EVENTS] = i;
            (*tail)++;
        }
    }
}

static SchedMetric simulate_rr_metric(const AdvProcess workload[], int n, int quantum)
{
    AdvProcess processes[ADV_MAX_PROC];
    int queue[ADV_MAX_EVENTS];
    int head = 0;
    int tail = 0;
    int time = 0;
    int finished = 0;
    int busy_time = 0;

    reset_proc_copy(processes, workload, n);

    while (finished < n) {
        bench_enqueue_arrivals(processes, n, time, queue, head, &tail, -1);
        if (head == tail) {
            time = earliest_pending_arrival(processes, n);
            bench_enqueue_arrivals(processes, n, time, queue, head, &tail, -1);
        }

        int idx = queue[head % ADV_MAX_EVENTS];
        int run_time = processes[idx].remaining < quantum ? processes[idx].remaining : quantum;
        head++;
        time += run_time;
        busy_time += run_time;
        processes[idx].remaining -= run_time;

        bench_enqueue_arrivals(processes, n, time, queue, head, &tail, idx);
        if (processes[idx].remaining == 0) {
            processes[idx].completion = time;
            processes[idx].done = 1;
            finished++;
        } else {
            queue[tail % ADV_MAX_EVENTS] = idx;
            tail++;
        }
    }

    return metric_from_completed(processes, n, busy_time);
}

static void print_metric_row(const char *name, SchedMetric metric)
{
    printf("%-18s %-12.2f %-12.2f %-10d %.2f%%\n",
           name,
           metric.avg_turnaround,
           metric.avg_waiting,
           metric.makespan,
           metric.cpu_utilization);
}

static void scheduling_benchmark(void)
{
    AdvProcess workload[ADV_MAX_PROC];
    puts("\n单位说明: 性能测试会随机生成进程，时间仍为抽象时间单位。");
    int n = read_int("随机进程数量(1-64，示例: 8): ", 1, ADV_MAX_PROC);
    int max_arrival = read_int("最大到达时间(示例: 5): ", 0, 10000);
    int max_burst = read_int("最大服务时间(>=1，示例: 10): ", 1, 10000);
    int quantum = read_int("RR 时间片(示例: 2): ", 1, 10000);
    unsigned int seed = (unsigned int)read_int("随机种子(相同种子生成相同负载，示例: 42): ", 0, 1000000);

    srand(seed);
    for (int i = 0; i < n; i++) {
        workload[i].pid = i + 1;
        workload[i].arrival = max_arrival == 0 ? 0 : rand() % (max_arrival + 1);
        workload[i].burst = 1 + rand() % max_burst;
        workload[i].priority = rand() % 10;
        workload[i].remaining = workload[i].burst;
        workload[i].completion = 0;
        workload[i].done = 0;
    }

    puts("\n随机负载:");
    puts("PID  到达  服务  优先级");
    for (int i = 0; i < n; i++) {
        printf("P%-3d %-5d %-5d %-5d\n",
               workload[i].pid, workload[i].arrival, workload[i].burst, workload[i].priority);
    }

    puts("\n算法性能对比:");
    puts("算法               平均周转     平均等待     完成跨度   CPU利用率");
    print_metric_row("FCFS", simulate_non_preemptive_metric(workload, n, 0));
    print_metric_row("SJF", simulate_non_preemptive_metric(workload, n, 1));
    print_metric_row("RR", simulate_rr_metric(workload, n, quantum));
    print_metric_row("HRRN", simulate_non_preemptive_metric(workload, n, 2));
}

typedef struct {
    long long iterations;
    int slot;
} CounterArg;

static pthread_mutex_t bench_mutex;
static long long locked_counter;
static long long local_totals[ADV_MAX_THREADS];

static double now_ms(void)
{
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}

static void *locked_counter_worker(void *arg)
{
    CounterArg *counter_arg = (CounterArg *)arg;
    for (long long i = 0; i < counter_arg->iterations; i++) {
        pthread_mutex_lock(&bench_mutex);
        locked_counter++;
        pthread_mutex_unlock(&bench_mutex);
    }
    return NULL;
}

static void *local_counter_worker(void *arg)
{
    CounterArg *counter_arg = (CounterArg *)arg;
    long long local = 0;
    for (long long i = 0; i < counter_arg->iterations; i++) {
        local++;
    }
    local_totals[counter_arg->slot] = local;
    return NULL;
}

static double run_counter_case(int thread_count, long long iterations,
                               void *(*worker)(void *), long long *result)
{
    pthread_t threads[ADV_MAX_THREADS];
    CounterArg args[ADV_MAX_THREADS];
    double start;
    double end;

    start = now_ms();
    for (int i = 0; i < thread_count; i++) {
        args[i].iterations = iterations;
        args[i].slot = i;
        pthread_create(&threads[i], NULL, worker, &args[i]);
    }
    for (int i = 0; i < thread_count; i++) {
        pthread_join(threads[i], NULL);
    }
    end = now_ms();

    if (worker == locked_counter_worker) {
        *result = locked_counter;
    } else {
        long long total = 0;
        for (int i = 0; i < thread_count; i++) {
            total += local_totals[i];
        }
        *result = total;
    }
    return end - start;
}

static void concurrency_benchmark(void)
{
    puts("\n单位说明: 并发性能实验输入的是循环次数，不是时间或内存容量。");
    puts("示例: 线程数 4，每线程循环次数 1000000。");
    int thread_count = read_int("线程数(1-16，示例: 4): ", 1, ADV_MAX_THREADS);
    int iterations_int = read_int("每线程循环次数(示例: 1000000): ", 1, 100000000);
    long long iterations = iterations_int;
    long long result_locked = 0;
    long long result_local = 0;
    long long expected = iterations * thread_count;

    pthread_mutex_init(&bench_mutex, NULL);
    locked_counter = 0;
    memset(local_totals, 0, sizeof(local_totals));

    double locked_ms = run_counter_case(thread_count, iterations,
                                        locked_counter_worker, &result_locked);
    double local_ms = run_counter_case(thread_count, iterations,
                                       local_counter_worker, &result_local);

    pthread_mutex_destroy(&bench_mutex);

    puts("\n并发性能对比:");
    printf("线程数: %d, 每线程循环: %lld, 期望计数: %lld\n",
           thread_count, iterations, expected);
    printf("全局互斥锁计数: 结果=%lld, 耗时=%.3f ms\n", result_locked, locked_ms);
    printf("线程局部聚合:   结果=%lld, 耗时=%.3f ms\n", result_local, local_ms);
    if (local_ms > 0.0) {
        printf("局部聚合相对互斥锁加速比: %.2fx\n", locked_ms / local_ms);
    }
    puts("结论: 临界区越小、共享写越少，线程竞争越低，并发吞吐越高。");
}

static void run_builtin_advanced_demo(void)
{
    AdvProcess processes[] = {
        {1, 0, 8, 4, 8, 0, 0},
        {2, 1, 3, 8, 3, 0, 0},
        {3, 2, 2, 2, 2, 0, 0},
        {4, 3, 6, 9, 6, 0, 0}
    };
    RtTask tasks[] = {
        {1, 1, 4, 4},
        {2, 2, 5, 5},
        {3, 1, 10, 10}
    };

    puts("\n====== 内置综合实验演示 ======");
    run_hrrn(processes, ARRAY_LEN(processes));
    simulate_realtime("EDF 最早截止期优先", tasks, ARRAY_LEN(tasks), 20, 0);
    simulate_realtime("RM 速率单调调度", tasks, ARRAY_LEN(tasks), 20, 1);
}

void advanced_menu(void)
{
    for (;;) {
        puts("\n====== 综合探索与创新实验 ======");
        puts("1. 调度算法改进与优化");
        puts("2. 实时调度机制研究");
        puts("3. 系统性能测试与分析");
        puts("4. 并发性能优化实验");
        puts("5. 运行内置综合演示");
        puts("0. 返回主菜单");
        switch (read_int("请选择扩展实验: ", 0, 5)) {
        case 1:
            improved_scheduling_menu();
            break;
        case 2:
            realtime_menu();
            break;
        case 3:
            scheduling_benchmark();
            break;
        case 4:
            concurrency_benchmark();
            break;
        case 5:
            run_builtin_advanced_demo();
            break;
        case 0:
            return;
        default:
            break;
        }
    }
}
