#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "interrupt.h"
#include "log.h"
#include "mempool.h"
#include "scheduler.h"
#include "semaphore.h"
#include "shell.h"
#include "task.h"
#include "uart.h"

static int interruptCalls;

static void testInterruptHandler(void)
{
    interruptCalls++;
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
    MessageQueue queue;
    LogBuffer logs;
    semaphore uartSem;
    ShellContext context = {&queue, &logs, &uartSem};
    void *received = NULL;
    void *blocks[MEMPOOL_BLOCK_COUNT];
    char command[96];

    mempool_init();
    initQueue(&queue);
    logBufferInit(&logs);
    UART_init();
    semaphoreInit(&uartSem, 1);
    createTask(NULL, "ShellTarget", 1);
    createTask(NULL, "ShellOther", 1);

    shellHandleCommand(&context, "help");
    shellHandleCommand(&context, "list");

    shellHandleCommand(&context, "send Hello from shell");
    expect(queue.size == 1, "send command enqueues a message");
    expect(receiveMessage(&queue, &received) == 0, "send command message can be received");
    expect(strcmp((char *)received, "Hello from shell") == 0,
           "send command preserves message contents");
    expect(mempool_free(received) == 0, "logger-style consumer can release sent message");

    memset(command, 'x', sizeof(command));
    memcpy(command, "send ", 5);
    command[5 + MEMPOOL_BLOCK_SIZE] = '\0';
    size_t availableBefore = mempool_available();
    shellHandleCommand(&context, command);
    expect(queue.size == 0, "oversized shell message is not enqueued");
    expect(mempool_available() == availableBefore,
           "oversized shell message does not consume a pool block");

    for (int i = 0; i < QUEUE_MAX_SIZE; i++)
    {
        blocks[i] = mempool_alloc();
        expect(blocks[i] != NULL, "pool supplies queue-full test messages");
        expect(sendMessage(&queue, blocks[i]) == 0, "test fills the queue");
    }
    availableBefore = mempool_available();
    shellHandleCommand(&context, "send queue-full");
    expect(queue.size == QUEUE_MAX_SIZE, "send command leaves a full queue unchanged");
    expect(mempool_available() == availableBefore,
           "queue-full send returns its temporary pool block");
    for (int i = 0; i < QUEUE_MAX_SIZE; i++)
    {
        expect(receiveMessage(&queue, &received) == 0, "test drains the full queue");
        expect(mempool_free(received) == 0, "test releases drained queue messages");
    }

    for (int i = 0; i < MEMPOOL_BLOCK_COUNT; i++)
    {
        blocks[i] = mempool_alloc();
        expect(blocks[i] != NULL, "test exhausts the message pool");
    }
    shellHandleCommand(&context, "send pool-exhausted");
    expect(queue.size == 0, "pool-exhausted send is not enqueued");
    for (int i = 0; i < MEMPOOL_BLOCK_COUNT; i++)
        expect(mempool_free(blocks[i]) == 0, "test frees all exhausted pool blocks");

    logBufferAppend(&logs, "shell log, with \"quotes\"");
    shellHandleCommand(&context, "log show");
    remove("rtos_log.csv");
    shellHandleCommand(&context, "log export");
    FILE *csv = fopen("rtos_log.csv", "r");
    expect(csv != NULL, "log export command creates the CSV file");
    char csvContents[256] = {0};
    size_t csvBytes = fread(csvContents, 1, sizeof(csvContents) - 1, csv);
    fclose(csv);
    csvContents[csvBytes] = '\0';
    expect(strstr(csvContents, "0,\"shell log, with \"\"quotes\"\"\"\n") != NULL,
           "log export command writes valid CSV");
    remove("rtos_log.csv");

    taskList[1].state = TASK_BLOCKED;
    shellHandleCommand(&context, "trigger 1");
    expect(taskList[1].state == TASK_READY, "trigger command wakes the selected task");
    taskList[0].state = TASK_BLOCKED;
    shellHandleCommand(&context, "trigger abc");
    shellHandleCommand(&context, "trigger -1");
    expect(taskList[0].state == TASK_BLOCKED, "trigger rejects non-numeric and negative task IDs");
    taskList[0].state = TASK_TERMINATED;
    shellHandleCommand(&context, "trigger 0");
    expect(taskList[0].state == TASK_TERMINATED, "trigger does not resurrect terminated tasks");
    registerInterrupt(0, testInterruptHandler);
    shellHandleCommand(&context, "trigger interrupt 0");
    expect(interruptCalls == 1, "trigger interrupt command dispatches the ISR");
    shellHandleCommand(&context, "trigger interrupt abc");
    expect(interruptCalls == 1, "trigger interrupt rejects non-numeric interrupt IDs");

    shellHandleCommand(&context, "status");
    shellHandleCommand(&context, "uart Loopback");
    char leftover = '\0';
    expect(UART_receive(&leftover) == -1, "uart command drains RX buffer after loopback");
    char longUart[UART_BUFFER_SIZE + 24];
    memset(longUart, 'U', sizeof(longUart) - 1);
    memcpy(longUart, "uart ", 5);
    longUart[sizeof(longUart) - 1] = '\0';
    context.uartSem = NULL;
    shellHandleCommand(&context, longUart);
    expect(UART_receive(&leftover) == -1, "oversized uart command leaves RX buffer empty");
    shellHandleCommand(&context, "clear");
    shellHandleCommand(&context, "unknown command");

    puts("PASS: shell command integration");
    return EXIT_SUCCESS;
}
