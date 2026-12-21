#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#define MAX_ELEMENTS 100000
#define MAX_THREADS 10
#define MAX_CAPACITY 1000

struct ProducerData {
    int *values;
    int valueCount;
};

struct ConsumerData {
    int itemsToConsume;
    int consumedCount;
    long long sum;
};

int *buffer = NULL;
int capacity = 0;
int front = 0;
int rear = 0;
int count = 0;
pthread_mutex_t mutex;
pthread_cond_t notFull;
pthread_cond_t notEmpty;

int initializeBuffer(int bufferCapacity) {
    buffer = malloc(bufferCapacity * sizeof(int));

    if (buffer == NULL) {
        return 0;
    }

    capacity = bufferCapacity;
    front = 0;
    rear = 0;
    count = 0;
    pthread_mutex_init(&mutex, NULL);
    pthread_cond_init(&notFull, NULL);
    pthread_cond_init(&notEmpty, NULL);
    return 1;
}

void insert(int value) {
    pthread_mutex_lock(&mutex);

    while (count == capacity) {
        pthread_cond_wait(&notFull, &mutex);
    }

    buffer[rear] = value;
    rear = (rear + 1) % capacity;
    count++;

    pthread_cond_signal(&notEmpty);
    pthread_mutex_unlock(&mutex);
}

int removeItem(void) {
    pthread_mutex_lock(&mutex);

    while (count == 0) {
        pthread_cond_wait(&notEmpty, &mutex);
    }

    int value = buffer[front];
    front = (front + 1) % capacity;
    count--;

    pthread_cond_signal(&notFull);
    pthread_mutex_unlock(&mutex);
    return value;
}

void *produce(void *arg) {
    struct ProducerData *data = arg;

    for (int valueNo = 0; valueNo < data->valueCount; valueNo++) {
        insert(data->values[valueNo]);
    }

    return NULL;
}

void *consume(void *arg) {
    struct ConsumerData *data = arg;

    for (int itemNo = 0; itemNo < data->itemsToConsume; itemNo++) {
        int value = removeItem();
        data->consumedCount++;
        data->sum += value;
    }

    return NULL;
}

void destroyBuffer(void) {
    pthread_mutex_destroy(&mutex);
    pthread_cond_destroy(&notFull);
    pthread_cond_destroy(&notEmpty);
    free(buffer);
    buffer = NULL;
}

int main(void) {
    int totalElements;
    int producerCount;
    int consumerCount;
    int bufferCapacity;

    if (scanf("%d %d %d %d", &totalElements, &producerCount, &consumerCount, &bufferCapacity) != 4) {
        printf("Error: Invalid input.\n");
        return 1;
    }

    if (totalElements < 1 || totalElements > MAX_ELEMENTS) {
        printf("Error: Number of elements must be between 1 and %d.\n", MAX_ELEMENTS);
        return 1;
    }

    if (producerCount < 1 || producerCount > MAX_THREADS) {
        printf("Error: Number of producer threads must be between 1 and %d.\n", MAX_THREADS);
        return 1;
    }

    if (consumerCount < 1 || consumerCount > MAX_THREADS) {
        printf("Error: Number of consumer threads must be between 1 and %d.\n", MAX_THREADS);
        return 1;
    }

    if (bufferCapacity < 1 || bufferCapacity > MAX_CAPACITY) {
        printf("Error: Buffer capacity must be between 1 and %d.\n", MAX_CAPACITY);
        return 1;
    }

    int *values = malloc(totalElements * sizeof(int));

    if (values == NULL) {
        printf("Error: Memory allocation failed.\n");
        return 1;
    }

    for (int valueNo = 0; valueNo < totalElements; valueNo++) {
        if (scanf("%d", &values[valueNo]) != 1 || values[valueNo] < 1) {
            printf("Error: All %d input values must be positive integers.\n", totalElements);
            free(values);
            return 1;
        }
    }

    if (!initializeBuffer(bufferCapacity)) {
        printf("Error: Memory allocation failed.\n");
        free(values);
        return 1;
    }

    pthread_t producerThreads[MAX_THREADS];
    pthread_t consumerThreads[MAX_THREADS];
    struct ProducerData producerData[MAX_THREADS];
    struct ConsumerData consumerData[MAX_THREADS];
    int startIndex = 0;

    for (int producerNo = 0; producerNo < producerCount; producerNo++) {
        producerData[producerNo].values = values + startIndex;
        producerData[producerNo].valueCount = totalElements / producerCount;

        if (producerNo < totalElements % producerCount) {
            producerData[producerNo].valueCount++;
        }

        startIndex += producerData[producerNo].valueCount;
    }

    for (int consumerNo = 0; consumerNo < consumerCount; consumerNo++) {
        consumerData[consumerNo].itemsToConsume = totalElements / consumerCount;
        consumerData[consumerNo].consumedCount = 0;
        consumerData[consumerNo].sum = 0;

        if (consumerNo < totalElements % consumerCount) {
            consumerData[consumerNo].itemsToConsume++;
        }
    }

    for (int producerNo = 0; producerNo < producerCount; producerNo++) {
        if (pthread_create(&producerThreads[producerNo], NULL, produce, &producerData[producerNo]) != 0) {
            printf("Error: Failed to create producer thread.\n");
            return 1;
        }
    }

    for (int consumerNo = 0; consumerNo < consumerCount; consumerNo++) {
        if (pthread_create(&consumerThreads[consumerNo], NULL, consume, &consumerData[consumerNo]) != 0) {
            printf("Error: Failed to create consumer thread.\n");
            return 1;
        }
    }

    for (int producerNo = 0; producerNo < producerCount; producerNo++) {
        pthread_join(producerThreads[producerNo], NULL);
    }

    for (int consumerNo = 0; consumerNo < consumerCount; consumerNo++) {
        pthread_join(consumerThreads[consumerNo], NULL);
    }

    int totalConsumed = 0;
    long long totalSum = 0;

    for (int consumerNo = 0; consumerNo < consumerCount; consumerNo++) {
        totalConsumed += consumerData[consumerNo].consumedCount;
        totalSum += consumerData[consumerNo].sum;
    }

    printf("Total elements consumed: %d\n", totalConsumed);
    printf("Sum of elements: %lld\n", totalSum);

    destroyBuffer();
    free(values);
    return 0;
}
