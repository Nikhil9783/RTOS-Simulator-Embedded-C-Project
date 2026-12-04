#ifndef MUTEX_H
#define MUTEX_H

#include "task.h"

#define MUTEX_ACQUIRED 0
#define MUTEX_BLOCKED 1
#define MUTEX_ERROR (-1)

struct Mutex
{
    Task *owner;
    Task *waitingTasks[MAX_TASKS];
    int waitingCount;
    Task *handoffTask;
};

void mutexInit(Mutex *lock);
/* A running task suspends while blocked; external callers receive MUTEX_BLOCKED. */
int mutexLock(Mutex *lock, Task *task);
int mutexUnlock(Mutex *lock, Task *task);

#endif
