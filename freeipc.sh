#!/bin/bash
# ipcrm_all.sh — Rimuove tutte le risorse IPC su macOS
# (shared memory, semaphori, message queue)

set -euo pipefail

removed=0

echo "==> Rimozione shared memory segments (shmem)..."
while IFS= read -r id; do
    [[ -z "$id" ]] && continue
    ipcrm -m "$id" 2>/dev/null && echo "  rimosso shmem id=$id" && ((removed++)) || true
done < <(ipcs -m | awk 'NR>2 && /^[0-9]/ {print $2}')

echo "==> Rimozione semaphore sets..."
while IFS= read -r id; do
    [[ -z "$id" ]] && continue
    ipcrm -s "$id" 2>/dev/null && echo "  rimosso sem id=$id" && ((removed++)) || true
done < <(ipcs -s | awk 'NR>2 && /^[0-9]/ {print $2}')

echo "==> Rimozione message queues..."
while IFS= read -r id; do
    [[ -z "$id" ]] && continue
    ipcrm -q "$id" 2>/dev/null && echo "  rimossa mqueue id=$id" && ((removed++)) || true
done < <(ipcs -q | awk 'NR>2 && /^[0-9]/ {print $2}')

echo ""
echo "Fatto. Risorse IPC rimosse: $removed"



killall -sSIGKILL operatore
killall -sSIGKILL utente
killall -sSIGKILL responsabile_mensa