#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>
#include <sys/wait.h>

#include <utility.h>

// --- COSTANTI ---
// Numero di argomenti previsti
#define ARGC_COUNT 3
// Lunghezza massima di una linea nel file .conf
#define MAX_LINE_LEN 256
// Numero di parametri previsti nel file .conf
#define PARAMETER_NUM 22
// Numero minimo di lavoratori per coprire tutte le postazioni
#define MIN_NOF_WORKERS 4
// Numero massimo di piatti per tipologia nel menu
#define MAX_ITEMS 10

// Array contenente le tipologie delle stazioni
char *tipologie_stazioni[] = {"PRIMI", "SECONDI", "COFFEE", "CASSA"};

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

//Struct per categoria dei piatti
typedef struct {
    //MAX_ITEMS: numero massimo di piatti per categoria, per evitare overflow vari
    char piatti[MAX_ITEMS][MAX_LINE_LEN];
    int conteggio;
} Categoria;

//Struct di tutto il menù
typedef struct {
    Categoria primi;
    Categoria secondi;
    Categoria dolci;
} Menu;

//apertura file
void apertura_file(FILE **file, char const *name, char *method) {
    *file = fopen(name, method);

    if(*file == NULL){
        fprintf(stderr, ">>>RESPONSABILE MENSA: Impossibile aprire il file!\n");
        exit(EXIT_FAILURE);
    }
}

//chiusura file
void chiusura_file(FILE *file) {
    if(fclose(file) == EOF){
        fprintf(stderr, ">>>RESPONSABILE MENSA: Errore nella chiusura del file!\n"); 
        exit(EXIT_FAILURE);
    }
}

int set_parametro_int(int *p, int value, const char *p_name, size_t *p_count) {
    if(*p != -1) {
        fprintf(stderr, ">>>RESPONSABILE MENSA: Parametro <%s> già inizializzato!\n", p_name);
        return 0;
    }

    *p = value;
    (*p_count)++;

    return 1;
}

int set_parametro_double(double *p, double value, const char *p_name, size_t *p_count) {
    if(*p != -1) {
        fprintf(stderr, ">>>RESPONSABILE MENSA: Parametro <%s> già inizializzato!\n", p_name);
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
            fprintf(stderr, ">>>RESPONSABILE MENSA: Valore del parametro <%s> non valido!\n", parameter);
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
            fprintf(stderr, ">>>RESPONSABILE MENSA: Parametro <%s> non identificato!\n", parameter);
            chiusura_file(file);
            exit(EXIT_FAILURE);
        }
    }

    if(parameter_count != PARAMETER_NUM) {
        fprintf(stderr, ">>>RESPONSABILE MENSA: Non sono stati inizializzati tutti i parametri!\n");
        chiusura_file(file);
        exit(EXIT_FAILURE);
    }
}

//Funzione per leggere il file "menu.txt" e popolare la struct Menu
void leggi_menu(FILE* file_menu, Menu* menu) {
    char line[MAX_LINE_LEN];
    // -1: nessuna, 0: primi, 1: secondi, 2: dolci
    int categoria_corrente = -1;

    //Inizializza i conteggi
    menu->primi.conteggio = 0;
    menu->secondi.conteggio = 0;
    menu->dolci.conteggio = 0;

    //Lettura del file riga per riga
    while (fgets(line, MAX_LINE_LEN, file_menu)) {
        //Rimozione dell'invio: strcspn trova la posizione del primo '\n' e la sostituisce con '\0'
        line[strcspn(line, "\n")] = 0;

        //Identificazione della categoria
        if (strstr(line, "PRIMI")) {
            categoria_corrente = 0;
        } else if (strstr(line, "SECONDI")) {
            categoria_corrente = 1;
        } else if (strstr(line, "DOLCI")) {
            categoria_corrente = 2;
        } else if (categoria_corrente != -1 && strlen(line) > 0) {
            //Aggiungi piatto alla categoria corrente
            switch (categoria_corrente) {
                case 0:
                    if(menu->primi.conteggio < MAX_ITEMS){
                        strcpy(menu->primi.piatti[menu->primi.conteggio], line);
                        menu->primi.conteggio++;
                    }
                    break;
                case 1:
                    if(menu->secondi.conteggio < MAX_ITEMS){
                        strcpy(menu->secondi.piatti[menu->secondi.conteggio], line);
                        menu->secondi.conteggio++;
                    }
                    break;
                case 2:
                    if(menu->dolci.conteggio < MAX_ITEMS){
                        strcpy(menu->dolci.piatti[menu->dolci.conteggio], line);
                        menu->dolci.conteggio++;
                    }
                    break;
            }
        }
    }
}

/*void stampa_menu(Menu* menu) {
    printf("--- MENU SALVATO ---\n");
    
    printf("\nI PRIMI (%d piatti):\n", menu->primi.conteggio);
    for(int i = 0; i < menu->primi.conteggio; i++) {
        printf(" - %s\n", menu->primi.piatti[i]);
    }

    printf("\nI SECONDI (%d piatti):\n", menu->secondi.conteggio);
    for(int i = 0; i < menu->secondi.conteggio; i++) {
        printf(" - %s\n", menu->secondi.piatti[i]);
    }

    printf("\nI DOLCI (%d piatti):\n", menu->dolci.conteggio);
    for(int i = 0; i < menu->dolci.conteggio; i++) {
        printf(" - %s\n", menu->dolci.piatti[i]);
    }
}*/

void crea_operatori_minimi(int sem_id) {
    //Controllo sul numero iniziali di lavoratori
    if(NOF_WORKERS < MIN_NOF_WORKERS) {
        fprintf(stderr, ">>>RESPONSABILE MENSA: Numero di lavoratori insufficiente per coprire tutte le postazioni!\n");
        exit(EXIT_FAILURE);
    }

    for(int k = 0; k < MIN_NOF_WORKERS; k++) {
        pid_t pid = fork();
        char sem_id_str[MAX_LINE_LEN]; sprintf(sem_id_str, "%d", sem_id);
        char *argv_operatore[3] = {"operatore", tipologie_stazioni[k], sem_id_str};

        switch(pid) {
            case -1:
                exit(EXIT_FAILURE);

            case 0:
                execve("./bin/operatore", argv_operatore, NULL);
                fprintf(stderr, ">>>RESPONSABILE MENSA: Impossibile creare OPERATORE!\n");
                exit(EXIT_FAILURE);
                break;

            default:
                break;
        }
    }
}

void crea_operatori_con_priorita(int sem_id) {
    //Riordina le tipologie delle stazioni in base al tempo di servizio maggiore
    int avg_srvcs[] = {AVG_SRVC_PRIMI, AVG_SRVC_SECONDI, AVG_SRVC_COFFEE, AVG_SRVC_CASSA};
    for(int i = 0; i < 4; i++) {
        for(int j = 0; j < 3; j++) {
            if(avg_srvcs[j] < avg_srvcs[j+1]) {
                int temp = avg_srvcs[j];
                avg_srvcs[j] = avg_srvcs[j+1];
                avg_srvcs[j+1] = temp;

                char *stemp = tipologie_stazioni[j];
                tipologie_stazioni[j] = tipologie_stazioni[j+1];
                tipologie_stazioni[j+1] = stemp;
            }
        }
    }

    //Assegna gli operatori alle stazioni, considerando la priorità
    int i = NOF_WORKERS - MIN_NOF_WORKERS;
    int k = 0;
    while(i > 0) {
        // Assegnazione stazioni con priorità
        pid_t pid = fork();
        char sem_id_str[MAX_LINE_LEN]; sprintf(sem_id_str, "%d", sem_id);
        char *argv_operatore[3] = {"operatore", tipologie_stazioni[k], sem_id_str};

        switch(pid) {
            case -1:
                exit(EXIT_FAILURE);

            case 0:
                execve("./bin/operatore", argv_operatore, NULL);
                fprintf(stderr, ">>>RESPONSABILE MENSA: Impossibile creare OPERATORE!\n");
                exit(EXIT_FAILURE);
                break;

            default:
                break;
        }

        i--;
        // Controllo che k sia in [0, 3] (Per non leggere fuori dall'array delle tipologie)
        k = (k == 3) ? 0 : k + 1;
    }
}

void crea_utenti(int sem_id) {
    for(int k = 0; k < NOF_USERS; k++) {
        pid_t pid = fork();
        char sem_id_str[MAX_LINE_LEN]; sprintf(sem_id_str, "%d", sem_id);
        char *argv_utente[2] = {"utente", sem_id_str};

        switch(pid) {
            case -1:
                exit(EXIT_FAILURE);

            case 0:
                execve("./bin/utente", argv_utente, NULL);
                fprintf(stderr, ">>>RESPONSABILE MENSA: Impossibile creare UTENTE!\n");
                exit(EXIT_FAILURE);
                break;

            default:
                break;
        }
    }
}

int main(int argc, char *argv[]) {
    FILE *config_dati;
    FILE *file_menu;
    Menu menu_del_giorno;

    if(argc != ARGC_COUNT) {
        fprintf(
            stderr,
            ">>>RESPONSABILE MENSA: Numero di argomenti errato!\n"
            ">>>RESPONSABILE MENSA: SINOSSI -> %s <file_parametri> <file_menu>\n",
            argv[0]
        );
        exit(EXIT_FAILURE);
    }

    apertura_file(&config_dati, argv[1], "rt");
    recupero_dati(config_dati);
    chiusura_file(config_dati);

    apertura_file(&file_menu, argv[2], "rt");
    leggi_menu(file_menu, &menu_del_giorno);
    //stampa_menu(&menu_del_giorno);
    chiusura_file(file_menu);
    
    //apertura_file(&file_stat, "statistiche.txt", "w");
    //chiusura_file(file_stat);

    int sem_operatori_id = semaforo_creazione(1);
    int sem_utenti_id = semaforo_creazione(1);

    union semun arg; arg.val = NOF_WORKERS;
    semctl(sem_operatori_id, 0, SETVAL, arg);
    arg.val = NOF_USERS;
    semctl(sem_utenti_id, 0, SETVAL, arg);

    //Creazione numero minimo di operatori
    crea_operatori_minimi(sem_operatori_id);

    //Creazione numero di operatori rimanenti (con priorità)
    crea_operatori_con_priorita(sem_operatori_id);

    semaforo_attesa(sem_operatori_id, 0);

    //Creazione degli utenti
    crea_utenti(sem_utenti_id);

    //Controllo valore dei semafori (deve essere 0)
    semaforo_attesa(sem_utenti_id, 0);

    //--- INIZIALIZZAZIONE FINITA ---
    printf( "--- INIZIALIZZAZIONE FINITA ---\n");

    deallocazione_semaforo(sem_utenti_id);
    deallocazione_semaforo(sem_operatori_id);

    return EXIT_SUCCESS;
}
