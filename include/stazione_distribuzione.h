#ifndef __STAZIONE_DISTRIBUZIONE_H__
#define __STAZIONE_DISTRIBUZIONE_H__

typedef enum {
    PRIMI, SECONDI, DOLCI, CASSA
} TipoPiatto;

typedef struct {
    TipoPiatto tipo;
    int tempo_medio_servizio; //ARG_SRVC_* +- 50%
    int max_porzioni; //MAX_PORZIONI_*

    int posti_lavoro_totali; //NOF_WK_SEATS_*
    int posti_lavoro_occupati; //o direttamente semaforo
    int id_coda_dipendenti; //forse
    int id_coda_utenti; //forse
    int id_sem_stazione_utenti; //forse
    int id_shmem_statistiche;
    int id_shmem_menu;
} Stazione;

#endif // __STAZIONE_DISTRIBUZIONE_H__
