//Penso che tutto va in utility.c/h visto che sono funzioni che vengono viste dagli operatori
//oppure in responsabile_mensa.c/h ma non ne ho idea

//Struct per categoria dei piatti
typedef struct {
    //MAX_ITEMS: numero massimo di piatti per categoria, per evitare overflow vari, da decidere quanto vale
    char piatti[MAX_ITEMS][MAX_LINE_LEN];
    int conteggio;
} Categoria;

//Struct di tutto il menù
typedef struct {
    Categoria primi;
    Categoria secondi;
    Categoria dolci;
} Menu;

//Funzione per leggere il file "menu.txt" e popolare la struct Menu
void leggiMenu(const char* filename, Menu* menu) {
    FILE* file_menu;
    apertura_file(&file_menu, filename, "rt");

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
        //forse è meglio usare strstr se vogliamo essere più flessibili
        if (strcmp(line, "- PRIMI -") == 0) {
            categoria_corrente = 0;
        } else if (strcmp(line, "- SECONDI -") == 0) {
            categoria_corrente = 1;
        } else if (strcmp(line, "- DOLCI -") == 0) {
            categoria_corrente = 2;
        } else if (categoria_corrente != -1 && strlen(line) > 0) {
            //Aggiungi piatto alla categoria corrente
            switch (categoria_corrente) {
                case 0:
                    if(menu->primi.conteggio < MAX_ITEMS){
                        strcpy(menu->primi.piatti[menu->primi.conteggio++], line);
                    }
                    break;
                case 1:
                    if(menu->secondi.conteggio < MAX_ITEMS){
                        strcpy(menu->secondi.piatti[menu->secondi.conteggio++], line);
                    }
                    break;
                case 2:
                    if(menu->dolci.conteggio < MAX_ITEMS){
                        strcpy(menu->dolci.piatti[menu->dolci.conteggio++], line);
                    }
                    break;
            }
        }
    }

    chiusura_file(file_menu);

}
