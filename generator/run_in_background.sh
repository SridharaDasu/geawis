#!/bin/bash
# Usage: ./run_in_background.sh [events-per-sample]
set -euo pipefail
cd "$(dirname "$0")"

samples=(minbias hllhc-z hllhc-z-tau ttbar)

run_sample() {
  local sample=$1 count=$2 dest="../data/$1" work output plot
  trap 'echo "FAILED at line $LINENO on $(date)" >&2' ERR
  work=$(mktemp -d "$dest/.run.XXXXXXXX")
  echo "Starting $sample ($count events) in $work on $(date)"
  mkdir "$work/cards"
  cp "$sample.cards" "$work/cards/"
  output="$work/data/$sample"

  # Keep CMS settings out of the standalone ROOT plotting process.
  GEAWIS_GENERATOR_EVENTS="$count" bash -c '
    source ../setup.sh || exit 1
    exec ./generateData.exe "$1"
  ' bash "$work/cards/$sample.cards"

  # Check the final HT slot before replacing any published output.
  tail -n 1 "$output/$sample.csv" | grep -q "^$count, 195, "
  env -i HOME="$HOME" PATH=/usr/bin:/bin /usr/bin/root -b -l -q \
    "makePlots.cpp(\"$output/$sample.root\")"

  local images=("$output/plots/$sample-"*.png)
  [[ ${#images[@]} -ge 30 ]]
  for plot in "${images[@]}" "$output/plots/$sample-"{PuppiPT,PuppiEta,PuppiPhi,PuppiPID}.png; do
    [[ -s "$plot" ]]
  done
  mkdir -p "$dest/plots" ../plots
  mv "$output/$sample"{.csv,.root} "$dest/"
  if [[ -f "$dest/$sample-calo.csv" ]]; then unlink "$dest/$sample-calo.csv"; fi
  mv "${images[@]}" "$dest/plots/"
  for plot in "$dest/plots/$sample-"{PuppiPT,PuppiEta,PuppiPhi,PuppiPID}.png; do
    cp "$plot" "$work/"
    mv "$work/${plot##*/}" ../plots/
  done
  unlink "$work/cards/$sample.cards"
  rmdir "$work/cards" "$output/plots" "$output" "$work/data" "$work"
  echo "DONE $sample ($count events, ${#images[@]} plots) on $(date)"
}

if [[ ${1:-} == --worker ]]; then
  run_sample "$2" "$3"
  exit
fi

# A service manager can keep this shell alive until every worker finishes.
wait_workers=false
if [[ ${1:-} == --wait ]]; then
  wait_workers=true
  shift
fi
count=${1:-1500000}
[[ $# -le 1 && $count =~ ^[1-9][0-9]*$ && $count -le 2147483647 ]] ||
  { echo "Usage: $0 [positive event count]" >&2; exit 1; }
[[ -x ./generateData.exe && -x /usr/bin/root && -r makePlots.cpp ]] ||
  { echo "Build generateData.exe and check standalone ROOT and makePlots.cpp" >&2; exit 1; }
mkdir -p ../data
# The workers inherit the lock so a second batch cannot overwrite their files.
exec 9>../data/.generation.lock
flock -n 9 || { echo "A generation batch is already running" >&2; exit 1; }
for sample in "${samples[@]}"; do
  [[ -r "$sample.cards" ]] || { echo "Missing $sample.cards" >&2; exit 1; }
  mkdir -p "../data/$sample"
done
for sample in "${samples[@]}"; do
  log="../data/$sample/${sample}_generateData.log"
  nohup setsid bash ./run_in_background.sh --worker "$sample" "$count" </dev/null >"$log" 2>&1 &
  workers+=("$!")
  echo "Launched $sample (PID $!) -> $log"
done

if "$wait_workers"; then
  status=0
  for pid in "${workers[@]}"; do
    wait "$pid" || status=1
  done
  exit "$status"
fi
