#ifndef __UTILITY_H__
#define __UTILITY_H__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <errno.h>

#include <sys/sem.h>
#include <sys/shm.h>
#include <sys/ipc.h>
#include <sys/msg.h>

// Lunghezza massima di una linea nel file .conf
#define MAX_LINE_LEN 256

// Funzioni per il logging su console
#define LOG(fmt, ...) {printf(fmt, ##__VA_ARGS__); puts("");}
#define LOG_ERROR(fmt, ...) {fprintf(stderr, fmt, ##__VA_ARGS__); puts("");}

// Funzione per verificare se due stringhe sono uguali
#define equals(str1, str2) (strcmp(str1, str2) == 0)

// Enum per la gestione degli errori
typedef enum {
    SUCCESS = 0,
    FILE_OPEN_ERR,
    FILE_CLOSE_ERR,
    STR_TO_INT_ERR,
    STR_TO_REAL_ERR,
    PARAM_ALREADY_SET_ERR,
    PARAM_UNKNOWN_ERR,
    PARAM_NOT_INIT_ERR,
    PARAM_INVALID_ERR,
    MENU_BAD_FORMAT_ERR,
    MENU_OVERFLOW_ERR,
    MENU_NOT_ENOUGH_DISHES_ERR,
    FORK_ERR,
    EXECVE_ERR,
} ErrorCode;

// Struct delle statistiche
struct Statistiche {
    // Utenti serviti e non serviti in totale
    int num_utenti_serviti_tot;
    int num_utenti_non_serviti_tot;
    int num_utenti_serviti_avg_day;
    int num_utenti_non_serviti_avg_day;
    // Piatti serviti in totale
    int num_piatti_tot;
    int num_primi_piatti_tot;
    int num_secondi_piatti_tot;
    int num_dolci_tot;
    // Piatti avanzati in totale
    int num_piatti_avanzati_tot;
    int num_primi_piatti_avanzati_tot;
    int num_secondi_piatti_avanzati_tot;
    int num_dolci_avanzati_tot;
    // Piatti distribuiti in media al giorno
    int num_piatti_avg_day;
    int num_primi_piatti_avg_day;
    int num_secondi_piatti_avg_day;
    int num_dolci_avg_day;
    // Piatti avanzati in media al giorno
    int num_piatti_avanzati_avg_day;
    int num_primi_piatti_avanzati_avg_day;
    int num_secondi_piatti_avanzati_avg_day;
    int num_dolci_avanzati_avg_day;
    // Tempo medio di attesa degli utenti totale
    double tempo_attesa_medio_tot;
    double tempo_attesa_medio_primi_tot;
    double tempo_attesa_medio_secondi_tot;
    double tempo_attesa_medio_dolci_tot;
    // Tempo medio di attesa degli utenti al giorno
    double tempo_attesa_medio_avg_day;
    double tempo_attesa_medio_primi_avg_day;
    double tempo_attesa_medio_secondi_avg_day;
    double tempo_attesa_medio_dolci_avg_day;
    // Operatori
    int num_operatori_attivi_day;
    int num_operatori_attivi_tot;
    // Pause
    int num_pause_day;
    int num_pause_tot;
    // Incasso
    double incasso_day;
    double incasso_tot;
    double incasso_day_avg;
};

// Funzioni per convertire stringhe in numeri interi/reali
ErrorCode string_to_int(const char *s, int *i);
ErrorCode string_to_real(const char *s, double *d);

void inizializzazione_statistiche(struct Statistiche *stats);
void aggiornamento_statistiche(struct Statistiche *stat);
void azzeramento_statistiche_giornaliere(struct Statistiche *stat);
void stampa_statistiche(struct Statistiche *stat, FILE *file_stat);

struct msgqbuf {
    long mtype;
    char mtext[MAX_LINE_LEN];
};

int mqueue_create(void);
int mqueue_send(int id, struct msgqbuf *msg);
int mqueue_receive(int id, struct msgqbuf *msg, long type);
int mqueue_destroy(int id);

// Union per i semafori
union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

// Funzioni per la gestione semplificata dei semafori
int sem_create(int n);
int sem_wait_zero(int id, int i);
int sem_set_value(int id, int i, int val);
int sem_lock(int id, int i);
int sem_release(int id, int i);
int sem_destroy(int id);

int shmem_create(size_t size);
void *shmem_attach(int id);
int shmem_detach(void *addr);
int shmem_destroy(int id);

#endif //__UTILITY_H__
