#ifndef CONTEXT_H
#define CONTEXT_H

#include "task.h"

int contextInitTask(Task *task);
void contextSwitchToTask(Task *task);
void contextSwitchToScheduler(Task *task);
void contextDestroyTask(Task *task);
void taskContextEntry(int taskId);

#endif
