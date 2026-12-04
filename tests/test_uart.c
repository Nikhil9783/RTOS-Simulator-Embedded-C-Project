#include <stdio.h>
#include <stdlib.h>
#include "uart.h"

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
    char received;

    UART_init();
    expect(UART_receive(NULL) == -1, "null output pointer is rejected");
    expect(UART_receive(&received) == -1, "empty receive is rejected");

    expect(UART_send('A') == 0, "UART accepts a character");
    expect(UART_send('B') == 0, "UART accepts a second character");
    UART_isr();
    UART_isr();

    expect(UART_receive(&received) == 0 && received == 'A', "UART preserves first character");
    expect(UART_receive(&received) == 0 && received == 'B', "UART preserves second character");
    expect(UART_receive(&received) == -1, "UART receive is empty after draining");

    for (int i = 0; i < UART_BUFFER_SIZE; i++)
        expect(UART_send('X') == 0, "UART accepts characters until full");
    expect(UART_send('Y') == -1, "UART rejects a character when TX is full");

    for (int i = 0; i < UART_BUFFER_SIZE; i++)
        UART_isr();
    for (int i = 0; i < UART_BUFFER_SIZE; i++)
        expect(UART_receive(&received) == 0 && received == 'X',
               "UART preserves data while both ring indices wrap");

    for (int i = 0; i < UART_BUFFER_SIZE + 7; i++)
    {
        char sent = (char)('A' + i % 26);
        expect(UART_send(sent) == 0, "UART accepts data after wrap-around");
        UART_isr();
        expect(UART_receive(&received) == 0 && received == sent,
               "UART transfers data correctly after wrap-around");
    }

    puts("PASS: UART buffer and wrap-around behavior");
    return EXIT_SUCCESS;
}
