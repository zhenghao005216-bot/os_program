#include "sync_demo.h"
#include "common.h"

#include <pthread.h>
#include <semaphore.h>
#include <time.h>

#define BUFFER_SIZE 5
#define PRODUCER_COUNT 2
#define CONSUMER_COUNT 2
#define ITEMS_PER_PRODUCER 5
#define READER_COUNT 3
#define WRITER_COUNT 2
#define PHILOSOPHER_COUNT 5

static void sleep_ms(int ms)
{
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

typedef struct {
    int data[BUFFER_SIZE];
    int in;
    int out;
    pthread_mutex_t mutex;
    sem_t empty;
    sem_t full;
} BoundedBuffer;

static BoundedBuffer pc_buffer;

static void *producer(void *arg)
{
    int id = *(int *)arg;
    for (int i = 0; i < ITEMS_PER_PRODUCER; i++) {
        int item = id * 100 + i;
        sem_wait(&pc_buffer.empty);
        pthread_mutex_lock(&pc_buffer.mutex);
        pc_buffer.data[pc_buffer.in] = item;
        pc_buffer.in = (pc_buffer.in + 1) % BUFFER_SIZE;
        printf("生产者 %d 生产 %d\n", id, item);
        pthread_mutex_unlock(&pc_buffer.mutex);
        sem_post(&pc_buffer.full);
        sleep_ms(60);
    }
    return NULL;
}

static void *consumer(void *arg)
{
    int id = *(int *)arg;
    int total_items = PRODUCER_COUNT * ITEMS_PER_PRODUCER;
    int consume_count = total_items / CONSUMER_COUNT;

    for (int i = 0; i < consume_count; i++) {
        sem_wait(&pc_buffer.full);
        pthread_mutex_lock(&pc_buffer.mutex);
        int item = pc_buffer.data[pc_buffer.out];
        pc_buffer.out = (pc_buffer.out + 1) % BUFFER_SIZE;
        printf("消费者 %d 消费 %d\n", id, item);
        pthread_mutex_unlock(&pc_buffer.mutex);
        sem_post(&pc_buffer.empty);
        sleep_ms(90);
    }
    return NULL;
}

static void run_producer_consumer(void)
{
    pthread_t producers[PRODUCER_COUNT];
    pthread_t consumers[CONSUMER_COUNT];
    int producer_ids[PRODUCER_COUNT];
    int consumer_ids[CONSUMER_COUNT];

    pc_buffer.in = 0;
    pc_buffer.out = 0;
    pthread_mutex_init(&pc_buffer.mutex, NULL);
    sem_init(&pc_buffer.empty, 0, BUFFER_SIZE);
    sem_init(&pc_buffer.full, 0, 0);

    puts("\n生产者-消费者问题:");
    for (int i = 0; i < PRODUCER_COUNT; i++) {
        producer_ids[i] = i + 1;
        pthread_create(&producers[i], NULL, producer, &producer_ids[i]);
    }
    for (int i = 0; i < CONSUMER_COUNT; i++) {
        consumer_ids[i] = i + 1;
        pthread_create(&consumers[i], NULL, consumer, &consumer_ids[i]);
    }
    for (int i = 0; i < PRODUCER_COUNT; i++) {
        pthread_join(producers[i], NULL);
    }
    for (int i = 0; i < CONSUMER_COUNT; i++) {
        pthread_join(consumers[i], NULL);
    }

    sem_destroy(&pc_buffer.empty);
    sem_destroy(&pc_buffer.full);
    pthread_mutex_destroy(&pc_buffer.mutex);
}

static int shared_value = 0;
static int reader_count = 0;
static pthread_mutex_t reader_mutex;
static sem_t rw_resource;

static void *reader(void *arg)
{
    int id = *(int *)arg;
    for (int i = 0; i < 3; i++) {
        pthread_mutex_lock(&reader_mutex);
        reader_count++;
        if (reader_count == 1) {
            sem_wait(&rw_resource);
        }
        pthread_mutex_unlock(&reader_mutex);

        printf("读者 %d 读取 shared_value=%d\n", id, shared_value);
        sleep_ms(60);

        pthread_mutex_lock(&reader_mutex);
        reader_count--;
        if (reader_count == 0) {
            sem_post(&rw_resource);
        }
        pthread_mutex_unlock(&reader_mutex);
        sleep_ms(60);
    }
    return NULL;
}

static void *writer(void *arg)
{
    int id = *(int *)arg;
    for (int i = 0; i < 3; i++) {
        sem_wait(&rw_resource);
        shared_value++;
        printf("写者 %d 写入 shared_value=%d\n", id, shared_value);
        sleep_ms(100);
        sem_post(&rw_resource);
        sleep_ms(80);
    }
    return NULL;
}

static void run_reader_writer(void)
{
    pthread_t readers[READER_COUNT];
    pthread_t writers[WRITER_COUNT];
    int reader_ids[READER_COUNT];
    int writer_ids[WRITER_COUNT];

    shared_value = 0;
    reader_count = 0;
    pthread_mutex_init(&reader_mutex, NULL);
    sem_init(&rw_resource, 0, 1);

    puts("\n读者-写者问题:");
    for (int i = 0; i < READER_COUNT; i++) {
        reader_ids[i] = i + 1;
        pthread_create(&readers[i], NULL, reader, &reader_ids[i]);
    }
    for (int i = 0; i < WRITER_COUNT; i++) {
        writer_ids[i] = i + 1;
        pthread_create(&writers[i], NULL, writer, &writer_ids[i]);
    }
    for (int i = 0; i < READER_COUNT; i++) {
        pthread_join(readers[i], NULL);
    }
    for (int i = 0; i < WRITER_COUNT; i++) {
        pthread_join(writers[i], NULL);
    }

    sem_destroy(&rw_resource);
    pthread_mutex_destroy(&reader_mutex);
}

static pthread_mutex_t forks[PHILOSOPHER_COUNT];
static sem_t dining_room;

static void *philosopher(void *arg)
{
    int id = *(int *)arg;
    int left = id;
    int right = (id + 1) % PHILOSOPHER_COUNT;

    for (int i = 0; i < 3; i++) {
        printf("哲学家 %d 思考\n", id + 1);
        sleep_ms(80);

        sem_wait(&dining_room);
        pthread_mutex_lock(&forks[left]);
        pthread_mutex_lock(&forks[right]);

        printf("哲学家 %d 进餐\n", id + 1);
        sleep_ms(90);

        pthread_mutex_unlock(&forks[right]);
        pthread_mutex_unlock(&forks[left]);
        sem_post(&dining_room);
    }
    return NULL;
}

static void run_dining_philosophers(void)
{
    pthread_t threads[PHILOSOPHER_COUNT];
    int ids[PHILOSOPHER_COUNT];

    puts("\n哲学家进餐问题:");
    sem_init(&dining_room, 0, PHILOSOPHER_COUNT - 1);
    for (int i = 0; i < PHILOSOPHER_COUNT; i++) {
        pthread_mutex_init(&forks[i], NULL);
        ids[i] = i;
        pthread_create(&threads[i], NULL, philosopher, &ids[i]);
    }
    for (int i = 0; i < PHILOSOPHER_COUNT; i++) {
        pthread_join(threads[i], NULL);
        pthread_mutex_destroy(&forks[i]);
    }
    sem_destroy(&dining_room);
}

void sync_menu(void)
{
    for (;;) {
        puts("\n====== 进程同步与并发控制 ======");
        puts("1. 生产者-消费者");
        puts("2. 读者-写者");
        puts("3. 哲学家进餐");
        puts("4. 运行全部同步实验");
        puts("0. 返回主菜单");
        switch (read_int("请选择同步问题: ", 0, 4)) {
        case 1:
            run_producer_consumer();
            break;
        case 2:
            run_reader_writer();
            break;
        case 3:
            run_dining_philosophers();
            break;
        case 4:
            run_producer_consumer();
            run_reader_writer();
            run_dining_philosophers();
            break;
        case 0:
            return;
        default:
            break;
        }
    }
}

