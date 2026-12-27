#!/bin/bash
# Launch minbias/hllhc-z/ttbar data generation as three parallel, session-detached
# jobs (setsid + disown), so they survive the launching shell disconnecting.
#
# Usage: ./run_in_background.sh [numberOfEvents]
#   numberOfEvents defaults to 1500000 (~500MB/sample, based on the observed
#   ~330 bytes/event in minbias.csv at 100k events).
set -euo pipefail

cd "$(dirname "$0")"

NEVENTS="${1:-1500000}"

[[ "$NEVENTS" =~ ^[1-9][0-9]*$ ]] || { echo "Expected a positive event count" >&2; exit 1; }
export GEAWIS_GENERATOR_EVENTS="$NEVENTS"

for c in minbias hllhc-z ttbar; do
  mkdir -p "../data/${c}"
  setsid bash -c "
    source ../setup.sh
    echo '=== ${c} (${NEVENTS} events) ==='; date
    time ./generateData.exe ${c}.cards
  " < /dev/null > "../data/${c}/${c}_generateData.log" 2>&1 &
  disown
  echo "Launched ${c} (PID $!) -> ../data/${c}/${c}_generateData.log"
done

echo "All three jobs launched in parallel. Tail progress with: tail -f data/*/*_generateData.log"
