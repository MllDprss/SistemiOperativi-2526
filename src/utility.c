#include "utility.h"

ErrorCode string_to_int(const char *s, int *i) {
    char *endptr;

    *i = (int)strtol(s, &endptr, 10);

    // Controllo che il valore del parametro sia valido (non: xyz, xyz123, 123xyz)
    if(endptr == s || (*endptr != '\0' && *endptr != '\n')) {
        return STR_TO_INT_ERR;
    }

    return SUCCESS;
}

ErrorCode string_to_real(const char *s, double *d) {
    char *endptr;

    *d = strtod(s, &endptr);

    // Controllo che il valore del parametro sia valido (non: xyz, xyz123, 123xyz)
    if(endptr == s || (*endptr != '\0' && *endptr != '\n')) {
        return STR_TO_REAL_ERR;
    }

    return SUCCESS;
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

int semaforo_creazione(int n) {
    if(n <= 0) {
        return -1;
    }

    return semget(IPC_PRIVATE, n, IPC_CREAT | IPC_EXCL | 0666);
}

int semaforo_set_value(int id, int i, int val) {
    if(id == -1 || i < 0 || val < 0) {
        return 0;
    }

    union semun arg = {.val = val};

    return (semctl(id, i, SETVAL, arg) != -1);
}

int semaforo_attesa(int id, int i){
    if(id == -1 || i < 0) {
        return 0;
    }

    struct sembuf sops_attesa = {
        .sem_op = 0,
        .sem_num = i,
        .sem_flg = 0
    };

    if(semop(id, &sops_attesa, 1) == -1) {
        /*Serve?
        man semop: EAGAIN The operation would result in suspension of the calling process but (sem_flg &IPC_NOWAIT) is non-zero.
        ma non impostiamo questo flag
        if(errno == EAGAIN) {
            printf(">>>Semaforo[%d] bloccato!\n", id);
            return 0;
        }
        */

        /*Perchè viene deallocato il semaforo?
        if(semctl(id, 0, IPC_RMID) == -1){
            LOG_ERROR(">>>Errore nella rimozione del semaforo!\n"); 
        } else {
            LOG_ERROR(">>>Errore attesa semaforo!\n");
        }
            */

        return 0;
    }

    return 1;
}

int semaforo_decremento(int id, int i) {
    if(id == -1 || i < 0) {
        return 0;
    }

    struct sembuf sops_decremento = {
        .sem_op = -1,
        .sem_num = i,
        .sem_flg = 0
    };

    return (semop(id, &sops_decremento, 1) != -1);
}

int semaforo_incremento(int id, int i){
    if(id == -1 || i < 0) {
        return 0;
    }

    struct sembuf sops_decremento = {
        .sem_op = 1,
        .sem_num = i,
        .sem_flg = 0
    };

    return (semop(id, &sops_decremento, 1) != -1);
}

int semaforo_distruzione(int id){
    if(id == -1) {
        return 0;
    }

    return (semctl(id, 0, IPC_RMID) != -1);
}

//aggancio a memoria condivisa
/*void attach_memcondivisa(int memid){
    void* mem = shmat(memid, NULL, 0);
    if(mem == (void*)-1){
        //gestione errore
        LOG_ERROR(">>>Errore nell'aggancio della memoria condivisa\n");
        exit(EXIT_FAILURE);
    }
    return mem;
}*/

//sgancio memoria condivisa
void detach_memcondivisa(void* mem){
    if(shmdt(mem) == -1){
        //gestione errore
        LOG_ERROR(">>>Errore nello sganciamento della memoria condivisa\n"); 
        exit(EXIT_FAILURE);
    }
}

//deallocazione memoria condivisa
void deallocazione_memcondivisa(int memid){
    if(shmctl(memid, IPC_RMID, NULL) == -1){
        //gestione errore
        LOG_ERROR(">>>Errore nella rimozione della memoria condivisa delle statistiche\n"); 
        exit(EXIT_FAILURE);
    }
}

//dellocazione coda messaggi
void deallocazione_coda(int msgid){
    if (msgctl(msgid, IPC_RMID, NULL) == -1) {
        //gestione errore
        LOG_ERROR(">>>Errore durante la deallocazione della coda di messaggi");
        exit(EXIT_FAILURE);
    }
}