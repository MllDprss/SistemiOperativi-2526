#include <intlist.h>

#include <stdlib.h>

typedef struct IntNode {
    int data;
    struct IntNode *next;
} IntNode;

typedef struct IntList {
    IntNode *head;
    size_t length;
} IntList;

IntList *intlist_create(void) {
    IntList *l = (IntList *)malloc(sizeof(IntList));
    if(!l) {
        return NULL;
    }

    l->head = NULL;
    l->length = 0;

    return l;
}

int intlist_append(IntList *l, int i) {
    if(!l) {
        return 0;
    }

    IntNode *n = (IntNode *)malloc(sizeof(IntNode));
    if(!n) {
        return 0;
    }

    n->data = i;
    n->next = l->head;

    l->head = n;
    l->length++;

    return 1;
}

size_t intlist_length(IntList *l) {
    if(!l) {
        return 0;
    }

    return l->length;
}

int intlist_contains(IntList *l, int i) {
    if(!l) {
        return 0;
    }

    IntNode *cur = l->head;
    while(cur) {
        if(cur->data == i) {
            return 1;
        }
        cur = cur->next;
    }

    return 0;
}

void intlist_clear(IntList *l) {
    if(!l) {
        return;
    }

    IntNode *cur = l->head;
    while(cur) {
        l->head = l->head->next;
        free(cur);
        cur = l->head;

        l->length--;
    }
}

void intlist_free(IntList **l) {
    if(!l || !*l) {
        return;
    }

    intlist_clear(*l);
    free(*l);

    *l = NULL;
}
