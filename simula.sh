#!/bin/bash

# Numero di volte da eseguire il comando
VOLTE=200

# Il comando da eseguire
COMANDO="./bin/responsabile_mensa ./input/token.key ./input/config_overload.conf ./input/menu.txt"

# Cancella i file di log
> output.txt
> error.txt

# Esegue il comando X volte
for i in $(seq 1 $VOLTE); do
    echo "Esecuzione $i di $VOLTE..."
    $COMANDO >> output.txt 2>> error.txt
done

echo "Completato! Controlla output.ans e error.txt"