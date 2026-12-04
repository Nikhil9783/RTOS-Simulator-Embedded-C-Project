#ifndef SHELL_H
#define SHELL_H

#include "ipc.h"
#include "log.h"

typedef struct
{
    MessageQueue *queue;
    LogBuffer *logs;
} ShellContext;

void shellHandleCommand(ShellContext *context, const char *command);

#endif
