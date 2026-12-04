#ifndef SHELL_H
#define SHELL_H

#include "ipc.h"
#include "log.h"
#include "semaphore.h"

typedef struct
{
    MessageQueue *queue;
    LogBuffer *logs;
    semaphore *uartSem;
} ShellContext;

void shellHandleCommand(ShellContext *context, const char *command);

#endif
