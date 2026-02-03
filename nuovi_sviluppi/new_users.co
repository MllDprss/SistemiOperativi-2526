#define _GNU_SOURCE
#include <utility.h>
#include <stazione_distribuzione.h>
#include <ipc/shared_memory.h>
#include <signal.h>

// nome processo, n_new_users, ftok_file_path
int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <N_NEW_USERS> <file_chiave>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    int n_new_users = atoi(argv[1]);
    char *ftok_path = argv[2];

    shmem_seg shmem_aux = {-1, (void *)-1, 0, -1};
    AuxParams aux;
    
    if (shmem_get_ro(ftok_path, ID_SHMEM_AUX_PAR, &shmem_aux) == SHM_SUCCESS) {
        shmem_read(&aux, 1, sizeof(AuxParams), &shmem_aux);
    } else {
        LOG_ERROR("NUOVO UTENTE", "Impossibile leggere dalla memoria condivisa dei parametri ausiliari!");
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < n_new_users; i++) {
        pid_t pid = fork();

        if (pid == 0) {
            char *argv_utente[] = {"utente", ftok_path, NULL};
            execv("./bin/utente", argv_utente);
            perror("Errore execv");
            exit(EXIT_FAILURE);
        } else if (pid > 0) {
            sleep_ns(aux.n_nano_secs / 10); 
            
            // Invio il segnale per far partire l'utente, perchè l'utente "nasce" in stato sospeso
            kill(pid, SIGCONT);
        }
    }

    printf("Lanciati %d nuovi utenti.\n", n_new_users);
    return 0;
}