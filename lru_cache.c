#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_CAPACITY 1000
#define TABLE_SIZE 1009
#define MAX_DATA_LENGTH 100
#define MAX_COMMAND_LENGTH 20

struct Node {
    int key;
    char data[MAX_DATA_LENGTH];
    struct Node *previous;
    struct Node *next;
};

struct HashEntry {
    int key;
    struct Node *node;
    struct HashEntry *next;
};

struct HashEntry *table[TABLE_SIZE];
struct Node *head = NULL;
struct Node *tail = NULL;
int capacity = 0;
int cacheSize = 0;

int getBucket(int key) {
    return ((key % TABLE_SIZE) + TABLE_SIZE) % TABLE_SIZE;
}

struct HashEntry *findEntry(int key) {
    struct HashEntry *current = table[getBucket(key)];

    while (current != NULL) {
        if (current->key == key) {
            return current;
        }

        current = current->next;
    }

    return NULL;
}

void addEntry(int key, struct Node *node) {
    int bucket = getBucket(key);
    struct HashEntry *entry = malloc(sizeof(struct HashEntry));

    if (entry == NULL) {
        printf("Error: Memory allocation failed.\n");
        exit(1);
    }

    entry->key = key;
    entry->node = node;
    entry->next = table[bucket];
    table[bucket] = entry;
}

void removeEntry(int key) {
    int bucket = getBucket(key);
    struct HashEntry *current = table[bucket];
    struct HashEntry *previousEntry = NULL;

    while (current != NULL) {
        if (current->key == key) {
            if (previousEntry == NULL) {
                table[bucket] = current->next;
            } else {
                previousEntry->next = current->next;
            }

            free(current);
            return;
        }

        previousEntry = current;
        current = current->next;
    }
}

void addToFront(struct Node *node) {
    node->previous = NULL;
    node->next = head;

    if (head != NULL) {
        head->previous = node;
    }

    head = node;

    if (tail == NULL) {
        tail = node;
    }
}

void removeFromList(struct Node *node) {
    if (node->previous != NULL) {
        node->previous->next = node->next;
    } else {
        head = node->next;
    }

    if (node->next != NULL) {
        node->next->previous = node->previous;
    } else {
        tail = node->previous;
    }
}

void moveToFront(struct Node *node) {
    if (node == head) {
        return;
    }

    removeFromList(node);
    addToFront(node);
}

void clearCache(void) {
    struct Node *current = head;

    while (current != NULL) {
        struct Node *nextNode = current->next;
        removeEntry(current->key);
        free(current);
        current = nextNode;
    }

    head = NULL;
    tail = NULL;
    cacheSize = 0;
    capacity = 0;
}

void createCache(int newCapacity) {
    clearCache();
    capacity = newCapacity;
}

char *get(int key) {
    struct HashEntry *entry = findEntry(key);

    if (entry == NULL) {
        return NULL;
    }

    moveToFront(entry->node);
    return entry->node->data;
}

void put(int key, char *value) {
    struct HashEntry *entry = findEntry(key);

    if (entry != NULL) {
        strcpy(entry->node->data, value);
        moveToFront(entry->node);
        return;
    }

    struct Node *newNode = malloc(sizeof(struct Node));

    if (newNode == NULL) {
        printf("Error: Memory allocation failed.\n");
        exit(1);
    }

    newNode->key = key;
    strcpy(newNode->data, value);
    addToFront(newNode);
    addEntry(key, newNode);
    cacheSize++;

    if (cacheSize > capacity) {
        struct Node *leastUsed = tail;

        removeFromList(leastUsed);
        removeEntry(leastUsed->key);
        free(leastUsed);
        cacheSize--;
    }
}

void skipRestOfLine(void) {
    int character = getchar();

    while (character != '\n' && character != EOF) {
        character = getchar();
    }
}

int main(void) {
    char command[MAX_COMMAND_LENGTH];

    while (scanf("%19s", command) == 1) {
        if (strcmp(command, "exit") == 0) {
            break;
        } else if (strcmp(command, "createCache") == 0) {
            int newCapacity;

            if (scanf("%d", &newCapacity) != 1 || newCapacity < 1 || newCapacity > MAX_CAPACITY) {
                printf("Invalid capacity. Enter a number from 1 to %d.\n", MAX_CAPACITY);
            } else {
                createCache(newCapacity);
            }
        } else if (strcmp(command, "put") == 0) {
            int key;
            char value[MAX_DATA_LENGTH];

            if (scanf("%d %99s", &key, value) != 2) {
                printf("Invalid put command. Use: put <key> <data>\n");
            } else if (capacity == 0) {
                printf("Error: Create the cache first.\n");
            } else {
                put(key, value);
            }
        } else if (strcmp(command, "get") == 0) {
            int key;

            if (scanf("%d", &key) != 1) {
                printf("Invalid get command. Use: get <key>\n");
            } else if (capacity == 0) {
                printf("Error: Create the cache first.\n");
            } else {
                char *data = get(key);

                if (data == NULL) {
                    printf("NULL\n");
                } else {
                    printf("%s\n", data);
                }
            }
        } else {
            printf("Invalid command.\n");
        }

        skipRestOfLine();
    }

    clearCache();
    return 0;
}
