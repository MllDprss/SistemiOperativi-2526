#include <stdio.h>
#include <stdlib.h>

#include <utility.h>

#define ARGC_COUNT 2

int main(int argc, char *argv[]) {
    if(argc != ARGC_COUNT) {
        fprintf(
            stderr,
            ">>>OPERATORE: Numero di argomenti errato!\n"
            ">>>OPERATORE: SINOSSI -> %s <sem_ctl_id>\n",
            argv[0]
        );
        exit(EXIT_FAILURE);
    }

    char *stazione_assegnata = argv[1];

    int sem_id;
    if(string_to_int(argv[1], &sem_id) != SUCCESS) {
        fprintf(stderr, ">>>OPERATORE: Id del semaforo di controllo non valido!\n");
        exit(EXIT_FAILURE);
    }

    semaforo_decremento(sem_id, 0);
    printf(">>>UTENTE: Semaforo decrementato!\n");

    return EXIT_SUCCESS;
}