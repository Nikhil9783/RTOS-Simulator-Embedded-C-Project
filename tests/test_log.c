#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "log.h"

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
    const char filename[] = "test_log_output.csv";
    LogBuffer log;
    char output[4096] = {0};
    FILE *file;
    size_t bytesRead;

    logBufferInit(&log);
    expect(logBufferCount(&log) == 0, "initialized log starts empty");
    expect(logBufferGet(&log, 0) == NULL, "empty log has no entries");
    expect(logBufferAppend(&log, "simple message") == 0, "log accepts a message");
    expect(logBufferAppend(&log, "message, with \"quotes\"") == 0,
           "log accepts CSV-special characters");
    expect(logBufferAppend(NULL, "ignored") == -1, "append rejects a null log");
    expect(logBufferAppend(&log, NULL) == -1, "append rejects a null message");

    expect(exportLogCsv(filename, &log) == 0, "CSV export succeeds");

    file = fopen(filename, "r");
    expect(file != NULL, "CSV file is created");
    bytesRead = fread(output, 1, sizeof(output) - 1, file);
    fclose(file);
    remove(filename);

    output[bytesRead] = '\0';
    expect(strcmp(output, "index,message\n0,\"simple message\"\n1,\"message, with \"\"quotes\"\"\"\n") == 0,
           "CSV output escapes fields correctly");
    expect(exportLogCsv("missing-directory/test.csv", &log) == -1,
           "CSV export reports file errors");

    logBufferInit(&log);
    for (int i = 0; i < LOG_CAPACITY + 5; i++)
    {
        char message[32];
        snprintf(message, sizeof(message), "entry %02d", i);
        expect(logBufferAppend(&log, message) == 0, "log accepts rotation entries");
    }
    expect(logBufferCount(&log) == LOG_CAPACITY, "rotating log stays at fixed capacity");
    expect(strcmp(logBufferGet(&log, 0), "entry 05") == 0,
           "rotating log discards the oldest entry");
    expect(strcmp(logBufferGet(&log, LOG_CAPACITY - 1), "entry 54") == 0,
           "rotating log retains the newest entry");
    expect(logBufferGet(&log, LOG_CAPACITY) == NULL,
           "log rejects an out-of-range chronological index");

    char longMessage[LOG_ENTRY_SIZE + 20];
    memset(longMessage, 'L', sizeof(longMessage) - 1);
    longMessage[sizeof(longMessage) - 1] = '\0';
    expect(logBufferAppend(&log, longMessage) == 0,
           "log accepts and truncates an oversized message");
    expect(strlen(logBufferGet(&log, LOG_CAPACITY - 1)) == LOG_ENTRY_SIZE - 1,
           "log entries remain null-terminated at the entry limit");
    expect(strcmp(logBufferGet(&log, 0), "entry 06") == 0,
           "appending at capacity rotates exactly one oldest entry");

    expect(exportLogCsv(filename, &log) == 0, "rotated log exports successfully");
    file = fopen(filename, "r");
    expect(file != NULL, "rotated CSV file is created");
    bytesRead = fread(output, 1, sizeof(output) - 1, file);
    fclose(file);
    output[bytesRead] = '\0';
    expect(strstr(output, "0,\"entry 06\"\n") != NULL,
           "CSV exports rotated logs starting with the oldest retained entry");
    expect(strstr(output, "49,\"LLLL") != NULL,
           "CSV exports the newest truncated entry last");
    expect(exportLogCsv(filename, NULL) == -1, "CSV export rejects a null log");

    logBufferInit(&log);
    expect(exportLogCsv(filename, &log) == 0, "empty CSV export succeeds");
    file = fopen(filename, "r");
    expect(file != NULL, "empty CSV file is created");
    memset(output, 0, sizeof(output));
    bytesRead = fread(output, 1, sizeof(output) - 1, file);
    fclose(file);
    output[bytesRead] = '\0';
    expect(strcmp(output, "index,message\n") == 0, "empty export contains its header only");
    remove(filename);

    puts("PASS: rotating log buffer and CSV export");
    return EXIT_SUCCESS;
}
