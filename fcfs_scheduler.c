#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#define MAX_PROCESSES 100
#define MAX_NAME_LENGTH 49
#define LINE_SIZE 200
#define TABLE_SIZE 101
#define NO_KILL -1

enum ProcessState {
    STATE_READY,
    STATE_RUNNING,
    STATE_WAITING,
    STATE_TERMINATED
};

struct PCB {
    char name[MAX_NAME_LENGTH + 1];
    int pid;
    int burstTime;
    int ioStart;
    int ioDuration;
    int executedTime;
    int ioRemaining;
    int state;
    int killTime;
    int isKilled;
    int completionTime;
};

struct HashEntry {
    int pid;
    struct PCB *pcb;
    struct HashEntry *next;
};

struct QueueNode {
    struct PCB *pcb;
    struct QueueNode *next;
};

struct Queue {
    struct QueueNode *head;
    struct QueueNode *tail;
};

struct HashEntry *table[TABLE_SIZE];
struct PCB *allProcesses[MAX_PROCESSES];
struct Queue readyQueue;
struct Queue waitingQueue;
struct Queue terminatedQueue;
struct PCB *runningProcess = NULL;
int processCount = 0;
int terminatedCount = 0;

void waitOneTick(void) {
#ifdef FAST_MODE
    return;
#elif defined(_WIN32)
    Sleep(1000);
#else
    sleep(1);
#endif
}

int getBucket(int pid) {
    return pid % TABLE_SIZE;
}

struct PCB *findProcess(int pid) {
    struct HashEntry *current = table[getBucket(pid)];

    while (current != NULL) {
        if (current->pid == pid) {
            return current->pcb;
        }

        current = current->next;
    }

    return NULL;
}

void addToHashMap(struct PCB *pcb) {
    int bucket = getBucket(pcb->pid);
    struct HashEntry *entry = malloc(sizeof(struct HashEntry));

    if (entry == NULL) {
        printf("Error: Memory allocation failed.\n");
        exit(1);
    }

    entry->pid = pcb->pid;
    entry->pcb = pcb;
    entry->next = table[bucket];
    table[bucket] = entry;
}

void enqueue(struct Queue *queue, struct PCB *pcb) {
    struct QueueNode *node = malloc(sizeof(struct QueueNode));

    if (node == NULL) {
        printf("Error: Memory allocation failed.\n");
        exit(1);
    }

    node->pcb = pcb;
    node->next = NULL;

    if (queue->tail == NULL) {
        queue->head = node;
    } else {
        queue->tail->next = node;
    }

    queue->tail = node;
}

struct PCB *dequeue(struct Queue *queue) {
    struct QueueNode *node = queue->head;
    struct PCB *pcb = node->pcb;

    queue->head = node->next;

    if (queue->head == NULL) {
        queue->tail = NULL;
    }

    free(node);
    return pcb;
}

void removeFromQueue(struct Queue *queue, struct PCB *pcb) {
    struct QueueNode *current = queue->head;
    struct QueueNode *previousNode = NULL;

    while (current != NULL) {
        if (current->pcb == pcb) {
            if (previousNode == NULL) {
                queue->head = current->next;
            } else {
                previousNode->next = current->next;
            }

            if (current == queue->tail) {
                queue->tail = previousNode;
            }

            free(current);
            return;
        }

        previousNode = current;
        current = current->next;
    }
}

int isBlankLine(const char *line) {
    for (int charNo = 0; line[charNo] != '\0'; charNo++) {
        if (!isspace((unsigned char)line[charNo])) {
            return 0;
        }
    }

    return 1;
}

int isKillLine(const char *line) {
    char word[10];

    if (sscanf(line, "%9s", word) != 1) {
        return 0;
    }

    for (int charNo = 0; word[charNo] != '\0'; charNo++) {
        word[charNo] = toupper((unsigned char)word[charNo]);
    }

    return strcmp(word, "KILL") == 0;
}

void addProcessFromLine(const char *line) {
    char name[MAX_NAME_LENGTH + 1];
    int pid;
    int burstTime;
    int ioStart;
    int ioDuration;

    if (sscanf(line, "%49s %d %d %d %d", name, &pid, &burstTime, &ioStart, &ioDuration) != 5) {
        printf("Error: Invalid process line. Use: <name> <pid> <burst_time> <io_start_time> <io_duration>\n");
        return;
    }

    if (pid < 1) {
        printf("Error: PID must be a positive number.\n");
        return;
    }

    if (findProcess(pid) != NULL) {
        printf("Error: PID %d already exists.\n", pid);
        return;
    }

    if (burstTime < 1) {
        printf("Error: Burst time must be at least 1.\n");
        return;
    }

    if (ioStart < 0 || ioDuration < 0) {
        printf("Error: I/O start time and duration cannot be negative.\n");
        return;
    }

    if (ioDuration > 0 && ioStart < 1) {
        printf("Error: I/O start time must be at least 1 when I/O duration is given.\n");
        return;
    }

    if (processCount >= MAX_PROCESSES) {
        printf("Error: Maximum %d processes allowed.\n", MAX_PROCESSES);
        return;
    }

    struct PCB *pcb = malloc(sizeof(struct PCB));

    if (pcb == NULL) {
        printf("Error: Memory allocation failed.\n");
        exit(1);
    }

    strcpy(pcb->name, name);
    pcb->pid = pid;
    pcb->burstTime = burstTime;
    pcb->ioStart = ioStart;
    pcb->ioDuration = ioDuration;
    pcb->executedTime = 0;
    pcb->ioRemaining = 0;
    pcb->state = STATE_READY;
    pcb->killTime = NO_KILL;
    pcb->isKilled = 0;
    pcb->completionTime = 0;

    addToHashMap(pcb);
    enqueue(&readyQueue, pcb);
    allProcesses[processCount] = pcb;
    processCount++;
}

void addKillFromLine(const char *line) {
    char word[10];
    int pid;
    int killTime;

    if (sscanf(line, "%9s %d %d", word, &pid, &killTime) != 3) {
        printf("Error: Invalid kill line. Use: KILL <PID> <kill_time>\n");
        return;
    }

    struct PCB *pcb = findProcess(pid);

    if (pcb == NULL) {
        printf("Error: PID %d not found for KILL.\n", pid);
        return;
    }

    if (killTime < 0) {
        printf("Error: Kill time cannot be negative.\n");
        return;
    }

    if (pcb->killTime == NO_KILL || killTime < pcb->killTime) {
        pcb->killTime = killTime;
    }
}

void readInput(void) {
    char line[LINE_SIZE];

    printf("Enter process details (<name> <pid> <burst_time> <io_start_time> <io_duration>).\n");
    printf("Press Enter on an empty line when done:\n");

    while (fgets(line, sizeof(line), stdin) != NULL) {
        if (isBlankLine(line)) {
            break;
        }

        if (isKillLine(line)) {
            addKillFromLine(line);
        } else {
            addProcessFromLine(line);
        }
    }

    printf("Enter KILL events (KILL <PID> <kill_time>). Press Enter on an empty line when done:\n");

    while (fgets(line, sizeof(line), stdin) != NULL) {
        if (isBlankLine(line)) {
            break;
        }

        if (isKillLine(line)) {
            addKillFromLine(line);
        } else {
            printf("Error: Invalid kill line. Use: KILL <PID> <kill_time>\n");
        }
    }
}

void terminateProcess(struct PCB *pcb, int time, int isKilled) {
    pcb->state = STATE_TERMINATED;
    pcb->completionTime = time;
    pcb->isKilled = isKilled;
    enqueue(&terminatedQueue, pcb);
    terminatedCount++;
}

void applyKills(int clock) {
    for (int processNo = 0; processNo < processCount; processNo++) {
        struct PCB *pcb = allProcesses[processNo];

        if (pcb->killTime != clock || pcb->state == STATE_TERMINATED) {
            continue;
        }

        if (pcb->state == STATE_READY) {
            removeFromQueue(&readyQueue, pcb);
        } else if (pcb->state == STATE_WAITING) {
            removeFromQueue(&waitingQueue, pcb);
        } else if (pcb->state == STATE_RUNNING) {
            runningProcess = NULL;
        }

        terminateProcess(pcb, clock, 1);
        printf("Time %d: %s (PID %d) was killed\n", clock, pcb->name, pcb->pid);
    }
}

void updateWaitingQueue(void) {
    struct QueueNode *current = waitingQueue.head;

    while (current != NULL) {
        current->pcb->ioRemaining--;
        current = current->next;
    }
}

void moveCompletedIoToReady(int clock) {
    struct QueueNode *current = waitingQueue.head;

    while (current != NULL) {
        struct QueueNode *nextNode = current->next;
        struct PCB *pcb = current->pcb;

        if (pcb->ioRemaining == 0) {
            removeFromQueue(&waitingQueue, pcb);
            pcb->state = STATE_READY;
            enqueue(&readyQueue, pcb);
            printf("Time %d: %s (PID %d) finished I/O and is ready\n", clock, pcb->name, pcb->pid);
        }

        current = nextNode;
    }
}

void runScheduler(void) {
    int clock = 0;
    int wasIdle = 0;

    printf("\nExecution Timeline:\n");

    while (terminatedCount < processCount) {
        applyKills(clock);

        if (terminatedCount >= processCount) {
            break;
        }

        if (runningProcess == NULL && readyQueue.head != NULL) {
            runningProcess = dequeue(&readyQueue);
            runningProcess->state = STATE_RUNNING;
            wasIdle = 0;
            printf("Time %d: %s (PID %d) is running\n", clock, runningProcess->name, runningProcess->pid);
        }

        if (runningProcess == NULL && !wasIdle) {
            wasIdle = 1;
            printf("Time %d: CPU is idle\n", clock);
        }

        waitOneTick();

        if (runningProcess != NULL) {
            runningProcess->executedTime++;
        }

        updateWaitingQueue();
        clock++;
        moveCompletedIoToReady(clock);

        if (runningProcess == NULL) {
            continue;
        }

        if (runningProcess->executedTime == runningProcess->burstTime) {
            terminateProcess(runningProcess, clock, 0);
            printf("Time %d: %s (PID %d) finished execution\n", clock, runningProcess->name, runningProcess->pid);
            runningProcess = NULL;
        } else if (runningProcess->ioDuration > 0 && runningProcess->executedTime == runningProcess->ioStart) {
            runningProcess->state = STATE_WAITING;
            runningProcess->ioRemaining = runningProcess->ioDuration;
            enqueue(&waitingQueue, runningProcess);
            printf("Time %d: %s (PID %d) started I/O for %d time units\n", clock, runningProcess->name,
                   runningProcess->pid, runningProcess->ioDuration);
            runningProcess = NULL;
        }
    }
}

void printReport(void) {
    struct PCB *finished[MAX_PROCESSES];
    int finishedCount = 0;
    int anyKilled = 0;

    while (terminatedQueue.head != NULL) {
        finished[finishedCount] = dequeue(&terminatedQueue);

        if (finished[finishedCount]->isKilled) {
            anyKilled = 1;
        }

        finishedCount++;
    }

    for (int position = 1; position < finishedCount; position++) {
        struct PCB *current = finished[position];
        int previousPosition = position - 1;

        while (previousPosition >= 0 && finished[previousPosition]->pid > current->pid) {
            finished[previousPosition + 1] = finished[previousPosition];
            previousPosition--;
        }

        finished[previousPosition + 1] = current;
    }

    printf("\nFinal Report:\n");

    if (anyKilled) {
        printf("%-6s %-14s %-6s %-5s %-14s %-11s %s\n", "PID", "Name", "CPU", "IO", "Status", "Turnaround", "Waiting");
    } else {
        printf("%-6s %-14s %-6s %-5s %-11s %s\n", "PID", "Name", "CPU", "IO", "Turnaround", "Waiting");
    }

    for (int position = 0; position < finishedCount; position++) {
        struct PCB *pcb = finished[position];
        char status[30];
        char turnaround[12];
        char waiting[12];

        if (pcb->isKilled) {
            sprintf(status, "KILLED at %d", pcb->completionTime);
            strcpy(turnaround, "-");
            strcpy(waiting, "-");
        } else {
            strcpy(status, "OK");
            sprintf(turnaround, "%d", pcb->completionTime);
            sprintf(waiting, "%d", pcb->completionTime - pcb->burstTime);
        }

        printf("%-6d %-14s %-6d %-5d ", pcb->pid, pcb->name, pcb->burstTime, pcb->ioDuration);

        if (anyKilled) {
            printf("%-14s ", status);
        }

        printf("%-11s %s\n", turnaround, waiting);
    }

    for (int position = 0; position < finishedCount; position++) {
        free(finished[position]);
    }
}

void freeHashMap(void) {
    for (int bucket = 0; bucket < TABLE_SIZE; bucket++) {
        struct HashEntry *current = table[bucket];

        while (current != NULL) {
            struct HashEntry *nextEntry = current->next;
            free(current);
            current = nextEntry;
        }
    }
}

int main(void) {
    readInput();

    if (processCount == 0) {
        printf("No processes to schedule.\n");
        return 0;
    }

    runScheduler();
    printReport();
    freeHashMap();
    return 0;
}
