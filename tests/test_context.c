#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "context.h"
#include "scheduler.h"
#include "task.h"

#define STACK_PROBE_SIZE 1024

static char trace[16];
static size_t traceLength;

static void append(char value)
{
    if (traceLength + 1 >= sizeof(trace))
    {
        fputs("FAIL: context trace overflow\n", stderr);
        exit(EXIT_FAILURE);
    }
    trace[traceLength++] = value;
    trace[traceLength] = '\0';
}

static void expect(int condition, const char *message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(EXIT_FAILURE);
    }
}

#if !defined(_WIN32)
static int stackGrowsDownFrom(volatile unsigned char *parentAddress)
{
    volatile unsigned char child;
    return (uintptr_t)&child < (uintptr_t)parentAddress;
}

static int testStackGrowsDown(void)
{
    volatile unsigned char parent;
    return stackGrowsDownFrom(&parent);
}

static void corruptStackGuardTask(void)
{
    Task *task = &taskList[currentTaskIndex];
    size_t guardIndex = testStackGrowsDown() ? 0 : TASK_STACK_SIZE - 1;
    task->stack[guardIndex] = 0;
}
#endif

static void firstTask(void)
{
    volatile unsigned char stackProbe[STACK_PROBE_SIZE];
    volatile int localValue = 41;
    for (size_t i = 0; i < sizeof(stackProbe); i++)
        stackProbe[i] = (unsigned char)i;
    append('A');
    yield();
    expect(localValue == 41, "first task local survives yield");
    expect(stackProbe[sizeof(stackProbe) - 1] == (unsigned char)(sizeof(stackProbe) - 1),
           "first task stack buffer survives yield");
    append('a');
    taskSleep(1);
    expect(localValue == 41, "first task local survives sleep");
    append('C');
}

static void secondTask(void)
{
    volatile int localValue = 73;
    append('B');
    yield();
    expect(localValue == 73, "second task local survives yield");
    append('b');
}

int main(void)
{
    createTask(firstTask, "FirstContextTask", 1);
    createTask(secondTask, "SecondContextTask", 1);

    runScheduler();
    runScheduler();
    runScheduler();
    expect(strcmp(trace, "ABa") == 0, "tasks interleave at cooperative yields");

    tick();
    runScheduler();
    expect(strcmp(trace, "ABab") == 0, "second task resumes from its yield point");
    runScheduler();
    expect(strcmp(trace, "ABabC") == 0,
           "sleeping task resumes at the saved instruction with its local state");
    expect(taskList[0].state == TASK_TERMINATED, "first task terminates after returning");
    expect(taskList[1].state == TASK_TERMINATED, "second task terminates after returning");
    if (contextStackWatermarkSupported())
    {
        expect(taskList[0].peakStackUsage >= STACK_PROBE_SIZE,
               "stack watermark records the large local buffer");
        expect(taskList[0].peakStackUsage <= TASK_STACK_SIZE - TASK_STACK_GUARD_SIZE,
               "stack watermark remains within the usable task stack");
    }

#if !defined(_WIN32)
    if (contextStackGuardSupported())
    {
        expect(contextStackGuardIntact(&taskList[0]), "task stack guard starts intact");
        createTask(corruptStackGuardTask, "GuardCorruptionTask", 1);
        runScheduler();
        expect(taskList[2].state == TASK_TERMINATED,
               "scheduler terminates a task after detecting guard corruption");
        expect(!contextStackGuardIntact(&taskList[2]),
               "stack guard check detects a modified guard byte");
    }
#endif

    puts("PASS: cooperative context switching and stack preservation");
    return EXIT_SUCCESS;
}
