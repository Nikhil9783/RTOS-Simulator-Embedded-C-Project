#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ipc.h"
#include "mempool.h"
#include "scheduler.h"

static void expect(int condition, const char *message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(EXIT_FAILURE);
    }
}

int main(void)
{
    void *blocks[MEMPOOL_BLOCK_COUNT];
    MessageQueue queue;
    void *received = NULL;

        createTask(NULL, "PoolOwner", 1);
        createTask(NULL, "PoolConsumer", 1);
        expect(taskSetMemoryLimit(&taskList[0], MEMPOOL_BLOCK_SIZE) == 0,
            "owner accepts a one-block simulated quota");

    expect(mempool_available() == 0, "pool reports unavailable before initialization");
    expect(mempool_alloc() == NULL, "allocation fails before initialization");

    mempool_init();
    expect(mempool_available() == MEMPOOL_BLOCK_COUNT, "pool starts with all blocks free");

        currentTaskIndex = taskList[0].taskId;
        void *ownedBlock = mempool_alloc();
        currentTaskIndex = -1;
        expect(ownedBlock != NULL, "running task allocates a pool block within its quota");
        expect(taskList[0].memoryUsed == MEMPOOL_BLOCK_SIZE,
            "pool allocation charges the allocating task");
        expect(mempool_allocForTask(&taskList[0]) == NULL,
            "task quota prevents allocating another pool block");
        currentTaskIndex = taskList[1].taskId;
        expect(mempool_free(ownedBlock) == 0, "another task can free the owner's block");
        currentTaskIndex = -1;
        expect(taskList[0].memoryUsed == 0,
            "free releases quota to the original allocating task");

            currentTaskIndex = taskList[0].taskId;
            ownedBlock = mempool_alloc();
            currentTaskIndex = -1;
            expect(ownedBlock != NULL && taskList[0].memoryUsed == MEMPOOL_BLOCK_SIZE,
                "task quota is charged before pool reset");
            mempool_init();
            expect(taskList[0].memoryUsed == 0,
                "pool reinitialization releases outstanding owner quota");
            expect(mempool_available() == MEMPOOL_BLOCK_COUNT,
                "pool reinitialization restores every block");

    for (size_t i = 0; i < MEMPOOL_BLOCK_COUNT; i++)
    {
        blocks[i] = mempool_alloc();
        expect(blocks[i] != NULL, "allocation succeeds until the pool is exhausted");
        for (size_t j = 0; j < i; j++)
            expect(blocks[i] != blocks[j], "each allocation returns a unique block");
    }

    expect(mempool_available() == 0, "all blocks are marked allocated");
    expect(mempool_alloc() == NULL, "allocation fails when all blocks are used");
    expect(mempool_free(NULL) == -1, "free rejects a null pointer");
    expect(mempool_free((unsigned char *)blocks[0] + 1) == -1,
           "free rejects an interior pointer");

    expect(mempool_free(blocks[0]) == 0, "free returns an allocated block");
    expect(mempool_free(blocks[0]) == -1, "free rejects a duplicate release");
    expect(mempool_available() == 1, "free increases the available count once");
    expect(mempool_alloc() == blocks[0], "freed block can be allocated again");

    for (size_t i = 0; i < MEMPOOL_BLOCK_COUNT; i++)
        expect(mempool_free(blocks[i]) == 0, "all allocated blocks can be released");
    expect(mempool_available() == MEMPOOL_BLOCK_COUNT, "all blocks are free again");

    mempool_init();
    initQueue(&queue);
    char *message = mempool_alloc();
    expect(message != NULL, "pool supplies a message block");
    strcpy(message, "zero-copy, with \"quotes\"");
    expect(sendMessage(&queue, message) == 0, "queue accepts a pool message");
    expect(receiveMessage(&queue, &received) == 0, "queue returns the pool message");
    expect(received == message, "queue forwards the same pointer without copying");
    expect(strcmp((char *)received, "zero-copy, with \"quotes\"") == 0,
           "message data remains intact through queue transfer");
    expect(mempool_free(received) == 0, "consumer can return the received block");

    expect(mempool_allocString(NULL) == NULL, "string helper rejects NULL input");
    char oversized[MEMPOOL_BLOCK_SIZE + 8];
    memset(oversized, 'A', sizeof(oversized) - 1);
    oversized[sizeof(oversized) - 1] = '\0';
    expect(mempool_allocString(oversized) == NULL,
           "string helper rejects strings that exceed block capacity");
    char *copied = mempool_allocString("pooled text");
    expect(copied != NULL && strcmp(copied, "pooled text") == 0,
           "string helper allocates and copies bounded strings");
    expect(mempool_free(copied) == 0, "string helper allocation can be freed");

    puts("PASS: fixed memory pool and zero-copy IPC");
    return EXIT_SUCCESS;
}
