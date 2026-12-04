#ifndef TASK_H
#define TASK_H
#define MAX_TASKS 10
#define TASK_STACK_SIZE (64 * 1024)

#include <stddef.h>

#if !defined(_WIN32)
#include <ucontext.h>
#endif

typedef enum{
    TASK_READY,
    TASK_RUNNING,
    TASK_BLOCKED,
    TASK_SLEEPING,
    TASK_TERMINATED
} TaskState;

typedef struct Mutex Mutex;
typedef struct Semaphore Semaphore;

typedef struct {
    int taskId;
    char taskName[50];
    TaskState state;
    int basePriority;
    int currentPriority;
    void (*taskFunction)(void);
    int sleepTicks;
    Mutex *ownedMutexes[MAX_TASKS];
    int ownedMutexCount;
    Mutex *waitingOnMutex;
    Semaphore *semaphoreGrant;
#if defined(_WIN32)
    void *nativeContext;
#else
    ucontext_t nativeContext;
#endif
    unsigned char stack[TASK_STACK_SIZE];
    size_t peakStackUsage;
    int contextInitialized;
} Task;

extern Task taskList[MAX_TASKS];
extern int taskCount;

void createTask(void (*taskFunction)(void), const char* name, int priority);
const char* getTaskStateName(TaskState s);
void yield();
void taskSleep(int ticks);
#endif
