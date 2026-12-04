#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "semaphore.h"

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
    semaphore lock;
    semaphore independentLock;
    semaphore fullLock;
    Task overflowTask = {0};

    createTask(NULL, "FirstTask", 1);
    createTask(NULL, "SecondTask", 1);
    createTask(NULL, "ThirdTask", 1);
    createTask(NULL, "FourthTask", 1);
    for (int i = 4; i < MAX_TASKS; i++)
        createTask(NULL, "QueueTask", 1);

    semaphoreInit(&lock, 1);
    expect(lock.count == 1, "semaphore stores its initial count");
    semaphoreInit(&independentLock, 0);

    semaphoreWait(&lock, &taskList[0]);
    expect(lock.count == 0, "successful wait consumes the semaphore");
    expect(taskList[0].state == TASK_READY, "successful wait does not block the task");

    taskList[0].state = TASK_BLOCKED;
    semaphoreWait(&lock, &taskList[1]);
    semaphoreWait(&lock, &taskList[1]);
    expect(taskList[1].state == TASK_BLOCKED, "wait blocks when the semaphore is unavailable");
    expect(lock.waitingCount == 1, "repeated wait does not duplicate a waiter");
    semaphoreWait(&independentLock, &taskList[0]);
    expect(independentLock.waitingCount == 0, "already blocked task cannot wait on another semaphore");
    expect(taskList[0].state == TASK_BLOCKED, "wait does not change an already blocked task");

    semaphoreWait(&lock, &taskList[2]);
    semaphoreWait(&independentLock, &taskList[3]);
    expect(lock.waitingCount == 2, "multiple waiters are queued");

    semaphoreSignal(&independentLock);
    expect(taskList[3].state == TASK_READY, "signal wakes a waiter on its own semaphore");
    expect(taskList[2].state == TASK_BLOCKED, "signal does not wake a different semaphore waiter");

    semaphoreSignal(&lock);
    expect(lock.count == 0, "signal transfers its permit directly to a waiter");
    expect(taskList[0].state == TASK_BLOCKED, "signal does not wake unrelated blocked tasks");
    expect(taskList[1].state == TASK_READY, "signal wakes the first queued task");
    expect(taskList[2].state == TASK_BLOCKED, "first signal leaves the next waiter blocked");
    expect(lock.waitingCount == 1, "first signal removes exactly one waiter");

    semaphoreSignal(&lock);
    expect(taskList[2].state == TASK_READY, "next signal wakes the next queued task");
    expect(lock.count == 0, "second permit is transferred directly to the next waiter");
    expect(lock.waitingCount == 0, "all waiters are removed after they are signaled");

    semaphoreWait(&lock, &taskList[1]);
    semaphoreWait(&lock, &taskList[2]);
    expect(lock.count == 0, "woken tasks can consume the released permits");

    semaphoreInit(&lock, 0);
    semaphoreWait(&lock, &taskList[1]);
    taskList[1].state = TASK_READY;
    semaphoreSignal(&lock);
    expect(lock.waitingCount == 0, "stale non-blocked waiters are discarded");
    expect(lock.count == 1, "signal with no valid waiter retains its permit");

    semaphoreInit(&fullLock, 0);
    for (int i = 0; i < MAX_TASKS; i++)
    {
        taskList[i].state = TASK_READY;
        semaphoreWait(&fullLock, &taskList[i]);
    }
    expect(fullLock.waitingCount == MAX_TASKS, "wait queue accepts up to MAX_TASKS waiters");
    strncpy(overflowTask.taskName, "OverflowTask", sizeof(overflowTask.taskName) - 1);
    overflowTask.state = TASK_READY;
    semaphoreWait(&fullLock, &overflowTask);
    expect(overflowTask.state == TASK_READY, "task is not blocked when the wait queue is full");
    expect(fullLock.waitingCount == MAX_TASKS, "full queue does not overflow its storage");

    semaphoreInit(NULL, 0);
    semaphoreWait(NULL, NULL);
    semaphoreSignal(NULL);

    puts("PASS: semaphore waiter and count behavior");
    return EXIT_SUCCESS;
}
