#include <stdint.h>
#include <string.h>
#include "mempool.h"
#include "scheduler.h"

static unsigned char pool[MEMPOOL_BLOCK_COUNT][MEMPOOL_BLOCK_SIZE];
static unsigned char allocated[MEMPOOL_BLOCK_COUNT];
static Task *blockOwners[MEMPOOL_BLOCK_COUNT];
static void *freeHead;
static size_t availableBlocks;
static int initialized;

static int getBlockIndex(const void *block, size_t *index)
{
    uintptr_t base = (uintptr_t)&pool[0][0];
    uintptr_t address = (uintptr_t)block;
    uintptr_t poolEnd = base + sizeof(pool);

    if (block == NULL || address < base || address >= poolEnd)
        return 0;

    uintptr_t offset = address - base;
    if (offset % MEMPOOL_BLOCK_SIZE != 0)
        return 0;

    *index = (size_t)(offset / MEMPOOL_BLOCK_SIZE);
    return 1;
}

void mempool_init(void)
{
    if (initialized)
    {
        for (size_t i = 0; i < MEMPOOL_BLOCK_COUNT; i++)
            if (allocated[i] && blockOwners[i] != NULL)
                taskMemoryRelease(blockOwners[i], MEMPOOL_BLOCK_SIZE);
    }

    freeHead = NULL;
    availableBlocks = MEMPOOL_BLOCK_COUNT;
    initialized = 1;

    for (size_t i = 0; i < MEMPOOL_BLOCK_COUNT; i++)
    {
        allocated[i] = 0;
        blockOwners[i] = NULL;
    }

    for (size_t i = MEMPOOL_BLOCK_COUNT; i > 0; i--)
    {
        void *block = pool[i - 1];
        memcpy(block, &freeHead, sizeof(freeHead));
        freeHead = block;
    }
}

void *mempool_alloc(void)
{
    Task *owner = NULL;
    if (currentTaskIndex >= 0 && currentTaskIndex < taskCount)
        owner = &taskList[currentTaskIndex];

    return mempool_allocForTask(owner);
}

void *mempool_allocForTask(Task *owner)
{
    if (!initialized || freeHead == NULL)
        return NULL;

    void *block = freeHead;
    size_t index;
    if (!getBlockIndex(block, &index) || allocated[index])
        return NULL;

    if (owner != NULL && taskMemoryReserve(owner, MEMPOOL_BLOCK_SIZE) != 0)
        return NULL;

    memcpy(&freeHead, block, sizeof(freeHead));
    allocated[index] = 1;
    blockOwners[index] = owner;
    availableBlocks--;
    return block;
}

char *mempool_allocString(const char *message)
{
    if (message == NULL)
        return NULL;

    size_t length = strlen(message);
    if (length >= MEMPOOL_BLOCK_SIZE)
        return NULL;

    char *copy = mempool_alloc();
    if (copy != NULL)
        memcpy(copy, message, length + 1);
    return copy;
}

int mempool_free(void *block)
{
    size_t index;
    if (!initialized || !getBlockIndex(block, &index) || !allocated[index])
        return -1;

    if (blockOwners[index] != NULL &&
        taskMemoryRelease(blockOwners[index], MEMPOOL_BLOCK_SIZE) != 0)
        return -1;

    memcpy(block, &freeHead, sizeof(freeHead));
    freeHead = block;
    allocated[index] = 0;
    blockOwners[index] = NULL;
    availableBlocks++;
    return 0;
}

size_t mempool_available(void)
{
    return initialized ? availableBlocks : 0;
}
