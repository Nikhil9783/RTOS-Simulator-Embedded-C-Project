#include <stdio.h>
#include "context.h"
#include "mutex.h"
#include "scheduler.h"

static void removeOwnedMutex(Task *task, Mutex *lock)
{
    for (int i = 0; i < task->ownedMutexCount; i++)
    {
        if (task->ownedMutexes[i] == lock)
        {
            for (int j = i + 1; j < task->ownedMutexCount; j++)
                task->ownedMutexes[j - 1] = task->ownedMutexes[j];
            task->ownedMutexes[--task->ownedMutexCount] = NULL;
            return;
        }
    }
}

static int addOwnedMutex(Task *task, Mutex *lock)
{
    if (task->ownedMutexCount >= MAX_TASKS)
        return 0;

    task->ownedMutexes[task->ownedMutexCount++] = lock;
    return 1;
}

static void removeWaiter(Mutex *lock, int index)
{
    Task *task = lock->waitingTasks[index];
    if (task != NULL && task->waitingOnMutex == lock)
        task->waitingOnMutex = NULL;

    for (int i = index + 1; i < lock->waitingCount; i++)
        lock->waitingTasks[i - 1] = lock->waitingTasks[i];

    lock->waitingTasks[--lock->waitingCount] = NULL;
}

static void discardStaleWaiters(Mutex *lock)
{
    for (int i = 0; i < lock->waitingCount;)
    {
        Task *task = lock->waitingTasks[i];
        if (task == NULL || task->state != TASK_BLOCKED || task->waitingOnMutex != lock)
            removeWaiter(lock, i);
        else
            i++;
    }
}

static void refreshPriority(Task *task, int depth)
{
    if (task == NULL || depth >= MAX_TASKS)
        return;

    int effectivePriority = task->basePriority;
    for (int i = 0; i < task->ownedMutexCount; i++)
    {
        Mutex *heldLock = task->ownedMutexes[i];
        discardStaleWaiters(heldLock);
        for (int j = 0; j < heldLock->waitingCount; j++)
        {
            Task *waiter = heldLock->waitingTasks[j];
            if (waiter->currentPriority > effectivePriority)
                effectivePriority = waiter->currentPriority;
        }
    }

    int priorityChanged = task->currentPriority != effectivePriority;
    task->currentPriority = effectivePriority;

    if (priorityChanged && task->waitingOnMutex != NULL && task->waitingOnMutex->owner != NULL)
        refreshPriority(task->waitingOnMutex->owner, depth + 1);
}

void mutexInit(Mutex *lock)
{
    if (lock == NULL)
        return;

    lock->owner = NULL;
    lock->waitingCount = 0;
    lock->handoffTask = NULL;
    for (int i = 0; i < MAX_TASKS; i++)
        lock->waitingTasks[i] = NULL;
}

int mutexLock(Mutex *lock, Task *task)
{
    if (lock == NULL || task == NULL)
        return MUTEX_ERROR;

    discardStaleWaiters(lock);
    if (lock->owner != NULL)
        refreshPriority(lock->owner, 0);

    if (lock->owner == task)
    {
        if (lock->handoffTask == task)
        {
            lock->handoffTask = NULL;
            return MUTEX_ACQUIRED;
        }
        return MUTEX_ERROR;
    }

    for (int i = 0; i < lock->waitingCount; i++)
    {
        if (lock->waitingTasks[i] == task)
        {
            task->state = TASK_BLOCKED;
            return MUTEX_BLOCKED;
        }
    }

    if (task->state == TASK_BLOCKED || task->waitingOnMutex != NULL ||
        task->ownedMutexCount >= MAX_TASKS)
        return MUTEX_ERROR;

    if (lock->owner == NULL)
    {
        lock->owner = task;
        if (!addOwnedMutex(task, lock))
        {
            lock->owner = NULL;
            return MUTEX_ERROR;
        }
        return MUTEX_ACQUIRED;
    }

    if (lock->waitingCount >= MAX_TASKS)
        return MUTEX_ERROR;

    task->waitingOnMutex = lock;
    task->state = TASK_BLOCKED;
    lock->waitingTasks[lock->waitingCount++] = task;
    refreshPriority(lock->owner, 0);
    printf("[MUTEX] Task %s blocked on %s; owner priority is now %d\n",
           task->taskName, lock->owner->taskName, lock->owner->currentPriority);

    if (currentTaskIndex == task->taskId)
    {
        contextSwitchToScheduler(task);
        if (lock->owner == task && lock->handoffTask == task)
        {
            lock->handoffTask = NULL;
            return MUTEX_ACQUIRED;
        }
    }

    return MUTEX_BLOCKED;
}

int mutexUnlock(Mutex *lock, Task *task)
{
    if (lock == NULL || task == NULL || lock->owner != task)
        return MUTEX_ERROR;

    removeOwnedMutex(task, lock);
    lock->owner = NULL;
    lock->handoffTask = NULL;
    discardStaleWaiters(lock);
    refreshPriority(task, 0);

    if (lock->waitingCount > 0)
    {
        int selected = 0;
        for (int i = 1; i < lock->waitingCount; i++)
        {
            if (lock->waitingTasks[i]->currentPriority > lock->waitingTasks[selected]->currentPriority)
                selected = i;
        }

        Task *nextOwner = lock->waitingTasks[selected];
        removeWaiter(lock, selected);
        if (!addOwnedMutex(nextOwner, lock))
            return MUTEX_ERROR;

        lock->owner = nextOwner;
        lock->handoffTask = nextOwner;
        nextOwner->state = TASK_READY;
        refreshPriority(nextOwner, 0);
        printf("[MUTEX] Ownership of mutex handed to %s\n", nextOwner->taskName);
    }

    return MUTEX_ACQUIRED;
}
