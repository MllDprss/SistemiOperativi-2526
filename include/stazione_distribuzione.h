#ifndef __STAZIONE_DISTRIBUZIONE_H__
#define __STAZIONE_DISTRIBUZIONE_H__

#include <utility.h>

#include <ipc/shared_memory.h>

// Numero massimo di piatti per tipologia nel menu
#define MAX_DISHES 32
#define MAX_DOLCI (MAX_DISHES / 2)
#define MAX_CAFFE (MAX_DISHES / 2)

typedef enum {
    PRIMI, SECONDI, DESSERT, CASSA
} TipoStazione;

struct stazione_base_t {
    TipoStazione tipo;
    int tempo_medio_servizio; //AVG_SRVC_*

    int posti_lavoro_totali;  //NOF_WK_SEATS_*
    int id_mqueue_operatori;  //forse
    int id_mqueue_utenti;
    int id_sem_srvc_utenti;
    int id_sem_wk_seats;
};

typedef struct {
    struct stazione_base_t sb;
    int max_porzioni;

    union {
        struct {
            char piatti[MAX_DISHES][MAX_LINE_LEN];
            int quant[MAX_DISHES];
            int num_piatti;
        };

        struct {
            char dolci[MAX_DOLCI][MAX_LINE_LEN];
            int quant_dolci[MAX_DOLCI];
            short num_dolci;

            char caffe[MAX_CAFFE][MAX_LINE_LEN];
            int quant_caffe[MAX_CAFFE];
            short num_caffe;
        };
    };
} Stazione;

typedef struct {
    struct stazione_base_t sb;

    double prezzo_primo;
    double prezzo_secondo;
    double prezzo_dessert;
} Cassa;

#endif // __STAZIONE_DISTRIBUZIONE_H__
