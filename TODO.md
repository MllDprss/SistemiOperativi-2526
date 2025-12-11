1) rimuovere ErrorCode: faremo tante enum ma solo quando servono. Altrimenti usiamo i log e valori booleani

2) separare i caffè e i dolci nel menu: devo controllare che siano 1 e 1. Ora controlla solo se ne ho 2 senza distinzioni

3) spostare controllo categorie prima di controllo numero minimo categorie

4) creare enum per Errori di create_subprocess:
enum subprocess_error {
    SUCCESS,
    FORK_FAILED,
    EXECVE_FAILED,
};

5) rimuovere i file dalle variabili globali (gli chiudo prima di allocare le risorse)

6) sistemare la funzione sem_wait_zero aggiungendo un timeout (o usare un altro meccanismo)

7) modificare nome struct mgsqbuf in mqueue_buf

8) ho dovuto fare due serie di if per i parametri. Gli fondo (ma alcuni dovranno essere messi prima degli altri) o lascio così?
