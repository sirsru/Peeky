#ifndef PEEKY_COMMON_H
#define PEEKY_COMMON_H

#include <stddef.h>

void progress_at(long done, long total);
char *read_all(void);
extern size_t g_buf_len;

#endif
