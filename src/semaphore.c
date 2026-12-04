// What is semaphore ?
//  It's a signal based locking mech. that helps coordinate access to shared resource or condition between tasks.

//  Ex: 
// Task A -> waits for sensor data
//  ISR or TASK B -> posts to the semaphore 
//  Now TASK A can proceed

// Ex 2 : 2 tasks need to access UART(shared resource)
//     Semaphore ensures only one task uses it at a time(mutex - style)

//     Function                 Role

// Semaphore struct  ===>       Holds count and a waiting task list
// SemaphoreInit()   ===>       Initializes a semaphore with count
// semaphoreWait()   ===>       Called by a task that wants to use resource
// semaphoreSignal() ===>       Called when the resource is released (or free again)

#include <stdio.h>
#include "context.h"
#include "scheduler.h"
#include "semaphore.h"

static void removeWaiter(semaphore *s, int index)
{
    for (int i = index + 1; i < s->waitingCount; i++)
        s->waitingTasks[i - 1] = s->waitingTasks[i];

    s->waitingTasks[--s->waitingCount] = NULL;
}

static void discardStaleWaiters(semaphore *s)
{
    for (int i = 0; i < s->waitingCount;)
    {
        if (s->waitingTasks[i] == NULL || s->waitingTasks[i]->state != TASK_BLOCKED)
            removeWaiter(s, i);
        else
            i++;
    }
}

void semaphoreInit(semaphore *s, int initialCount)
{
    if (s == NULL)
        return;

    s->count = initialCount > 0 ? initialCount : 0;
    s->waitingCount = 0;
    for (int i = 0; i < MAX_TASKS; i++)
        s->waitingTasks[i] = NULL;
}

void semaphoreWait(semaphore *s, Task *t)
{
    if (s == NULL || t == NULL)
        return;

    discardStaleWaiters(s);

    for (int i = 0; i < s->waitingCount; i++)
    {
        if (s->waitingTasks[i] == t)
        {
            if (t->state == TASK_BLOCKED && t->semaphoreGrant == s)
            {
                t->semaphoreGrant = NULL;
                return;
            }
            if (t->state != TASK_BLOCKED)
                t->state = TASK_BLOCKED;
            return;
        }
    }

    if (t->semaphoreGrant == s)
    {
        t->semaphoreGrant = NULL;
        return;
    }

    if (t->state == TASK_BLOCKED)
        return;

    if (s->count > 0)
    {
        s->count--;
        return;
    }

    if (s->waitingCount >= MAX_TASKS)
    {
        printf("[SEMAPHORE] Wait queue full; task %s was not blocked\n", t->taskName);
        return;
    }

    printf("[SEMAPHORE] Task %s is blocked waiting\n", t->taskName);
    t->state = TASK_BLOCKED;
    s->waitingTasks[s->waitingCount++] = t;

    while (currentTaskIndex == t->taskId)
    {
        contextSwitchToScheduler(t);
        if (t->semaphoreGrant == s)
        {
            t->semaphoreGrant = NULL;
            return;
        }
        if (s->count > 0)
        {
            s->count--;
            return;
        }
        discardStaleWaiters(s);
        if (s->waitingCount >= MAX_TASKS)
        {
            printf("[SEMAPHORE] Wait queue full; task %s was not blocked\n", t->taskName);
            return;
        }
        t->state = TASK_BLOCKED;
        s->waitingTasks[s->waitingCount++] = t;
    }
}

void semaphoreSignal(semaphore *s)
{
    if (s == NULL)
        return;

    discardStaleWaiters(s);
    if (s->waitingCount > 0)
    {
        Task *task = s->waitingTasks[0];
        removeWaiter(s, 0);
        task->semaphoreGrant = s;
        task->state = TASK_READY;
        printf("[SEMAPHORE] Waking up task: %s\n", task->taskName);
    }
    else
        s->count++;
}
