/* Included before everything else: what newlib and the compiler for the N64 bring along */
#pragma once
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
char *vasnprintf(char *buf, size_t *n, const char *f, va_list a);
_Bool web_keyboard(void);
extern _Bool web_photo; _Bool web_doors(void);
int web_test(int k);
