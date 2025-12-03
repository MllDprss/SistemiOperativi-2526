#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>
#include <sys/wait.h>

// --- COSTANTI ---
// Numero di argomenti previsti
#define ARGC_COUNT 2
// Lunghezza massima di una linea nel file .conf
#define MAX_LINE_LEN 256
// Numero di parametri previsti nel file .conf
#define PARAMETER_NUM 22
// Numero minimo di lavoratori per coprire tutte le postazioni
#define MIN_NOF_WORKERS 4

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

int string_to_real(const char *s, double *d) {
    char *endptr;

    *d = strtod(s, &endptr);

    // Controllo che il valore del parametro sia valido (non: xyz, xyz123, 123xyz)
    if(endptr == s || (*endptr != '\0' && *endptr != '\n')) {
        return 0;
    }

    return 1;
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
    double value;

    size_t parameter_count = 0;

    while(fgets(line, MAX_LINE_LEN, file)) {
        parameter = strtok(line, ": ");
        str_value = strtok(NULL, ": ");

        if(!parameter || !str_value) {
            continue;
        }

        if(!string_to_real(str_value, &value)) {
            fprintf(stderr, ">>RESPONSABILE MENSA: Valore del parametro <%s> non valido!\n", parameter);
            chiusura_file(file);
            exit(EXIT_FAILURE);
        }

        if(equals(parameter, "SIM_DURATION")) {
            if(!set_parametro_int(&SIM_DURATION, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "N_NANO_SECS")) {
            if(!set_parametro_int(&N_NANO_SECS, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "OVERLOAD_THRESHOLD")) {
            if(!set_parametro_int(&OVERLOAD_THRESHOLD, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_WORKERS")) {
            if(!set_parametro_int(&NOF_WORKERS, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_USERS")) {
            if(!set_parametro_int(&NOF_USERS, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_WK_SEATS_PRIMI")) {
            if(!set_parametro_int(&NOF_WK_SEATS_PRIMI, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_WK_SEATS_SECONDI")) {
            if(!set_parametro_int(&NOF_WK_SEATS_SECONDI, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_WK_SEATS_COFFEE")) {
            if(!set_parametro_int(&NOF_WK_SEATS_COFFEE, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_WK_SEATS_CASSA")) {
            if(!set_parametro_int(&NOF_WK_SEATS_CASSA, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_TABLE_SEATS")) {
            if(!set_parametro_int(&NOF_TABLE_SEATS, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "NOF_PAUSE")) {
            if(!set_parametro_int(&NOF_PAUSE, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_SRVC_PRIMI")) {
            if(!set_parametro_int(&AVG_SRVC_PRIMI, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_SRVC_SECONDI")) {
            if(!set_parametro_int(&AVG_SRVC_SECONDI, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_SRVC_COFFEE")) {
            if(!set_parametro_int(&AVG_SRVC_COFFEE, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_SRVC_CASSA")) {
            if(!set_parametro_int(&AVG_SRVC_CASSA, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_REFILL_PRIMI")) {
            if(!set_parametro_int(&AVG_REFILL_PRIMI, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "MAX_PORZIONI_PRIMI")) {
            if(!set_parametro_int(&MAX_PORZIONI_PRIMI, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "AVG_REFILL_SECONDI")) {
            if(!set_parametro_int(&AVG_REFILL_SECONDI, (int)value, parameter, &parameter_count)) {
                chiusura_file(file);
                exit(EXIT_FAILURE);
            }
        } else if(equals(parameter, "MAX_PORZIONI_SECONDI")) {
            if(!set_parametro_int(&MAX_PORZIONI_SECONDI, (int)value, parameter, &parameter_count)) {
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
    
    //apertura_file(&file_stat, "statistiche.txt", "w");

    //Controllo sul numero iniziali di lavoratori
    if(NOF_WORKERS < MIN_NOF_WORKERS) {
        fprintf(stderr, ">>RESPONSABILE MENSA: Numero di lavoratori insufficiente per coprire tutte le postazioni!\n");
        chiusura_file(config_dati);
        exit(EXIT_FAILURE);
    }

    //##############################################################################################
    char *stazioni[] = {"PRIMI", "SECONDI", "COFFEE", "CASSA"};
    // Creazione operatori standard
    for(int k = 0; k < MIN_NOF_WORKERS - 1; k++) {
        pid_t pid = fork();
        char *argv_operatore[2] = {"operatore", stazioni[k]};

        switch(pid) {
            case -1:
                return EXIT_FAILURE;

            case 0:
                execve("./bin/operatore", argv_operatore, NULL);
                fprintf(stderr, ">>RESPONSABILE MENSA: Impossibile creare OPERATORE!\n");
                chiusura_file(config_dati);
                exit(EXIT_FAILURE);
                break;

            default:
                break;
        }
    }

    // Creazione operatore cassa
    pid_t pid = fork();
    char *argv_operatore_cassa[2] = {"operatore_cassa", stazioni[3]};

    switch(pid) {
        case -1:
            return EXIT_FAILURE;

        case 0:
            execve("./bin/operatore_cassa", argv_operatore_cassa, NULL);
            fprintf(stderr, ">>RESPONSABILE MENSA: Impossibile creare OPERATORE CASSA!\n");
            chiusura_file(config_dati);
            exit(EXIT_FAILURE);
            break;

        default:
            break;
    }

    // ORDINAMENTO###################################################
    int avg_srvcs[] = {AVG_SRVC_PRIMI, AVG_SRVC_SECONDI, AVG_SRVC_COFFEE, AVG_SRVC_CASSA};
    for(int i = 0; i < 4; i++) {
        for(int j = 0; j < 3; j++) {
            if(avg_srvcs[j] < avg_srvcs[j+1]) {
                int temp = avg_srvcs[j];
                avg_srvcs[j] = avg_srvcs[j+1];
                avg_srvcs[j+1] = temp;

                char *stemp = stazioni[j];
                stazioni[j] = stazioni[j+1];
                stazioni[j+1] = stemp;
            }
        }
    }
    // ORDINAMENTO###################################################

    int i = NOF_WORKERS - MIN_NOF_WORKERS;
    int k = 0;
    while(i > 0) {
        // Assegnazione stazioni con priorità
        pid_t pid = fork();

        if(equals(stazioni[k], "CASSA")) {
            char *argv_operatore_cassa[2] = {"operatore_cassa", stazioni[k]};

            switch(pid) {
                case -1:
                    return EXIT_FAILURE;

                case 0:
                    execve("./bin/operatore_cassa", argv_operatore_cassa, NULL);
                    fprintf(stderr, ">>RESPONSABILE MENSA: Impossibile creare OPERATORE CASSA!\n");
                    chiusura_file(config_dati);
                    exit(EXIT_FAILURE);
                    break;

                default:
                    break;
            }
        } else {
            char *argv_operatore[2] = {"operatore", stazioni[k]};

            switch(pid) {
                case -1:
                    return EXIT_FAILURE;

                case 0:
                    execve("./bin/operatore", argv_operatore, NULL);
                    fprintf(stderr, ">>RESPONSABILE MENSA: Impossibile creare OPERATORE!\n");
                    chiusura_file(config_dati);
                    exit(EXIT_FAILURE);
                    break;

                default:
                    break;
            }
        }

        i--;
        k = (k == 3) ? 0 : k + 1;
    }
    //##############################################################################################

    for(int k = 0; k < NOF_USERS; k++) {
        pid_t pid = fork();
        char *argv_utente[1] = {"utente"};

        switch(pid) {
            case -1:
                return EXIT_FAILURE;

            case 0:
                execve("./bin/utente", argv_utente, NULL);
                fprintf(stderr, ">>RESPONSABILE MENSA: Impossibile creare UTENTE!\n");
                chiusura_file(config_dati);
                exit(EXIT_FAILURE);
                break;

            default:
                break;
        }
    }

    //##############################################################################################

    chiusura_file(config_dati);

    return EXIT_SUCCESS;
}
