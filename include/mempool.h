#ifndef MEMPOOL_H
#define MEMPOOL_H

#include <stddef.h>
#include "task.h"

#define MEMPOOL_BLOCK_COUNT 32
#define MEMPOOL_BLOCK_SIZE 64

void mempool_init(void);
void *mempool_alloc(void);
void *mempool_allocForTask(Task *owner);
char *mempool_allocString(const char *message);
int mempool_free(void *block);
size_t mempool_available(void);

#endif
