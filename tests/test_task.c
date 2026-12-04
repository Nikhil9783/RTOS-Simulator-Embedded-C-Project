#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "task.h"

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
    createTask(NULL, "FirstTask", 3);
    expect(taskCount == 1, "task count increases after creation");
    expect(taskList[0].taskId == 0, "task IDs start at zero");
    expect(strcmp(taskList[0].taskName, "FirstTask") == 0, "task name is stored");
    expect(taskList[0].basePriority == 3, "task base priority is stored");
    expect(taskList[0].currentPriority == 3, "task effective priority starts at its base priority");
    expect(taskList[0].state == TASK_READY, "new task starts READY");
    expect(taskList[0].sleepTicks == 0, "new task starts with no sleep ticks");
        expect(taskList[0].memoryLimit == TASK_DEFAULT_MEMORY_LIMIT,
            "new task receives the default simulated memory quota");
        expect(taskMemoryReserve(&taskList[0], 2048) == 0, "task reserves memory within its quota");
        expect(taskList[0].memoryUsed == 2048 && taskList[0].peakMemoryUsage == 2048,
            "task memory usage and peak are tracked");
        expect(taskSetMemoryLimit(&taskList[0], 1024) == -1,
            "memory limit cannot be lowered below current reservations");
        expect(taskMemoryReserve(&taskList[0], 2049) == -1,
            "reservation beyond the remaining quota is rejected");
        expect(taskMemoryReserve(&taskList[0], 2048) == 0,
            "task can reserve exactly the remaining quota");
        expect(taskMemoryReserve(&taskList[0], 1) == -1,
            "task cannot exceed its memory quota");
        expect(taskMemoryRelease(&taskList[0], 1024) == 0,
            "task releases a valid reservation");
        expect(taskList[0].memoryUsed == 3072 && taskList[0].peakMemoryUsage == 4096,
            "release decreases current use but preserves peak use");
        expect(taskSetMemoryLimit(&taskList[0], 3072) == 0,
            "memory limit can be adjusted to current usage");
        expect(taskMemoryRelease(&taskList[0], 3073) == -1,
            "release larger than current usage is rejected");
        expect(taskMemoryRelease(&taskList[0], 3072) == 0,
            "all reservations can be released");
        expect(taskSetMemoryLimit(&taskList[0], 0) == 0,
            "zero memory quota is valid when no memory is reserved");
        expect(taskMemoryReserve(&taskList[0], 1) == -1,
            "zero quota rejects nonzero reservations");

    for (int i = 1; i < MAX_TASKS; i++)
        createTask(NULL, "ExtraTask", i);

    expect(taskCount == MAX_TASKS, "task creation stops at the task limit");
    createTask(NULL, "RejectedTask", 1);
    expect(taskCount == MAX_TASKS, "task beyond the limit is rejected");

    expect(strcmp(getTaskStateName(TASK_READY), "READY") == 0, "READY state has a name");
    expect(strcmp(getTaskStateName(TASK_RUNNING), "RUNNING") == 0, "RUNNING state has a name");
    expect(strcmp(getTaskStateName(TASK_BLOCKED), "BLOCKED") == 0, "BLOCKED state has a name");
    expect(strcmp(getTaskStateName(TASK_SLEEPING), "SLEEPING") == 0, "SLEEPING state has a name");
    expect(strcmp(getTaskStateName(TASK_TERMINATED), "TERMINATED") == 0, "TERMINATED state has a name");

    puts("PASS: task creation and state helpers");
    return EXIT_SUCCESS;
}
