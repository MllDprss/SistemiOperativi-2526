#!/bin/bash

# Configurazione
N_SIM=1000
COMANDO="./bin/responsabile_mensa ./input/token.key ./input/config_dati.conf ./input/menu.txt"
STRINGA_A="UTENTE: Sono stato inizializzato correttamente!"
STRINGA_B="UTENTE: Sono stato terminato correttamente!"

# Contatori
count_a=0
count_b=0

echo "Inizio $N_SIM simulazioni..."

for i in $(seq 1 $N_SIM); do
    echo "Simulazione $i/$N_SIM"

    # Esegui COMANDO redirigendo su file
    $COMANDO > "output/output-$i.txt" #2> "output/error-$i.txt"

    # Conta occorrenze nel file (solo output di COMANDO1)
    a=$(grep -c "$STRINGA_A" "output/output-$i.txt")
    b=$(grep -c "$STRINGA_B" "output/output-$i.txt")

    count_a=$((count_a + a))
    count_b=$((count_b + b))

    echo "  Stringa A: $a occorrenze, Stringa B: $b occorrenze"
done

echo ""
echo "========== RISULTATI =========="
echo "Totale simulazioni: $N"
echo "Occorrenze '$STRINGA_A': $count_a"
echo "Occorrenze '$STRINGA_B': $count_b"
echo "==============================="
