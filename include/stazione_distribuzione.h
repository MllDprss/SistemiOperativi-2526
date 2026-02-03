#ifndef __STAZIONE_DISTRIBUZIONE_H__
#define __STAZIONE_DISTRIBUZIONE_H__

#include <utility.h>

// Numero massimo di piatti per tipologia nel menu
#define MAX_DISHES 32

// Numero di stazioni di distribuzione
#define NUM_STAZIONI_DISTRIBUZIONE 4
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
    TS_CAFFE = 2,
    TS_CASSA   = 3,
    TS_NESSUNA = 4    // Usato nelle iterazioni per indicarne la fine
} TipoStazione;

// Macro per ottenere la stringa della stazione a partire dal codice
#define STAZIONE_TO_STR(s) ( \
    (s) == TS_PRIMI ? "PRIMI" : ( \
        (s) == TS_SECONDI ? "SECONDI" : ( \
            (s) == TS_CAFFE ? "CAFFE'" : ( \
                (s) == TS_CASSA ? "CASSA" : "NESSUNA" \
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

#define GET_SEM_SEATS_OPERATORI_KEY(s) ( \
    (s) == TS_PRIMI ? KEY_SEM_SEATS_OPERATORI_PRIMI : ( \
        (s) == TS_SECONDI ? KEY_SEM_SEATS_OPERATORI_SECONDI : ( \
            (s) == TS_CAFFE ? KEY_SEM_SEATS_OPERATORI_CAFFE : ( \
                (s) == TS_CASSA ? KEY_SEM_SEATS_OPERATORI_CASSA : -1 \
            ) \
        ) \
    ) \
)

#define GET_SEM_SRVC_UTENTI_KEY(s) ( \
    (s) == TS_PRIMI ? KEY_SEM_SRVC_UTENTI_PRIMI : ( \
        (s) == TS_SECONDI ? KEY_SEM_SRVC_UTENTI_SECONDI : ( \
            (s) == TS_CAFFE ? KEY_SEM_SRVC_UTENTI_CAFFE : ( \
                (s) == TS_CASSA ? KEY_SEM_SRVC_UTENTI_CASSA : -1 \
            ) \
        ) \
    ) \
)

#define GET_MQUEUE_UTENTI_KEY(s) ( \
    (s) == TS_PRIMI ? KEY_MQUEUE_UTENTI_PRIMI : ( \
        (s) == TS_SECONDI ? KEY_MQUEUE_UTENTI_SECONDI : ( \
            (s) == TS_CAFFE ? KEY_MQUEUE_UTENTI_CAFFE : ( \
                (s) == TS_CASSA ? KEY_MQUEUE_UTENTI_CASSA : -1 \
            ) \
        ) \
    ) \
)

#define GET_MQUEUE_OPERATORI_KEY(s) ( \
    (s) == TS_PRIMI ? KEY_MQUEUE_OPERATORI_PRIMI : ( \
        (s) == TS_SECONDI ? KEY_MQUEUE_OPERATORI_SECONDI : ( \
            (s) == TS_CAFFE ? KEY_MQUEUE_OPERATORI_CAFFE : ( \
                (s) == TS_CASSA ? KEY_MQUEUE_OPERATORI_CASSA : -1 \
            ) \
        ) \
    ) \
)

// --- COMUNICAZIONE UTENTE OPERATORE ---
#define NUM_CATEGORIE_PIATTI (NUM_STAZIONI_DISTRIBUZIONE - 1)

#define CODICE_TERMINA_ATTESA_IN_CODA -99

#define CODICE_PIATTO_SCELTO -1
#define CODICE_PIATTO_NON_SCELTO -2
#define CODICE_CATEGORIA_FINITA -3

typedef struct UORequest {
    pid_t user_pid;
    union {
        int piatto;
        uint8_t categorie_scelte[NUM_CATEGORIE_PIATTI]; 
    };
    struct timespec tempo_arrivo;
} UORequest;

typedef struct UOResponse {
    int sem_idx;
    union {
        int available;
        double price;
    };
} UOResponse;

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
            double ricavo_totale;
            double prezzi[NUM_CATEGORIE_PIATTI];
        };
    };
} Stazione;

#endif // __STAZIONE_DISTRIBUZIONE_H__
