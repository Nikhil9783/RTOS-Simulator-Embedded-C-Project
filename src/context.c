#include <stdint.h>
#include <string.h>
#include "context.h"

#if defined(_WIN32)
#include <windows.h>

static void *schedulerFiber;

static VOID CALLBACK taskFiberEntry(LPVOID argument)
{
    Task *task = (Task *)argument;
    taskContextEntry(task->taskId);
    SwitchToFiber(schedulerFiber);
}

static int initializeSchedulerContext(void)
{
    if (schedulerFiber != NULL)
        return 1;

    schedulerFiber = ConvertThreadToFiber(NULL);
    return schedulerFiber != NULL;
}

int contextInitTask(Task *task)
{
    if (task == NULL)
        return 0;

    task->nativeContext = CreateFiber(TASK_STACK_SIZE, taskFiberEntry, task);
    task->contextInitialized = task->nativeContext != NULL;
    return task->contextInitialized;
}

void contextSwitchToTask(Task *task)
{
    if (task != NULL && task->nativeContext != NULL && initializeSchedulerContext())
        SwitchToFiber(task->nativeContext);
}

void contextSwitchToScheduler(Task *task)
{
    (void)task;
    if (schedulerFiber != NULL)
        SwitchToFiber(schedulerFiber);
}

void contextDestroyTask(Task *task)
{
    if (task != NULL && task->nativeContext != NULL)
    {
        DeleteFiber(task->nativeContext);
        task->nativeContext = NULL;
        task->contextInitialized = 0;
    }
}

int contextStackWatermarkSupported(void)
{
    return 0;
}

size_t contextStackHighWater(const Task *task)
{
    (void)task;
    return 0;
}

#else
#include <ucontext.h>
#include "scheduler.h"

static ucontext_t schedulerContext;

static void startTaskContext(void)
{
    taskContextEntry(getCurrentTaskId());
}

int contextInitTask(Task *task)
{
    if (task == NULL)
        return 0;

    memset(task->stack, 0xDE, sizeof(task->stack));
    if (getcontext(&task->nativeContext) == -1)
        return 0;

    task->nativeContext.uc_stack.ss_sp = task->stack;
    task->nativeContext.uc_stack.ss_size = sizeof(task->stack);
    task->nativeContext.uc_stack.ss_flags = 0;
    task->nativeContext.uc_link = &schedulerContext;
    makecontext(&task->nativeContext, startTaskContext, 0);
    task->contextInitialized = 1;
    return 1;
}

void contextSwitchToTask(Task *task)
{
    if (task != NULL && task->contextInitialized)
        swapcontext(&schedulerContext, &task->nativeContext);
}

void contextSwitchToScheduler(Task *task)
{
    if (task != NULL && task->contextInitialized)
        swapcontext(&task->nativeContext, &schedulerContext);
}

void contextDestroyTask(Task *task)
{
    if (task != NULL)
        task->contextInitialized = 0;
}

static int stackGrowsDownFrom(volatile unsigned char *parentAddress)
{
    volatile unsigned char child;
    return (uintptr_t)&child < (uintptr_t)parentAddress;
}

static int stackGrowsDown(void)
{
    volatile unsigned char parent;
    return stackGrowsDownFrom(&parent);
}

int contextStackWatermarkSupported(void)
{
    return 1;
}

size_t contextStackHighWater(const Task *task)
{
    if (task == NULL)
        return 0;

    size_t untouched = 0;
    if (stackGrowsDown())
    {
        while (untouched < sizeof(task->stack) && task->stack[untouched] == 0xDE)
            untouched++;
    }
    else
    {
        while (untouched < sizeof(task->stack) &&
               task->stack[sizeof(task->stack) - untouched - 1] == 0xDE)
            untouched++;
    }

    return sizeof(task->stack) - untouched;
}
#endif
