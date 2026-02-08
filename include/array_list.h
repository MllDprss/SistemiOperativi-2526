#ifndef __ARRAY_LIST_H__
#define __ARRAY_LIST_H__

#include <stddef.h>

typedef struct ArrayList ArrayList;

ArrayList *arraylist_create(size_t n);
int arraylist_push(ArrayList *array, int data);
int arraylist_random_choice(const ArrayList *array, int *data);
int arraylist_remove(ArrayList *array, int data);
size_t arraylist_length(const ArrayList *array);
int arraylist_at(const ArrayList *array, size_t i);
int arraylist_clear(ArrayList *array);
void arraylist_free(ArrayList **array);

#endif // __ARRAY_LIST_H__
