#include <stdio.h>
#include <string.h>
#include "log.h"

void logBufferInit(LogBuffer *log)
{
    if (log == NULL)
        return;

    log->oldest = 0;
    log->count = 0;
    memset(log->entries, 0, sizeof(log->entries));
}

int logBufferAppend(LogBuffer *log, const char *message)
{
    if (log == NULL || message == NULL || log->count > LOG_CAPACITY || log->oldest >= LOG_CAPACITY)
        return -1;

    size_t index;
    if (log->count < LOG_CAPACITY)
    {
        index = (log->oldest + log->count) % LOG_CAPACITY;
        log->count++;
    }
    else
    {
        index = log->oldest;
        log->oldest = (log->oldest + 1) % LOG_CAPACITY;
    }

    size_t messageLength = strlen(message);
    if (messageLength >= LOG_ENTRY_SIZE)
        messageLength = LOG_ENTRY_SIZE - 1;
    memcpy(log->entries[index], message, messageLength);
    log->entries[index][messageLength] = '\0';
    return 0;
}

size_t logBufferCount(const LogBuffer *log)
{
    return log == NULL ? 0 : log->count;
}

const char *logBufferGet(const LogBuffer *log, size_t chronologicalIndex)
{
    if (log == NULL || log->count > LOG_CAPACITY || log->oldest >= LOG_CAPACITY ||
        chronologicalIndex >= log->count)
        return NULL;

    size_t index = (log->oldest + chronologicalIndex) % LOG_CAPACITY;
    return log->entries[index];
}

static void writeCsvField(FILE *file, const char *value)
{
    fputc('"', file);
    for (const char *cursor = value; *cursor != '\0'; cursor++)
    {
        if (*cursor == '"')
            fputc('"', file);
        fputc(*cursor, file);
    }
    fputc('"', file);
}

int exportLogCsv(const char *filename, const LogBuffer *log)
{
    if (filename == NULL || log == NULL || log->count > LOG_CAPACITY ||
        log->oldest >= LOG_CAPACITY)
        return -1;

    FILE *file = fopen(filename, "w");
    if (file == NULL)
        return -1;

    fprintf(file, "index,message\n");
    for (size_t i = 0; i < log->count; i++)
    {
        const char *message = logBufferGet(log, i);
        if (message == NULL || memchr(message, '\0', LOG_ENTRY_SIZE) == NULL)
        {
            fclose(file);
            return -1;
        }

        fprintf(file, "%lu,", (unsigned long)i);
        writeCsvField(file, message);
        fputc('\n', file);
    }

    if (fclose(file) != 0)
        return -1;

    return 0;
}
