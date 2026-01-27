#ifndef __INTLIST_H__
#define __INTLIST_H__

#include <stddef.h>

typedef struct IntList IntList;

IntList *intlist_create(void);
int intlist_append(IntList *l, int i);
size_t intlist_length(IntList *l);
int intlist_contains(IntList *l, int i);
void intlist_clear(IntList *l);
void intlist_free(IntList **l);

#endif //__INTLIST_H__