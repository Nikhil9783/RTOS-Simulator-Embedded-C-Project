// task.c
#include <stdio.h>
#include <string.h>
#include "context.h"
#include "task.h"
#include "scheduler.h"
#include "utils.h"

Task taskList[MAX_TASKS];
int taskCount = 0;
extern int currentTaskIndex;

void createTask(void (*taskFunction)(void), const char *name, int priority)
{
    if (taskCount >= MAX_TASKS)
    {
        printf("[ERROR] Task limit reached !!!!\n");
        return;
    }

    Task *task = &taskList[taskCount];

    task->taskId = taskCount;
    const char *safeName = name != NULL ? name : "";
    strncpy(task->taskName, safeName, sizeof(task->taskName) - 1);
    task->taskName[sizeof(task->taskName) - 1] = '\0';
    task->taskFunction = taskFunction;
    task->state = TASK_READY; 
    task->basePriority = priority;
    task->currentPriority = priority;
    task->sleepTicks = 0;
    task->ownedMutexCount = 0;
    task->waitingOnMutex = NULL;
    task->semaphoreGrant = NULL;
    task->memoryLimit = TASK_DEFAULT_MEMORY_LIMIT;
    task->memoryUsed = 0;
    task->peakMemoryUsage = 0;
    for (int i = 0; i < MAX_TASKS; i++)
        task->ownedMutexes[i] = NULL;
    task->peakStackUsage = 0;
    task->contextInitialized = 0;

    if (!contextInitTask(task))
    {
        printf("[ERROR] Failed to initialize context for task %s\n", task->taskName);
        return;
    }

    printf("[KERNEL] Task Created: ID=%d | Name=%s | Priority=%d\n",
           task->taskId, task->taskName, task->basePriority);

    taskCount++;
}

void taskContextEntry(int taskId)
{
    if (taskId < 0 || taskId >= taskCount)
        return;

    Task *task = &taskList[taskId];
    if (task->taskFunction != NULL)
        task->taskFunction();

    task->state = TASK_TERMINATED;
}

const char *getTaskStateName(TaskState s)
{
    switch (s)
    {
    case TASK_READY:
        return "READY";
    case TASK_RUNNING:
        return "RUNNING";
    case TASK_BLOCKED:
        return "BLOCKED";
    case TASK_SLEEPING:
        return "SLEEPING";
    case TASK_TERMINATED:
        return "TERMINATED";
    default:
        return "UNKNOWN";
    }
}

void yield()
{
    if (currentTaskIndex < 0)
        return;

    Task *task = &taskList[currentTaskIndex];
    task->state = TASK_READY;
    contextSwitchToScheduler(task);
}

void taskSleep(int ticks)
{
    if (currentTaskIndex >= 0)
    {
        Task *task = &taskList[currentTaskIndex];
        if (ticks <= 0)
        {
            yield();
            return;
        }

        task->state = TASK_SLEEPING;
        task->sleepTicks = ticks;
        printf("[SLEEP] Task %s sleeping for %d ticks\n", task->taskName, ticks);
        contextSwitchToScheduler(task);
    }
}

int taskSetMemoryLimit(Task *task, size_t limit)
{
    if (task == NULL || limit < task->memoryUsed)
        return -1;

    task->memoryLimit = limit;
    return 0;
}

int taskMemoryReserve(Task *task, size_t bytes)
{
    if (task == NULL || task->memoryUsed > task->memoryLimit ||
        bytes > task->memoryLimit - task->memoryUsed)
        return -1;

    task->memoryUsed += bytes;
    if (task->memoryUsed > task->peakMemoryUsage)
        task->peakMemoryUsage = task->memoryUsed;
    return 0;
}

int taskMemoryRelease(Task *task, size_t bytes)
{
    if (task == NULL || bytes > task->memoryUsed)
        return -1;

    task->memoryUsed -= bytes;
    return 0;
}
