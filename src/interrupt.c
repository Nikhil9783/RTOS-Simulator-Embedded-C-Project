#include <stdio.h>
#include "interrupt.h"

static isr_Handler isrTable[MAX_INTERRUPTS];
static int interruptPriority[MAX_INTERRUPTS];
static int activePriority[MAX_INTERRUPTS];
static int activeDepth;

void registerInterrupt(int id, isr_Handler handler)
{
    (void)registerInterruptWithPriority(id, INTERRUPT_DEFAULT_PRIORITY, handler);
}

int registerInterruptWithPriority(int id, int priority, isr_Handler handler)
{
    if (id < 0 || id >= MAX_INTERRUPTS || handler == NULL)
        return -1;

    isrTable[id] = handler;
    interruptPriority[id] = priority;
    return 0;
}

void triggerInterrupt(int id)
{
    if (id < 0 || id >= MAX_INTERRUPTS || isrTable[id] == NULL)
    {
        printf("[INTERRUPT] Invalid or unregistered interrupt ID: %d\n", id);
        return;
    }

    if (activeDepth >= MAX_INTERRUPTS)
    {
        printf("[INTERRUPT] Nesting limit reached; ID %d rejected\n", id);
        return;
    }

    if (activeDepth > 0 && interruptPriority[id] <= activePriority[activeDepth - 1])
    {
        printf("[INTERRUPT] ID %d masked by active priority %d\n",
               id, activePriority[activeDepth - 1]);
        return;
    }

    printf("[INTERRUPT] Triggering ID %d at priority %d\n", id, interruptPriority[id]);
    activePriority[activeDepth++] = interruptPriority[id];
    isrTable[id]();
    activeDepth--;
}