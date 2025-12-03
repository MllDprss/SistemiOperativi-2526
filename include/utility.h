#ifndef __UTILITY_H__
#define __UTILITY_H__

#include <stdio.h>
#include <stdlib.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <errno.h>

//struct delle statistiche
struct Statistiche {
    //utenti serviti e non serviti in totale
    int num_utenti_serviti_tot;
    int num_utenti_non_serviti_tot;
    int num_utenti_serviti_avg_day;
    int num_utenti_non_serviti_avg_day;
    //piatti serviti in totale
    int num_piatti_tot;
    int num_primi_piatti_tot;
    int num_secondi_piatti_tot;
    int num_dolci_tot;
    //piatti avanzati in totale
    int num_piatti_avanzati_tot;
    int num_primi_piatti_avanzati_tot;
    int num_secondi_piatti_avanzati_tot;
    int num_dolci_avanzati_tot;
    //piatti distribuiti in media al giorno
    int num_piatti_avg_day;
    int num_primi_piatti_avg_day;
    int num_secondi_piatti_avg_day;
    int num_dolci_avg_day;
    //piatti avanzati in media al giorno
    int num_piatti_avanzati_avg_day;
    int num_primi_piatti_avanzati_avg_day;
    int num_secondi_piatti_avanzati_avg_day;
    int num_dolci_avanzati_avg_day;
    //tempo medio di attesa degli utenti totale
    double tempo_attesa_medio_tot;
    double tempo_attesa_medio_primi_tot;
    double tempo_attesa_medio_secondi_tot;
    double tempo_attesa_medio_dolci_tot;
    //tempo medio di attesa degli utenti al giorno
    double tempo_attesa_medio_avg_day;
    double tempo_attesa_medio_primi_avg_day;
    double tempo_attesa_medio_secondi_avg_day;
    double tempo_attesa_medio_dolci_avg_day;
    //operatori
    int num_operatori_attivi_day;
    int num_operatori_attivi_tot;
    //pause
    int num_pause_day;
    int num_pause_tot;
    //incasso
    double incasso_day;
    double incasso_tot;
    double incasso_day_avg;
};

//struct messaggi
struct msgA {
  long mtype;
  int mtext;
};

void inizializzazione_statistiche(struct Statistiche *stats);
void aggiornamento_statistiche(struct Statistiche *stat);
void azzeramento_statistiche_giornaliere(struct Statistiche *stat);
void stampa_statistiche(struct Statistiche *stat, FILE *file_stat);

int semaforo_creazione(void);
void semaforo_attesa(int semid);
void semaforo_decremento(int semid);
void semaforo_incremento(int semid);
void deallocazione_semaforo(int semid);

void sganciamento_memcondivisa(void* mem);
void deallocazione_memcondivisa(int shmid);

void deallocazione_coda(int msgid);

#endif //__UTILITY_H__
