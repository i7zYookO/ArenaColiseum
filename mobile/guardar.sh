#!/usr/bin/env bash
# Leaves the results of a build in the branch: guardar.sh android STATE
set -uo pipefail
NEW=$(mktemp -d); cp -r salida/. "$NEW/"; BUILT=$(git rev-parse HEAD)
git config user.name "github-actions[bot]"; git config user.email "41898282+github-actions[bot]@users.noreply.github.com"
for TRY in 1 2 3 4 5; do
  git fetch -q origin celular && git checkout -qf -B celular origin/celular
  rm -rf "descargas/$1"; mkdir -p "descargas/$1"; cp -r "$NEW/." "descargas/$1/"; echo "$2, codigo $BUILT" > "descargas/$1/estado.txt"
  git add -f "descargas/$1"; git commit -qm "App de $1: $2"; git push -q origin celular && exit 0; sleep $((TRY * 3))
done
exit 1
