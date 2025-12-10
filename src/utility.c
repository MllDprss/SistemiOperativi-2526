#include "utility.h"

int string_to_int(const char *s, int *i) {
    char *endptr;

    *i = (int)strtol(s, &endptr, 10);

    // Controllo che il valore del parametro sia valido (non: xyz, xyz123, 123xyz)
    if(endptr == s || (*endptr != '\0' && *endptr != '\n')) {
        return 0;
    }

    return 1;
}

int string_to_real(const char *s, double *d) {
    char *endptr;

    *d = strtod(s, &endptr);

    // Controllo che il valore del parametro sia valido (non: xyz, xyz123, 123xyz)
    if(endptr == s || (*endptr != '\0' && *endptr != '\n')) {
        return 0;
    }

    return 1;
}

void inizializzazione_statistiche(struct Statistiche *stat){
    stat->num_utenti_serviti_tot = 0;
    stat->num_utenti_non_serviti_tot = 0;
    stat->num_utenti_serviti_avg_day = 0;
    stat->num_utenti_non_serviti_avg_day = 0;

    stat->num_piatti_tot = 0;
    stat->num_primi_piatti_tot = 0;
    stat->num_secondi_piatti_tot = 0;
    stat->num_dolci_tot = 0;

    stat->num_piatti_avanzati_tot = 0;
    stat->num_primi_piatti_avanzati_tot = 0;
    stat->num_secondi_piatti_avanzati_tot = 0;
    stat->num_dolci_avanzati_tot = 0;

    stat->num_piatti_avg_day = 0;
    stat->num_primi_piatti_avg_day = 0;
    stat->num_secondi_piatti_avg_day = 0;
    stat->num_dolci_avg_day = 0;

    stat->num_piatti_avanzati_avg_day = 0;
    stat->num_primi_piatti_avanzati_avg_day = 0;
    stat->num_secondi_piatti_avanzati_avg_day = 0;
    stat->num_dolci_avanzati_avg_day = 0;

    stat->tempo_attesa_medio_tot = 0.0;
    stat->tempo_attesa_medio_primi_tot = 0.0;
    stat->tempo_attesa_medio_secondi_tot = 0.0;
    stat->tempo_attesa_medio_dolci_tot = 0.0;

    stat->tempo_attesa_medio_avg_day = 0.0;
    stat->tempo_attesa_medio_primi_avg_day = 0.0;
    stat->tempo_attesa_medio_secondi_avg_day = 0.0;
    stat->tempo_attesa_medio_dolci_avg_day = 0.0;

    stat->num_operatori_attivi_day = 0;
    stat->num_operatori_attivi_tot = 0;

    stat->num_pause_day = 0;
    stat->num_pause_tot = 0;

    stat->incasso_day = 0.0;
    stat->incasso_tot = 0.0;
    stat->incasso_day_avg = 0.0;
};

/*void aggiornamento_statistiche(struct Statistiche *stat){
    //calcolo delle statistiche avg
    //calcolo delle statistiche tot
};*/

void azzeramento_statistiche_giornaliere(struct Statistiche *stat){
    stat->num_utenti_serviti_avg_day = 0;
    stat->num_utenti_non_serviti_avg_day = 0;

    stat->num_piatti_avg_day = 0;
    stat->num_primi_piatti_avg_day = 0;
    stat->num_secondi_piatti_avg_day = 0;
    stat->num_dolci_avg_day = 0;

    stat->num_piatti_avanzati_avg_day = 0;
    stat->num_primi_piatti_avanzati_avg_day = 0;
    stat->num_secondi_piatti_avanzati_avg_day = 0;
    stat->num_dolci_avanzati_avg_day = 0;

    stat->tempo_attesa_medio_avg_day = 0.0;
    stat->tempo_attesa_medio_primi_avg_day = 0.0;
    stat->tempo_attesa_medio_secondi_avg_day = 0.0;
    stat->tempo_attesa_medio_dolci_avg_day = 0.0;

    stat->num_operatori_attivi_day = 0;
    
    stat->num_pause_day = 0;

    stat->incasso_day = 0.0;
};

void stampa_statistiche(struct Statistiche *stat, FILE *file_stat){
    fprintf(file_stat, "----- STATISTICHE TOTALI -----\n");
    fprintf(file_stat, "Numero utenti serviti totali: %d\n", stat->num_utenti_serviti_tot);
    fprintf(file_stat, "Numero utenti non serviti totali: %d\n", stat->num_utenti_non_serviti_tot);
    fprintf(file_stat, "Numero utenti serviti medi giornalieri: %d\n", stat->num_utenti_serviti_avg_day);
    fprintf(file_stat, "Numero utenti non serviti medi giornalieri: %d\n", stat->num_utenti_non_serviti_avg_day);

    fprintf(file_stat, "Numero piatti totali: %d\n", stat->num_piatti_tot);
    fprintf(file_stat, "Numero primi piatti totali: %d\n", stat->num_primi_piatti_tot);
    fprintf(file_stat, "Numero secondi piatti totali: %d\n", stat->num_secondi_piatti_tot);
    fprintf(file_stat, "Numero dolci totali: %d\n", stat->num_dolci_tot);

    fprintf(file_stat, "Numero piatti avanzati totali: %d\n", stat->num_piatti_avanzati_tot);
    fprintf(file_stat, "Numero primi piatti avanzati totali: %d\n", stat->num_primi_piatti_avanzati_tot);
    fprintf(file_stat, "Numero secondi piatti avanzati totali: %d\n", stat->num_secondi_piatti_avanzati_tot);
    fprintf(file_stat, "Numero dolci avanzati totali: %d\n", stat->num_dolci_avanzati_tot);

    fprintf(file_stat, "Numero piatti medi giornalieri: %d\n", stat->num_piatti_avg_day);
    fprintf(file_stat, "Numero primi piatti medi giornalieri: %d\n", stat->num_primi_piatti_avg_day);
    fprintf(file_stat, "Numero secondi piatti medi giornalieri: %d\n", stat->num_secondi_piatti_avg_day);
    fprintf(file_stat, "Numero dolci medi giornalieri: %d\n", stat->num_dolci_avg_day);

    fprintf(file_stat, "Numero piatti avanzati medi giornalieri: %d\n", stat->num_piatti_avanzati_avg_day);
    fprintf(file_stat, "Numero primi piatti avanzati medi giornalieri: %d\n", stat->num_primi_piatti_avanzati_avg_day);
    fprintf(file_stat, "Numero secondi piatti avanzati medi giornalieri: %d\n", stat->num_secondi_piatti_avanzati_avg_day);
    fprintf(file_stat, "Numero dolci avanzati medi giornalieri: %d\n", stat->num_dolci_avanzati_avg_day);

    fprintf(file_stat, "Tempo di attesa medio totale: %.2f\n", stat->tempo_attesa_medio_tot);
    fprintf(file_stat, "Tempo di attesa medio totale primi: %.2f\n", stat->tempo_attesa_medio_primi_tot);
    fprintf(file_stat, "Tempo di attesa medio totale secondi: %.2f\n", stat->tempo_attesa_medio_secondi_tot);
    fprintf(file_stat, "Tempo di attesa medio totale dolci: %.2f\n", stat->tempo_attesa_medio_dolci_tot);
    
    fprintf(file_stat, "Tempo di attesa medio giornaliero: %.2f\n", stat-> tempo_attesa_medio_avg_day);
    fprintf(file_stat, "Tempo di attesa medio giornaliero primi: %.2f\n", stat-> tempo_attesa_medio_primi_avg_day);
    fprintf(file_stat, "Tempo di attesa medio giornaliero secondi: %.2f\n", stat-> tempo_attesa_medio_secondi_avg_day);
    fprintf(file_stat, "Tempo di attesa medio giornaliero dolci: %.2f\n", stat-> tempo_attesa_medio_dolci_avg_day);

    fprintf(file_stat, "Numero operatori attivi medi giornalieri: %d\n", stat->num_operatori_attivi_day);
    fprintf(file_stat, "Numero operatori attivi totali: %d\n", stat->num_operatori_attivi_tot);

    fprintf(file_stat, "Numero pause medie giornaliere: %d\n", stat->num_pause_day);
    fprintf(file_stat, "Numero pause totali: %d\n", stat->num_pause_tot);

    fprintf(file_stat, "Incasso giornaliero: %.2f\n", stat->incasso_day);
    fprintf(file_stat, "Incasso totale: %.2f\n", stat->incasso_tot);
    fprintf(file_stat, "Incasso medio giornaliero: %.2f\n", stat->incasso_day_avg);
};

//Creazione semaforo
int semaforo_creazione(int n) {
    //creazione semaforo per coordinazione inizializzazione
    int semid = semget(IPC_PRIVATE, n, IPC_CREAT | IPC_EXCL | 0666);
    printf(">>>RESPONSABILE MENSA: id semaforo inizializzazione creato\n");
    if(semid == -1){
        //gestione errore
        fprintf(stderr, ">>>RESPONSABILE MENSA: errore semaforo inizializzazione\n");
        exit(EXIT_FAILURE); 
    }

    return semid;
}

//azioni sui semafori
void semaforo_attesa(int semid, int num_sem){
    struct sembuf sops_attesa;
    sops_attesa.sem_op = 0; //Operazione da fare -1 per wait, +1 signal
    sops_attesa.sem_num = num_sem; //Indice del semaforo su cui operare
    sops_attesa.sem_flg = 0; //Flag dell'operazione

    if(semop(semid, &sops_attesa, 1) == -1){
        if(errno == EAGAIN)
            printf(">>>Semaforo[%d] bloccato!\n", semid);
        //chiusura semaforo
        if(semctl(semid, 0, IPC_RMID) == -1){
        //gestione errore
            fprintf(stderr, ">>>Errore nella rimozione del semaforo\n"); 
            exit(EXIT_FAILURE);
        }
        else
        fprintf(stderr, ">>>Errore attesa semaforo\n"); 
        exit(EXIT_FAILURE);
    }
}

void semaforo_decremento(int semid, int num_sem){
    struct sembuf sops_decremento;
    sops_decremento.sem_op = -1;
    sops_decremento.sem_num = num_sem;
    sops_decremento.sem_flg = 0;
    //decremeta il semaforo di uno
    if(semop(semid, &sops_decremento, 1) == -1){
        fprintf(stderr, ">>>Errore decremento semaforo\n");
        //fprintf(stderr, "Dettagli: semid=%d, num_sem=%d\n", semid, num_sem);
        exit(EXIT_FAILURE);
    }
}

void semaforo_incremento(int semid, int num_sem){
    struct sembuf sops_incremento;
    sops_incremento.sem_op = 1;
    sops_incremento.sem_num = num_sem;
    sops_incremento.sem_flg = 0;
    //incrementa il semaforo di uno
    if(semop(semid, &sops_incremento, 1) == -1){
        fprintf(stderr, ">>>Errore incremento semaforo\n");
        exit(EXIT_FAILURE);
    }
}

//deallocazione semaforo
void deallocazione_semaforo(int semid){
    if(semctl(semid, 0, IPC_RMID) == -1){
        //gestione errore
        fprintf(stderr, ">>>Errore nella rimozione del semaforo\n"); 
        exit(EXIT_FAILURE);
    }
}

//aggancio a memoria condivisa
void attach_memcondivisa(int memid){
    void* mem = shmat(memid, NULL, 0);
    if(mem == (void*)-1){
        //gestione errore
        fprintf(stderr, ">>>Errore nell'aggancio della memoria condivisa\n");
        exit(EXIT_FAILURE);
    }
    return mem;
}

//sgancio memoria condivisa
void detach_memcondivisa(void* mem){
    if(shmdt(mem) == -1){
        //gestione errore
        fprintf(stderr, ">>>Errore nello sganciamento della memoria condivisa\n"); 
        exit(EXIT_FAILURE);
    }
}

//deallocazione memoria condivisa
void deallocazione_memcondivisa(int memid){
    if(shmctl(memid, IPC_RMID, NULL) == -1){
        //gestione errore
        fprintf(stderr, ">>>Errore nella rimozione della memoria condivisa delle statistiche\n"); 
        exit(EXIT_FAILURE);
    }
}

//dellocazione coda messaggi
void deallocazione_coda(int msgid){
    if (msgctl(msgid, IPC_RMID, NULL) == -1) {
        //gestione errore
        fprintf(stderr, ">>>Errore durante la deallocazione della coda di messaggi");
        exit(EXIT_FAILURE);
    }
}