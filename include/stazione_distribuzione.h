#ifndef __STAZIONE_DISTRIBUZIONE_H__
#define __STAZIONE_DISTRIBUZIONE_H__

#include <utility.h>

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

// Valore simbolico quantita' infinita di piatti
#define QT_INFINITA_PIATTI -99

typedef enum {
    TS_PRIMI = 0, TS_SECONDI = 1, TS_DESSERT = 2, TS_CASSA = 3, TS_NESSUNA = 4
} TipoStazione;

#define STAZIONE_TO_STR(s) ( \
    (s) == TS_PRIMI ? "PRIMI" : ( \
        (s) == TS_SECONDI ? "SECONDI" : ( \
            (s) == TS_DESSERT ? "DESSERT" : ( \
                (s) == TS_CASSA ? "CASSA" : "NESSUNA" \
            ) \
        ) \
    ) \
)

#define GET_MQUEUE_UTENTI_FTOK_ID(s) ( \
    (s) == TS_PRIMI ? ID_MQUEUE_UTENTI_PRIMI : ( \
        (s) == TS_SECONDI ? ID_MQUEUE_UTENTI_SECONDI : ( \
            (s) == TS_DESSERT ? ID_MQUEUE_UTENTI_DESSERT : ( \
                (s) == TS_CASSA ? ID_MQUEUE_UTENTI_CASSA : -1 \
            ) \
        ) \
    ) \
)

#define GET_MQUEUE_OPERATORI_FTOK_ID(s) ( \
    (s) == TS_PRIMI ? ID_MQUEUE_OPERATORI_PRIMI : ( \
        (s) == TS_SECONDI ? ID_MQUEUE_OPERATORI_SECONDI : ( \
            (s) == TS_DESSERT ? ID_MQUEUE_OPERATORI_DESSERT : ( \
                (s) == TS_CASSA ? ID_MQUEUE_OPERATORI_CASSA : -1 \
            ) \
        ) \
    ) \
)

#define GET_SEM_SEATS_OPERATORI_FTOK_ID(s) ( \
    (s) == TS_PRIMI ? ID_SEM_SEATS_OPERATORI_PRIMI : ( \
        (s) == TS_SECONDI ? ID_SEM_SEATS_OPERATORI_SECONDI : ( \
            (s) == TS_DESSERT ? ID_SEM_SEATS_OPERATORI_DESSERT : ( \
                (s) == TS_CASSA ? ID_SEM_SEATS_OPERATORI_CASSA : -1 \
            ) \
        ) \
    ) \
)

#define GET_SEM_SRVC_UTENTI_FTOK_ID(s) ( \
    (s) == TS_PRIMI ? ID_SEM_SRVC_UTENTI_PRIMI : ( \
        (s) == TS_SECONDI ? ID_SEM_SRVC_UTENTI_SECONDI : ( \
            (s) == TS_DESSERT ? ID_SEM_SRVC_UTENTI_DESSERT : ( \
                (s) == TS_CASSA ? ID_SEM_SRVC_UTENTI_CASSA : -1 \
            ) \
        ) \
    ) \
)

#define GET_PERCENT_AVG_SRVC(s) ( \
    (s) == TS_PRIMI ? 50 : ( \
        (s) == TS_SECONDI ? 50 : ( \
            (s) == TS_DESSERT ? 80 : ( \
                (s) == TS_CASSA ? 20 : 0 \
            ) \
        ) \
    ) \
)

typedef struct {
    TipoStazione tipo;
    int tempo_medio_servizio; //AVG_SRVC_*

    int posti_lavoro_totali;  //NOF_WK_SEATS_*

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
            double ricavo_totale;
            double prezzo_primi;
            double prezzo_secondi;
            double prezzo_dessert;
        };
    };
} Stazione;

#endif // __STAZIONE_DISTRIBUZIONE_H__
