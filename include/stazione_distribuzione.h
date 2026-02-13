#ifndef __STAZIONE_DISTRIBUZIONE_H__
#define __STAZIONE_DISTRIBUZIONE_H__

#include <utility.h>

// Numero massimo di piatti per tipologia nel menu
#define MAX_DISHES 32

// Numero di stazioni di distribuzione
#define NUM_STAZIONI_DISTRIBUZIONE 4
// Numero di categorie dei piatti (numero di stazioni tranne la cassa)
#define NUM_CATEGORIE_PIATTI (NUM_STAZIONI_DISTRIBUZIONE - 1)
// Numero minimo di piatti per PRIMI-SECONDI
#define MIN_DISHES_PRIMI_SECONDI 2
// Numero minimo di piatti per dolci
#define MIN_DISHES_DOLCI 1
// Numero minimo di piatti per caffe'
#define MIN_DISHES_CAFFE 4

// Valore simbolico quantita' infinita di piatti
#define QT_INFINITA_PIATTI -99

// Enum utilizzata per gestire stazioni e categorie piatti
typedef enum {
    TS_PRIMI   = 0,
    TS_SECONDI = 1,
    TS_CAFFE   = 2,
    TS_CASSA   = 3,
    TS_NESSUNA = 4    // Usato nelle iterazioni per indicarne la fine
} TipoStazione;

// Macro per ottenere la stringa della stazione a partire dal codice
#define STAZIONE_TO_STR(s) ( \
    (s) == TS_PRIMI ? "primi" : ( \
        (s) == TS_SECONDI ? "secondi" : ( \
            (s) == TS_CAFFE ? "caffe'" : ( \
                (s) == TS_CASSA ? "cassa" : "nessuna" \
            ) \
        ) \
    ) \
)

#define GET_PERCENT_AVG_SRVC(s) ( \
    (s) == TS_PRIMI ? 50 : ( \
        (s) == TS_SECONDI ? 50 : ( \
            (s) == TS_CAFFE ? 80 : ( \
                (s) == TS_CASSA ? 20 : 0 \
            ) \
        ) \
    ) \
)

// --- STRUCT STAZIONE DI DISTRIBUZIONE ---
typedef struct {
    int tempo_medio_servizio; //AVG_SRVC_*
    int posti_lavoro_totali;  //NOF_WK_SEATS_*

    // Separazione tra CASSA e PRIMI-SECONDI-CAFFE
    union {
        // Stazione PRIMI-SECONDI-CAFFE
        struct {
            char piatti[MAX_DISHES][MAX_LINE_LEN];
            int quant[MAX_DISHES];
            int num_piatti;
        };

        // Stazione CASSA
        struct {
            double prezzi[NUM_CATEGORIE_PIATTI];
        };
    };
} Stazione;

#endif // __STAZIONE_DISTRIBUZIONE_H__
