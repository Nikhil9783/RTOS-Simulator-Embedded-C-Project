#include <stdio.h>
#include <stdlib.h>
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
         expect(taskList[0].peakStackUsage <= TASK_STACK_SIZE,
             "stack watermark remains within the task stack");
        }

    puts("PASS: cooperative context switching and stack preservation");
    return EXIT_SUCCESS;
}
