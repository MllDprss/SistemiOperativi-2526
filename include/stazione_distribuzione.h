#define _GNU_SOURCE

#ifndef __STAZIONE_DISTRIBUZIONE_H__
#define __STAZIONE_DISTRIBUZIONE_H__

#include <utility.h>

#include <ipc/shared_memory.h>

// Numero massimo di piatti per tipologia nel menu
#define MAX_DISHES 32
// Numero massimo di dolci per tipologia
#define MAX_DOLCI (MAX_DISHES / 2)
// Numero massimo di caffè per tipologia
#define MAX_CAFFE (MAX_DISHES / 2)

// Numero di stazioni di distribuzione
#define NUM_STAZIONI_DISTRIBUZIONE 4
// Numero minimo di piatti per PRIMI-SECONDI
#define MIN_DISHES_PRIMI_SECONDI 2
// Numero minimo di piatti per DESSERT
#define MIN_DISHES_DESSERT 1

typedef enum {
    NESSUNA = -1, PRIMI = 0, SECONDI = 1, DESSERT = 2, CASSA = 3
} TipoStazione;

#define STAZIONE_TO_STR(s) ( \
    (s) == PRIMI ? "PRIMI" : ( \
        (s) == SECONDI ? "SECONDI" : ( \
            (s) == DESSERT ? "DESSERT" : ( \
                (s) == CASSA ? "CASSA" : "NESSUNA" \
            ) \
        ) \
    ) \
)

typedef struct {
    TipoStazione tipo;
    int tempo_medio_servizio; //AVG_SRVC_*

    int posti_lavoro_totali;  //NOF_WK_SEATS_*
    int id_mqueue_operatori;  //forse
    int id_mqueue_utenti;
    int id_sem_srvc_utenti;
    int id_sem_wk_seats;

    // Separazione tra CASSA e PRIMI-SECONDI-DESSERT
    union {
        // Stazione PRIMI-SECONDI-DESSERT
        struct {
            int max_porzioni;

            // Separazione tra PRIMI-SECONDI e DESSERT
            union {
                // Stazione PRIMI-SECONDI
                struct {
                    char piatti[MAX_DISHES][MAX_LINE_LEN];
                    int quant[MAX_DISHES];
                    int num_piatti;
                };

                // Stazione DESSERT
                struct {
                    char dolci[MAX_DOLCI][MAX_LINE_LEN];
                    int quant_dolci[MAX_DOLCI];
                    short num_dolci;

                    char caffe[MAX_CAFFE][MAX_LINE_LEN];
                    int quant_caffe[MAX_CAFFE];
                    short num_caffe;
                };
            };
        };

        // Stazione CASSA
        struct {
            double prezzo_primi;
            double prezzo_secondi;
            double prezzo_dessert;
        };
    };
} Stazione;

#endif // __STAZIONE_DISTRIBUZIONE_H__
