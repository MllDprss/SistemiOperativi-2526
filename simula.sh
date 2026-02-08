#!/bin/bash

# Configurazione
N_SIM=10000
COMANDO="./bin/responsabile_mensa ./input/token.key ./input/config_dati.conf ./input/menu.txt"
STRINGA_A="OPERATORE: Sono stato inizializzato correttamente!"
STRINGA_B="OPERATORE: Sono stato terminato correttamente!"
STRINGA_C="UTENTE: Sono stato inizializzato correttamente!"
STRINGA_D="UTENTE: Sono stato terminato correttamente!"
STRINGA_E="NESSUNA"

echo "Inizio $N_SIM simulazioni..."

for i in $(seq 1 $N_SIM); do
    echo "Simulazione $i/$N_SIM"

    $COMANDO >> "output.txt" 2>> "error.txt"
done

count_a=$(grep -c "$STRINGA_A" "output.txt")
count_b=$(grep -c "$STRINGA_B" "output.txt")
count_c=$(grep -c "$STRINGA_C" "output.txt")
count_d=$(grep -c "$STRINGA_D" "output.txt")
count_e=$(grep -c "$STRINGA_E" "output.txt")

echo ""
echo "========== RISULTATI =========="
echo "Totale simulazioni: $N_SIM"
echo "Occorrenze '$STRINGA_A': $count_a"
echo "Occorrenze '$STRINGA_B': $count_b"
echo "Occorrenze '$STRINGA_C': $count_c"
echo "Occorrenze '$STRINGA_D': $count_d"
echo "Occorrenze '$STRINGA_E': $count_e"
echo "==============================="
