#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scheduler.h"
#include "task.h"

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
    volatile int localValue = 41;
    append('A');
    yield();
    expect(localValue == 41, "first task local survives yield");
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

    puts("PASS: cooperative context switching and stack preservation");
    return EXIT_SUCCESS;
}
