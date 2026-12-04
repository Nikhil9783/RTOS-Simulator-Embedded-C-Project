#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "context.h"
#include "interrupt.h"
#include "mempool.h"
#include "scheduler.h"
#include "shell.h"
#include "task.h"
#include "uart.h"
#include "utils.h"

static int parseNonNegativeInt(const char *text, int *outValue)
{
    if (text == NULL || outValue == NULL)
        return 0;

    while (isspace((unsigned char)*text))
        text++;
    if (*text == '\0' || *text == '-')
        return 0;

    errno = 0;
    char *end = NULL;
    long parsed = strtol(text, &end, 10);
    if (errno == ERANGE || end == text || parsed < 0 || parsed > INT_MAX)
        return 0;

    while (isspace((unsigned char)*end))
        end++;
    if (*end != '\0')
        return 0;

    *outValue = (int)parsed;
    return 1;
}

static void showTasks(void)
{
    for (int i = 0; i < taskCount; i++)
        printf("T[%d] %s %s Prio=%d\n",
               taskList[i].taskId,
               taskList[i].taskName,
               getTaskStateName(taskList[i].state),
               taskList[i].currentPriority);
}

static void showLog(const LogBuffer *log)
{
    size_t count = logBufferCount(log);
    if (count == 0)
    {
        puts("[SHELL] log empty");
        return;
    }

    for (size_t i = 0; i < count; i++)
        printf("  [%lu] %s\n", (unsigned long)i, logBufferGet(log, i));
}

static void showStatus(const ShellContext *context)
{
    size_t logCount = logBufferCount(context->logs);
    printf(CLR_BLUE "┌────────┬───────┬────────┐\n" CLR_RESET);
    printf(CLR_BLUE "│ Tasks  │ Queue │ Logs   │\n" CLR_RESET);
    printf(CLR_BLUE "├────────┼───────┼────────┤\n" CLR_RESET);
    printf(CLR_BLUE "│ %6d │ %5d │ %6d │\n" CLR_RESET,
           taskCount, context->queue->size, (int)logCount);
    printf(CLR_BLUE "└────────┴───────┴────────┘\n" CLR_RESET);
    printf("[SYSTEM] Message pool: %lu / %d blocks free\n",
           (unsigned long)mempool_available(), MEMPOOL_BLOCK_COUNT);
    puts("[SYSTEM] Task resource usage:");

    for (int i = 0; i < taskCount; i++)
    {
        Task *task = &taskList[i];
        if (contextStackWatermarkSupported())
        {
            const char *guardStatus = contextStackGuardIntact(task) ? "OK" : "CORRUPTED";
            printf("  %s: stack %lu / %d bytes, guard %s, simulated memory %lu / %lu bytes (peak %lu)\n",
                   task->taskName,
                   (unsigned long)task->peakStackUsage,
                   TASK_STACK_SIZE - TASK_STACK_GUARD_SIZE,
                   guardStatus,
                   (unsigned long)task->memoryUsed,
                   (unsigned long)task->memoryLimit,
                   (unsigned long)task->peakMemoryUsage);
        }
        else
        {
            printf("  %s: stack/guard unavailable, simulated memory %lu / %lu bytes (peak %lu)\n",
                   task->taskName,
                   (unsigned long)task->memoryUsed,
                   (unsigned long)task->memoryLimit,
                   (unsigned long)task->peakMemoryUsage);
        }
    }
}

void shellHandleCommand(ShellContext *context, const char *command)
{
    if (context == NULL || command == NULL)
        return;

    if (!strcmp(command, "help"))
    {
        puts(
            CLR_CYAN "Available commands:\n" CLR_RESET
                     "  help                   - Show this help menu\n"
                     "  list                   - List all tasks\n"
                     "  send <message>         - Send message to logger\n"
                     "  uart <message>         - Loopback text via simulated UART\n"
                     "  log show|export        - View or export the log buffer\n"
                     "  status                 - Show system status table\n"
                     "  trigger <taskId>       - Force a task to READY\n"
                     "  trigger interrupt <id> - Fire software ISR\n"
                     "  clear                  - Clear the screen\n");
    }
    else if (!strcmp(command, "list"))
    {
        showTasks();
    }
    else if (!strncmp(command, "send ", 5))
    {
        if (context->queue == NULL)
        {
            puts("[SHELL] queue unavailable");
            return;
        }

        char *message = mempool_allocString(command + 5);
        if (message == NULL)
            puts("[SHELL] Message too long or pool exhausted");
        else if (sendMessage(context->queue, message) == 0)
            puts("[SHELL] queued");
        else
        {
            mempool_free(message);
            puts("[SHELL] full");
        }
    }
    else if (!strncmp(command, "uart ", 5))
    {
        const char *payload = command + 5;
        if (context->uartSem != NULL && currentTaskIndex >= 0 && currentTaskIndex < taskCount)
            semaphoreWait(context->uartSem, &taskList[currentTaskIndex]);

        char echoed[UART_BUFFER_SIZE + 1];
        size_t outLen = 0;
        for (size_t i = 0; payload[i] != '\0' && outLen < UART_BUFFER_SIZE; i++)
        {
            if (UART_send(payload[i]) != 0)
                break;
            UART_isr();
            char ch = '\0';
            if (UART_receive(&ch) == 0)
                echoed[outLen++] = ch;
        }
        echoed[outLen] = '\0';

        if (context->uartSem != NULL && currentTaskIndex >= 0 && currentTaskIndex < taskCount)
            semaphoreSignal(context->uartSem);

        printf("[SHELL] UART loopback: %s\n", echoed);
    }
    else if (!strcmp(command, "log show"))
    {
        showLog(context->logs);
    }
    else if (!strcmp(command, "log export"))
    {
        if (exportLogCsv("rtos_log.csv", context->logs) == 0)
            puts("[SHELL] log exported to rtos_log.csv");
        else
            puts("[SHELL] log export failed");
    }
    else if (!strcmp(command, "clear"))
    {
        printf("\033[2J\033[H");
    }
    else if (!strcmp(command, "status"))
    {
        if (context->queue == NULL)
            puts("[SHELL] queue unavailable");
        else
            showStatus(context);
    }
    else if (!strncmp(command, "trigger interrupt ", 18))
    {
        int interruptId = 0;
        if (!parseNonNegativeInt(command + 18, &interruptId))
            puts("[SHELL] invalid interrupt id");
        else
            triggerInterrupt(interruptId);
    }
    else if (!strncmp(command, "trigger ", 8))
    {
        int id = 0;
        if (!parseNonNegativeInt(command + 8, &id) || id >= taskCount)
        {
            puts("[SHELL] invalid task id");
        }
        else if (taskList[id].state == TASK_TERMINATED)
        {
            printf("[SHELL] T[%d] already terminated\n", id);
        }
        else
        {
            taskList[id].state = TASK_READY;
            printf("[SHELL] T[%d] READY\n", id);
        }
    }
    else if (command[0] != '\0')
    {
        puts("[SHELL] unknown command");
    }
}
