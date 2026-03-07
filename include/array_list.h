#ifndef __ARRAY_LIST_H__
#define __ARRAY_LIST_H__

#include <stddef.h>

// Struttura opaca ArrayList
typedef struct ArrayList ArrayList;

// Crea una struttura ArrayList con dimensione pre-allocata di n interi
ArrayList *arraylist_create(size_t n);

// Inserisce l'elemento data nell'array list
int arraylist_push(ArrayList *array, int data);

// Sceglie un elemento casuale nell'ArrayList
int arraylist_random_choice(const ArrayList *array, int *data);

// Rimuove l'elemento data specificato dall'ArrayList
int arraylist_remove(ArrayList *array, int data);

// Restituisce il numero di elementi presenti nell'ArrayList
size_t arraylist_length(const ArrayList *array);

// Restituisce l'elemento al'indice i specificato (-1 in caso di errore)
int arraylist_at(const ArrayList *array, size_t i);

// Azzera il numero di elementi dell'ArrayList
int arraylist_clear(ArrayList *array);

// Libera la struttura ArrayList
void arraylist_free(ArrayList **array);

#endif // __ARRAY_LIST_H__
