#ifndef INTERRUPT_H
#define INTERRUPT_H

#define MAX_INTERRUPTS 10
#define INTERRUPT_DEFAULT_PRIORITY 1

typedef void(*isr_Handler)();

void registerInterrupt(int id, isr_Handler handler);
/* Higher numeric values have higher priority. Returns 0 on success, -1 on invalid input. */
int registerInterruptWithPriority(int id, int priority, isr_Handler handler);
void triggerInterrupt(int id);

#endif