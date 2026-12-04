#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "interrupt.h"
#include "timer.h"

static int interruptCalls;
static int timerCalls;
static char nestedTrace[16];
static int nestedTraceLength;

static void interruptHandler(void)
{
    interruptCalls++;
}

static void timerCallback(void)
{
    timerCalls++;
}

static void appendNestedTrace(char value)
{
    nestedTrace[nestedTraceLength++] = value;
    nestedTrace[nestedTraceLength] = '\0';
}

static void lowPriorityHandler(void)
{
    appendNestedTrace('L');
    triggerInterrupt(4);
    appendNestedTrace('l');
    triggerInterrupt(6);
    triggerInterrupt(7);
}

static void mediumPriorityHandler(void)
{
    appendNestedTrace('M');
    triggerInterrupt(5);
    appendNestedTrace('m');
}

static void highPriorityHandler(void)
{
    appendNestedTrace('H');
}

static void equalPriorityHandler(void)
{
    appendNestedTrace('E');
}

static void lowerPriorityHandler(void)
{
    appendNestedTrace('D');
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
    init_timer();
    registerInterrupt(2, interruptHandler);
    triggerInterrupt(2);
    expect(interruptCalls == 1, "registered interrupt handler runs");

    triggerInterrupt(-1);
    triggerInterrupt(MAX_INTERRUPTS);
    expect(interruptCalls == 1, "invalid interrupts do not run the handler");

        expect(registerInterruptWithPriority(3, 2, lowPriorityHandler) == 0,
            "low-priority interrupt registration succeeds");
        expect(registerInterruptWithPriority(4, 4, mediumPriorityHandler) == 0,
            "medium-priority interrupt registration succeeds");
        expect(registerInterruptWithPriority(5, 6, highPriorityHandler) == 0,
            "high-priority interrupt registration succeeds");
        expect(registerInterruptWithPriority(6, 2, equalPriorityHandler) == 0,
            "equal-priority interrupt registration succeeds");
        expect(registerInterruptWithPriority(7, 1, lowerPriorityHandler) == 0,
            "lower-priority interrupt registration succeeds");
        expect(registerInterruptWithPriority(MAX_INTERRUPTS, 7, highPriorityHandler) == -1,
            "registration rejects an out-of-range interrupt ID");
        expect(registerInterruptWithPriority(8, 1, NULL) == -1,
            "registration rejects a null handler");

        triggerInterrupt(3);
        expect(strcmp(nestedTrace, "LMHml") == 0,
            "higher-priority interrupts nest and return in stack order");
        triggerInterrupt(6);
        triggerInterrupt(7);
        expect(strcmp(nestedTrace, "LMHmlED") == 0,
            "interrupt priority state is restored after handlers return");

    register_Timer_callback(timerCallback);
    timer_isr();
    expect(timerCalls == 1, "timer callback runs");

    init_timer();
    timer_isr();
    expect(timerCalls == 1, "timer initialization clears the callback");

    puts("PASS: interrupt priority, nesting, and timer behavior");
    return EXIT_SUCCESS;
}
