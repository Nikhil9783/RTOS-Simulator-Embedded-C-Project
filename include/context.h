#ifndef CONTEXT_H
#define CONTEXT_H

#include <stddef.h>
#include "task.h"

int contextInitTask(Task *task);
void contextSwitchToTask(Task *task);
void contextSwitchToScheduler(Task *task);
void contextDestroyTask(Task *task);
int contextStackWatermarkSupported(void);
size_t contextStackHighWater(const Task *task);
void taskContextEntry(int taskId);

#endif
