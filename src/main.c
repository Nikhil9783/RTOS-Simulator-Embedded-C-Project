#include <stdio.h>
#include <string.h>
#if defined(_WIN32)
#include <conio.h>
#include <windows.h>
#else
#include <sys/select.h>
#include <time.h>
#include <unistd.h>
#endif
#include "task.h"
#include "scheduler.h"
#include "ipc.h"
#include "uart.h"
#include "semaphore.h"
#include "interrupt.h"
#include "timer.h"
#include "log.h"
#include "mempool.h"
#include "shell.h"
#include "utils.h"

#define CPU_INTERVAL 10

MessageQueue queue;
semaphore uartSem;
LogBuffer logs;

static int total_ticks = 0, idle_ticks = 0; // CPU usage counters

static void delayOneSecond(void)
{
#if defined(_WIN32)
    Sleep(1000);
#else
    struct timespec delay = {1, 0};
    nanosleep(&delay, NULL);
#endif
}

void task_networkListener();
void task_logger();
void task_LED();
void task_shell();
void task_idle();

static int findTaskId(const char *name)
{
    for (int i = 0; i < taskCount; i++)
        if (!strcmp(taskList[i].taskName, name))
            return taskList[i].taskId;

    return -1;
}

static char *copyMessageToPool(const char *message)
{
    size_t length = strlen(message);
    if (length >= MEMPOOL_BLOCK_SIZE)
        return NULL;

    char *copy = mempool_alloc();
    if (copy != NULL)
        memcpy(copy, message, length + 1);

    return copy;
}

static int readShellCommand(char *command, size_t capacity, size_t *length)
{
    static int inputClosed;
    if (inputClosed || capacity == 0)
        return 0;

#if defined(_WIN32)
    while (_kbhit())
    {
        int character = _getch();
        if (character == '\r' || character == '\n')
        {
            putchar('\n');
            command[*length] = '\0';
            return 1;
        }
        if (character == '\b')
        {
            if (*length > 0)
            {
                (*length)--;
                fputs("\b \b", stdout);
            }
            continue;
        }
        if (character >= 32 && *length + 1 < capacity)
        {
            command[(*length)++] = (char)character;
            putchar(character);
        }
    }
#else
    for (;;)
    {
        fd_set inputSet;
        struct timeval timeout = {0, 0};
        FD_ZERO(&inputSet);
        FD_SET(STDIN_FILENO, &inputSet);
        int ready = select(STDIN_FILENO + 1, &inputSet, NULL, NULL, &timeout);
        if (ready <= 0)
            break;

        char character;
        ssize_t bytesRead = read(STDIN_FILENO, &character, 1);
        if (bytesRead <= 0)
        {
            inputClosed = 1;
            break;
        }
        if (character == '\n' || character == '\r')
        {
            command[*length] = '\0';
            return 1;
        }
        if (*length + 1 < capacity)
            command[(*length)++] = character;
    }
#endif

    return 0;
}

void task_idle(){
    while (1)
    {
        idle_ticks++;
        printf("[IDLE] CPU is idle\n");
        taskSleep(1);
    }
}

// interrupt handler
void buttonISR()
{
    char *m = copyMessageToPool("INTERRUPT: Button pressed!!!");
    if (m == NULL)
    {
        printf("[INT] Message pool exhausted\n");
        return;
    }

    if (sendMessage(&queue, m) != 0)
    {
        mempool_free(m);
        printf("[INT] Message queue full\n");
        return;
    }

    int loggerId = findTaskId("Logger");
    if (loggerId >= 0)
        taskList[loggerId].state = TASK_READY;
    printf("[INT] Button ISR\n");
}

// timer callback
void systemCallback()
{
    printf("[TIMER] Tick %d\n", getTickCounter());
    // wake LED if blocked
    for (int i = 0; i < taskCount; i++)
        if (!strcmp(taskList[i].taskName, "LED_Blinker") && taskList[i].state == TASK_BLOCKED)
        {
            taskList[i].state = TASK_READY;
            printf("[TIMER] Woke LED\n");
        }
}

// Task implementations
void task_networkListener()
{
    static int cnt = 0;
    while (1)
    {
        char buf[64];
        snprintf(buf, sizeof(buf), "Net Event #%d", ++cnt);
        char *m = copyMessageToPool(buf);
        if (m == NULL)
        {
            printf("[NET] Message pool exhausted\n");
        }
        else if (sendMessage(&queue, m) != 0)
        {
            mempool_free(m);
            printf("[NET] Queue full\n");
        }
        else
        {
            printTimestamp();
            printf(CLR_GREEN "[NET] " CLR_RESET "Sent: %s\n", buf);
        }
        taskSleep(3);
    }
}

void task_logger()
{
    while (1)
    {
        void *v;
        if (receiveMessage(&queue, &v) == 0)
        {
            char *s = v;
            printTimestamp();
            printf(CLR_YELLOW "[LOGGER] " CLR_RESET "%s\n", s);

            logBufferAppend(&logs, s);
            mempool_free(s);
        }
        else
        {
            printf("[LOGGER] (no msg)\n");
        }
        taskSleep(1);
    }
}

void task_LED()
{
    static int st = 0;
    while (1)
    {
        st = !st;
        printTimestamp();
        printf(CLR_MAGENTA "[LED] " CLR_RESET "State: %s\n", st ? "ON" : "OFF");
        taskSleep(5);
    }
}

void task_shell()
{
    static char cmd[128];
    static size_t commandLength;
    static int promptShown;
    ShellContext shellContext = {&queue, &logs};

    while (1)
    {
        if (!promptShown)
        {
            printTimestamp();
            printf(CLR_BLUE "[SHELL] >>> " CLR_RESET);
            fflush(stdout);
            promptShown = 1;
        }

        if (readShellCommand(cmd, sizeof(cmd), &commandLength))
        {
            commandLength = 0;
            promptShown = 0;
            shellHandleCommand(&shellContext, cmd);
        }
        taskSleep(1);
    }
}

int main()
{

    printf("==== RTOS Boot ====\n");

    mempool_init();
    logBufferInit(&logs);
    initQueue(&queue);

    UART_init();
    semaphoreInit(&uartSem, 1);
    init_timer();

    register_Timer_callback(systemCallback);
    registerInterrupt(0, buttonISR);

    createTask(task_networkListener, "NetListener", 1);
    createTask(task_logger, "Logger", 1);
    createTask(task_LED, "LED_Blinker", 1);
    createTask(task_shell, "ShellTask", 1);
    createTask(task_idle, "IdleTask", 0);

    int tickCount = 0;

    while (1)
    {
        printf("\n[TICK %d]\n", tickCount++);

        tick();
        runScheduler();
        
        total_ticks++;
        if(total_ticks % CPU_INTERVAL == 0){
            float usage = 100.0f * (total_ticks - idle_ticks) / total_ticks;
            printf("[SYSTEM] CPU usage : %.2f%% (%d/%d ticks busy)\n", usage, total_ticks - idle_ticks, total_ticks);
        }

        fflush(stdout);
        delayOneSecond();
    }
    return 0;
}
