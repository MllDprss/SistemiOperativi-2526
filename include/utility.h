#ifndef __UTILITY_H__
#define __UTILITY_H__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <errno.h>
#include <unistd.h>

#include <sys/signal.h>
#include <sys/wait.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <sys/msg.h>


// --- MACRO GLOBALI ---
// Lunghezza massima di una linea nel file .conf
#define MAX_LINE_LEN 256

// Valore timeout (secondi) per sem_wait_zero()
#define TIMEOUT_VALUE_SEM 5

// Macro per numero di argomenti per ogni processo
#define ARG_COUNT_RESPONSABILE_MENSA 4
#define ARG_COUNT_OPERATORE 3
#define ARG_COUNT_UTENTE 2

// Macro per i colori dei log
#ifdef LOG_COLOR
#define LOG_COLOR_END "\033[0m"
#define LOG_COLOR_GREEN "\033[0;32m"
#define LOG_COLOR_YELLOW "\033[0;33m"
#define LOG_COLOR_RED "\033[0;31m"
#else
#define LOG_COLOR_END ""
#define LOG_COLOR_GREEN ""
#define LOG_COLOR_YELLOW ""
#define LOG_COLOR_RED ""
#endif // LOG_COLOR

// Macro per il logging su console
#define LOG(process, fmt, ...) printf(LOG_COLOR_GREEN " [%d] >>>" process ": " fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__)
#define LOG_WARNING(process, fmt, ...) printf(LOG_COLOR_YELLOW " [%d] >>>" process ": " fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__)
#define LOG_ERROR(process, fmt, ...) fprintf(stderr, LOG_COLOR_RED " [%d] >>>" process ": " fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__)

// Macro per verificare se due stringhe sono uguali
#define equals(str1, str2) (strcmp(str1, str2) == 0)

// -- IDENTIFICATORI RISORSE IPC PER ftok() --
#define ID_SEM_CTRL_OPERATORI   0x01
#define ID_SEM_CTRL_UTENTI      0x02
#define ID_SEM_WK_SEATS_PRIMI   0x03
#define ID_SEM_WK_SEATS_SECONDI 0x04
#define ID_SEM_WK_SEATS_COFFEE  0x05
#define ID_SEM_WK_SEATS_CASSA   0x06
#define ID_SHMEM_STAT           0x07
#define ID_SHMEM_MENU           0x08

// -- SEGNALI PERSONALIZZATI --
#define SIGSTARTSIM SIGUSR1


// --- UTILITÀ GENERALI ---
// Funzione di supporto ...
void void_handler(int sig);
// Funzioni per convertire stringhe in numeri interi/reali
int string_to_int(const char *s, int *i);
int string_to_real(const char *s, double *d);


// --- UTILITÀ STATISTICHE ---
// Struct delle statistiche
typedef struct {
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
} Statistiche;

// Funzioni che operano sulle statistiche
void inizializzazione_statistiche(Statistiche *stats);
void aggiornamento_statistiche(Statistiche *stat);
void azzeramento_statistiche_giornaliere(Statistiche *stat);
void stampa_statistiche(Statistiche *stat, FILE *file_stat);


// --- CODE DI MESSAGGI ---
struct mqueue_buf {
    long mtype;
    char mtext[MAX_LINE_LEN];
};

int mqueue_create(const char *key_path, char key_id);
int mqueue_get(const char *key_path, char key_id);
int mqueue_send(int id, struct mqueue_buf *msg);
int mqueue_receive(int id, struct mqueue_buf *msg, long type);
int mqueue_destroy(int id);


// --- SEMAFORI ---
// Union per i semafori
union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

// Enum per errori di sem_wait_zero()
typedef enum {
    SEM_SUCCESS = 0,
    SEM_TIMEOUT_ERR,
    SEM_RANGE_ERR,
    SEM_MALLOC_ERR,
    SEM_GENERIC_ERR
} semerr_t;

// Funzioni per la gestione semplificata dei semafori
int sem_create(int n, const char *key_path, char key_id);
int sem_get(const char *key_path, char key_id);
semerr_t sem_wait_zero(int id, int i, int timeout_s);
semerr_t sem_set_value(int id, int i, int val);
semerr_t sem_set_all(int id, int num, int val);
int sem_lock(int id, int i);
int sem_release(int id, int i);
int sem_destroy(int id);


// --- SEGMENTI DI MEMORIA CONDIVISA ---
// Segmento di memoria condivisa con semaforo di controllo
typedef struct {
    int id;
    void *segment;
    size_t size;
    int id_sem;
} shmem_seg;

// Enum per gli errori dei segmenti di memoria
typedef enum {
    SHM_SUCCESS = 0,
    SHM_CREATE_ERR,
    SHM_KEYGEN_ERR,
    SHM_GET_INFO_ERR,
    SHM_DESTROY_ERR,
    SHM_SEM_CREATE_ERR,
    SHM_SEM_SET_VAL_ERR,
    SHM_SEM_DESTROY_ERR,
    SHM_ATTACH_ERR,
    SHM_DETACH_ERR,
    SHM_SIZE_ERR,
    SHM_LOCK_ERR,
    SHM_RELEASE_ERR,
    SHM_WRITE_ERR,
    SHM_READ_ERR,
    SHM_GENERIC_ERR
} shmerr_t;

shmerr_t shmem_create(size_t n, size_t size, const char *key_path, char key_id, shmem_seg *shm);
shmerr_t shmem_get(const char *key_path, char key_id, shmem_seg *shm);
shmerr_t shmem_write(void *data, size_t n, size_t size, shmem_seg *shm);
shmerr_t shmem_read(void *data, size_t n, size_t size, shmem_seg *shm);
shmerr_t shmem_destroy(shmem_seg *shm);

#endif //__UTILITY_H__
