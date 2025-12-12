# TODO

- [ ] Creare mem condivise per statistiche, menù, singole stazioni.
- [ ] Semaforo contatore per i tavoli?

# DOMANDE

- [ ] Cosa sono AVG_REFILL_PRIMI e SECONDI: Valori medi o numero esatto di porzioni?
- [ ] Come lo calcoliamo il tempo per il refill (avviene immediatamente o ci vuole del tempo per refillare)?
- [ ] AVG_REFILL_PRIMI può essere > MAX_PORZIONI_PRIMI
- [ ] Possiamo usare semtimedop? Ci serve per evitare che il processo RESPONSABILE MENSA vada in deadlock. *SPIEGARE MEGLIO*
- [ ] Le risorse non posso essere pensate come processi vero (lanciate con execve)? Tipo la stazione di distribuzione. Gli header file possono esistere senza un file .c corrispondente?
- [ ] AVG_SRCV_* deve essere generato ogni giorno o solo all'inizio della simulazione?