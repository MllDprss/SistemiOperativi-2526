#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ARGC_COUNT 2

#define MAX_LINE_LEN 256

#define PARAMETER_NUM 22

#define equals(str1, str2) (strcmp(str1, str2) == 0)

int SIM_DURATION = -1;
int N_NANO_SECS = -1;
int OVERLOAD_THRESHOLD = -1;

int NOF_WORKERS = -1;
int NOF_USERS = -1;
int NOF_WK_SEATS_PRIMI = -1;
int NOF_WK_SEATS_SECONDI = -1;
int NOF_WK_SEATS_COFFEE = -1;
int NOF_WK_SEATS_CASSA = -1;
int NOF_TABLE_SEATS = -1;
int NOF_PAUSE = -1;

int AVG_SRVC_PRIMI = -1;
int AVG_SRVC_SECONDI = -1;
int AVG_SRVC_COFFEE = -1;
int AVG_SRVC_CASSA = -1;

int AVG_REFILL_PRIMI = -1;
int MAX_PORZIONI_PRIMI = -1;

int AVG_REFILL_SECONDI = -1;
int MAX_PORZIONI_SECONDI = -1;

double PRICE_PRIMI = -1;
double PRICE_SECONDI = -1;
double PRICE_COFFEE = -1;

//apertura file
void apertura_file(FILE **file, char const *name, char *method) {
    *file = fopen(name, method);

    if(*file == NULL){
        fprintf(stderr, ">>RESPONSABILE MENSA: Impossibile aprire il file!\n");
        exit(EXIT_FAILURE);
    }
}

//chiusura file
void chiusura_file(FILE *file) {
    if(fclose(file) == EOF){
        fprintf(stderr, ">>RESPONSABILE MENSA: Errore nella chiusura del file!\n"); 
        exit(EXIT_FAILURE);
    }
}

int set_parametro_int(int *p, int value, const char *p_name, size_t *p_count) {
    if(*p != -1) {
        fprintf(stderr, ">>RESPONSABILE MENSA: Parametro <%s> già inizializzato!\n", p_name);
        return 0;
    }

    *p = value;
    (*p_count)++;

    return 1;
}

int set_parametro_double(double *p, double value, const char *p_name, size_t *p_count) {
    if(*p != -1) {
        fprintf(stderr, ">>RESPONSABILE MENSA: Parametro <%s> già inizializzato!\n", p_name);
        return 0;
    }

    *p = value;
    (*p_count)++;

    return 1;
}

void recupero_dati(FILE *file){
    char line[MAX_LINE_LEN];
    char *parameter, *str_value;
    char *check_ptr;
    int value;

    size_t parameter_count = 0;

    while(fgets(line, MAX_LINE_LEN, file)) {
        parameter = strtok(line, ": ");
        str_value = strtok(NULL, ": ");

        if(!parameter || !str_value) {
            continue;
        }

        value = strtol(str_value, &check_ptr, 10);

        // Controllo che il valore del parametro sia valido (non: xyz, xyz123, 123xyz)
        if(check_ptr == str_value || (*check_ptr != '\0' && *check_ptr != '\n')) {
            fprintf(stderr, ">>RESPONSABILE MENSA: Valore del parametro <%s> non valido!\n", parameter);
            chiusura_file(file);
            exit(EXIT_FAILURE);
        }

        if(equals(parameter, "SIM_DURATION")) {
            if(!set_parametro_int(&SIM_DURATION, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "N_NANO_SECS")) {
            if(!set_parametro_int(&N_NANO_SECS, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "OVERLOAD_THRESHOLD")) {
            if(!set_parametro_int(&OVERLOAD_THRESHOLD, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_WORKERS")) {
            if(!set_parametro_int(&NOF_WORKERS, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_USERS")) {
            if(!set_parametro_int(&NOF_USERS, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_WK_SEATS_PRIMI")) {
            if(!set_parametro_int(&NOF_WK_SEATS_PRIMI, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_WK_SEATS_SECONDI")) {
            if(!set_parametro_int(&NOF_WK_SEATS_SECONDI, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_WK_SEATS_COFFEE")) {
            if(!set_parametro_int(&NOF_WK_SEATS_COFFEE, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_WK_SEATS_CASSA")) {
            if(!set_parametro_int(&NOF_WK_SEATS_CASSA, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_TABLE_SEATS")) {
            if(!set_parametro_int(&NOF_TABLE_SEATS, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_PAUSE")) {
            if(!set_parametro_int(&NOF_PAUSE, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_SRVC_PRIMI")) {
            if(!set_parametro_int(&AVG_SRVC_PRIMI, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_SRVC_SECONDI")) {
            if(!set_parametro_int(&AVG_SRVC_SECONDI, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_SRVC_COFFEE")) {
            if(!set_parametro_int(&AVG_SRVC_COFFEE, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_SRVC_CASSA")) {
            if(!set_parametro_int(&AVG_SRVC_CASSA, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_REFILL_PRIMI")) {
            if(!set_parametro_int(&AVG_REFILL_PRIMI, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "MAX_PORZIONI_PRIMI")) {
            if(!set_parametro_int(&MAX_PORZIONI_PRIMI, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_REFILL_SECONDI")) {
            if(!set_parametro_int(&AVG_REFILL_SECONDI, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "MAX_PORZIONI_SECONDI")) {
            if(!set_parametro_int(&MAX_PORZIONI_SECONDI, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "PRICE_PRIMI")) {
            if(!set_parametro_double(&PRICE_PRIMI, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "PRICE_SECONDI")) {
            if(!set_parametro_double(&PRICE_SECONDI, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "PRICE_COFFEE")) {
            if(!set_parametro_double(&PRICE_COFFEE, value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else {
            fprintf(stderr, ">>RESPONSABILE MENSA: Parametro <%s> non identificato!\n", parameter);
            chiusura_file(file);
            exit(EXIT_FAILURE);
        }
    }

    if(parameter_count != PARAMETER_NUM) {
        fprintf(stderr, ">>RESPONSABILE MENSA: Non sono stati inizializzati tutti i parametri!\n");
        chiusura_file(file);
        exit(EXIT_FAILURE);
    }
}

int main(int argc, char *argv[]) {
    FILE *config_dati;

    if(argc != ARGC_COUNT) {
        fprintf(stderr, ">>RESPONSABILE MENSA: Numero di argomenti errato!\n");
        exit(EXIT_FAILURE);
    }

    apertura_file(&config_dati, argv[1], "rt");

    recupero_dati(config_dati);

    chiusura_file(config_dati);

    return EXIT_SUCCESS;
}
