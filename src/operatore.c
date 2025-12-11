#include <stdio.h>
#include <stdlib.h>

#include <utility.h>

#define ARGC_COUNT 3

int main(int argc, char *argv[]) {
    if(argc != ARGC_COUNT) {
        fprintf(
            stderr,
            ">>>OPERATORE: Numero di argomenti errato!\n"
            ">>>OPERATORE: SINOSSI -> %s <stazione_assegnata> <sem_ctl_id>\n",
            argv[0]
        );
        exit(EXIT_FAILURE);
    }

    int sem_id;

    if(string_to_int(argv[2], &sem_id) != SUCCESS) {
        fprintf(stderr, ">>>OPERATORE: Id del semaforo di controllo non valido!\n");
        exit(EXIT_FAILURE);
    }

    sem_lock(sem_id, 0);

    printf(">>>OPERATORE: Sono assegnato a %s!\n", argv[1]);

    return EXIT_SUCCESS;
}