#include <array_list.h>

#include <stdlib.h>
#include <string.h>

typedef struct ArrayList {
    int *array;
    size_t capacity;
    size_t length;
} ArrayList;

ArrayList *arraylist_create(size_t n) {
    if(n == 0) {
        return NULL;
    }

    ArrayList *al = (ArrayList *)malloc(sizeof(ArrayList));
    if(!al) {
        return NULL;
    }

    al->array = (int *)malloc(sizeof(int) * n);
    if(!al->array) {
        free(al);
        return NULL;
    }

    al->length = 0;
    al->capacity = n;

    return al;
}

int arraylist_push(ArrayList *array, int data) {
    if(!array) {
        return 0;
    }

    if(array->length >= array->capacity) {
        return 0;
    }

    array->array[array->length] = data;
    array->length++;

    return 1;
}

int arraylist_random_choice(const ArrayList *array, int *data) {
    if(!array || !data) {
        return 0;
    }

    if(array->length == 0) {
        return 0;
    }

    *data = array->array[rand() % array->length];

    return 1;
}

int arraylist_remove(ArrayList *array, int data) {
    if(!array) {
        return 0;
    }

    if(array->length == 0) {
        return 0;
    }

    for(size_t k = 0; k < array->length; k++) {
        if(array->array[k] == data) {
            array->length--;
            memmove(&array->array[k], &array->array[k + 1], sizeof(int) * (array->length - k));
            return 1;
        }
    }

    return 0;
}

size_t arraylist_length(const ArrayList *array) {
    if(!array) {
        return 0;
    }

    return array->length;
}

int arraylist_at(const ArrayList *array, size_t i) {
    if(!array) {
        return -1; // Indice non valido
    }

    if(i >= array->length) {
        return -1;
    }

    return array->array[i];
}

int arraylist_clear(ArrayList *array) {
    if(!array) {
        return 0;
    }

    array->length = 0;

    return 1;
}

void arraylist_free(ArrayList **array) {
    if(!array || !*array) {
        return;
    }

    free((*array)->array);
    free(*array);

    *array = NULL;
}
