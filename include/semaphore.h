#ifndef SEMAPHORE_H
#define SEMAPHORE_H
#include "task.h"

struct Semaphore {
    int count;
    Task *waitingTasks[MAX_TASKS];
    int waitingCount;
};
typedef struct Semaphore semaphore;

void semaphoreInit(semaphore *s, int initialCount);
void semaphoreWait(semaphore *s, Task *t);
void semaphoreSignal(semaphore *s);


#endif