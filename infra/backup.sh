#!/bin/bash
# Mission 3 - US3 : sauvegarde quotidienne de la base MariaDB (lancée par cron à 3 h)
# Garde 7 jours de sauvegardes dans ~/sauvegardes. Le mot de passe reste dans le conteneur.
set -o pipefail
DOSSIER="$HOME/sauvegardes"
FICHIER="$DOSSIER/sae503_$(date +%F_%H%M).sql.gz"
mkdir -p "$DOSSIER"
cd "$HOME/SAE503" || exit 1
if docker compose exec -T mariadb sh -c "mariadb-dump -uroot -p\"\$MARIADB_ROOT_PASSWORD\" --single-transaction \"\$MARIADB_DATABASE\"" | gzip > "$FICHIER"; then
  echo "$(date "+%F %T") sauvegarde OK : $FICHIER"
else
  echo "$(date "+%F %T") ERREUR de sauvegarde" >&2
  rm -f "$FICHIER"
  exit 1
fi
find "$DOSSIER" -name "sae503_*.sql.gz" -mtime +7 -delete
