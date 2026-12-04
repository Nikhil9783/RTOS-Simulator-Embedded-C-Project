#include <stdio.h>
#include <stdlib.h>
#include "mutex.h"
#include "scheduler.h"
#include "task.h"

static int runOrder[4];
static int runCount;

static void recordRun(void)
{
    runOrder[runCount++] = getCurrentTaskId();
}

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
    Mutex inversionLock;
    Mutex firstLock;
    Mutex secondLock;

    createTask(recordRun, "LowPriority", 1);
    createTask(recordRun, "MediumPriority", 3);
    createTask(recordRun, "HighPriority", 5);

    mutexInit(&inversionLock);
    expect(mutexLock(&inversionLock, &taskList[0]) == MUTEX_ACQUIRED,
           "low-priority task acquires an available mutex");
    expect(mutexLock(&inversionLock, &taskList[0]) == MUTEX_ERROR,
           "mutex rejects recursive acquisition");
    expect(mutexLock(&inversionLock, &taskList[2]) == MUTEX_BLOCKED,
           "high-priority task blocks on the owned mutex");
    expect(taskList[0].currentPriority == taskList[2].basePriority,
           "mutex owner inherits the waiter's priority");
    expect(taskList[2].state == TASK_BLOCKED, "blocked waiter is not schedulable");

    runScheduler();
    expect(runCount == 1 && runOrder[0] == taskList[0].taskId,
           "scheduler selects the boosted owner over a medium-priority task");

    expect(mutexUnlock(&inversionLock, &taskList[0]) == MUTEX_ACQUIRED,
           "owner can release the mutex");
    expect(taskList[0].currentPriority == taskList[0].basePriority,
           "owner returns to base priority after release");
    expect(inversionLock.owner == &taskList[2], "mutex ownership is handed to the waiter");
    expect(taskList[2].state == TASK_READY, "handoff wakes the waiter");
    runScheduler();
    expect(runCount == 2 && runOrder[1] == taskList[2].taskId,
           "scheduler runs the awakened high-priority task next");
    expect(mutexLock(&inversionLock, &taskList[2]) == MUTEX_ACQUIRED,
           "awakened task consumes the mutex handoff");
    expect(mutexUnlock(&inversionLock, &taskList[2]) == MUTEX_ACQUIRED,
           "new owner can release the mutex");
    expect(mutexUnlock(&inversionLock, &taskList[1]) == MUTEX_ERROR,
           "non-owner cannot release a mutex");

    mutexInit(&firstLock);
    mutexInit(&secondLock);
    expect(mutexLock(&firstLock, &taskList[0]) == MUTEX_ACQUIRED,
           "low task acquires first mutex for chained inheritance");
    expect(mutexLock(&secondLock, &taskList[1]) == MUTEX_ACQUIRED,
           "medium task acquires second mutex for chained inheritance");
    expect(mutexLock(&firstLock, &taskList[1]) == MUTEX_BLOCKED,
           "medium task blocks while owning another mutex");
    expect(taskList[0].currentPriority == taskList[1].basePriority,
           "medium waiter's priority propagates to first owner");
    expect(mutexLock(&secondLock, &taskList[2]) == MUTEX_BLOCKED,
           "high task blocks on medium task's mutex");
    expect(taskList[1].currentPriority == taskList[2].basePriority,
           "high priority is inherited by the intermediate owner");
    expect(taskList[0].currentPriority == taskList[2].basePriority,
           "priority inheritance propagates through a wait chain");

    expect(mutexUnlock(&firstLock, &taskList[0]) == MUTEX_ACQUIRED,
           "first owner releases to the blocked intermediate task");
    expect(taskList[0].currentPriority == taskList[0].basePriority,
           "first owner restores after releasing its contended mutex");
    expect(firstLock.owner == &taskList[1], "first mutex is handed to intermediate task");
    expect(taskList[1].currentPriority == taskList[2].basePriority,
           "intermediate task retains inheritance while holding a contended mutex");

    expect(mutexUnlock(&secondLock, &taskList[1]) == MUTEX_ACQUIRED,
           "intermediate task releases second mutex");
    expect(taskList[1].currentPriority == taskList[1].basePriority,
           "intermediate task restores after its final inherited wait ends");
    expect(secondLock.owner == &taskList[2], "second mutex is handed to high-priority task");
    expect(mutexLock(&firstLock, &taskList[1]) == MUTEX_ACQUIRED,
           "intermediate task consumes first mutex handoff");
    expect(mutexUnlock(&firstLock, &taskList[1]) == MUTEX_ACQUIRED,
           "intermediate task releases first mutex");
    expect(mutexLock(&secondLock, &taskList[2]) == MUTEX_ACQUIRED,
           "high task consumes second mutex handoff");
    expect(mutexUnlock(&secondLock, &taskList[2]) == MUTEX_ACQUIRED,
           "high task releases second mutex");

    puts("PASS: mutex priority inheritance and handoff");
    return EXIT_SUCCESS;
}
