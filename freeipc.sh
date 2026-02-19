#!/bin/bash
# ipcrm_all.sh — Rimuove tutte le risorse IPC su macOS
# (shared memory, semaphori, message queue)

#set -euo pipefail

removed=0

echo "==> Rimozione shared memory segments (shmem)..."
while IFS= read -r id; do
    echo $id
    [[ -z "$id" ]] && continue
    ipcrm -m "$id" 2>/dev/null && echo "  rimosso shmem id=$id" && ((removed++)) || true
done < <(ipcs -m | cut -d" " -f2)

echo "==> Rimozione semaphore sets..."
while IFS= read -r id; do
    [[ -z "$id" ]] && continue
    ipcrm -s "$id" 2>/dev/null && echo "  rimosso sem id=$id" && ((removed++)) || true
done < <(ipcs -s | cut -d" " -f2)

echo "==> Rimozione message queues..."
while IFS= read -r id; do
    [[ -z "$id" ]] && continue
    ipcrm -q "$id" 2>/dev/null && echo "  rimossa mqueue id=$id" && ((removed++)) || true
done < <(ipcs -q | cut -d" " -f2)

echo ""
echo "Fatto. Risorse IPC rimosse: $removed"



killall -SIGKILL operatore
killall -SIGKILL utente
killall -SIGKILL responsabile_mensa