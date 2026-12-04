#ifndef LOG_H
#define LOG_H

#include <stddef.h>

#define LOG_CAPACITY 50
#define LOG_ENTRY_SIZE 64

typedef struct
{
	char entries[LOG_CAPACITY][LOG_ENTRY_SIZE];
	size_t oldest;
	size_t count;
} LogBuffer;

void logBufferInit(LogBuffer *log);
int logBufferAppend(LogBuffer *log, const char *message);
size_t logBufferCount(const LogBuffer *log);
const char *logBufferGet(const LogBuffer *log, size_t chronologicalIndex);
int exportLogCsv(const char *filename, const LogBuffer *log);

#endif
