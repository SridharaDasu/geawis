#!/bin/bash
# Run in the batch directory, where Condor returned one folder per seed.
set -euo pipefail
sample=$1 first=$2 parts=$3 events=$4
case "$sample" in minbias|ttbar|hllhc-z|hllhc-z-tau|training) ;; *) exit 1 ;; esac
export LC_ALL=C
work=$(mktemp -d "merge-$sample.XXXXXXXX")
dest="../$sample"
for ((seed=first; seed<first+parts; seed++)); do
  base="$sample-$seed/$sample"
  [[ -s "$base.root" && $(head -1 "$base.csv") == 'iEvent, iObject, pt, eta, phi, id' ]]
  tail -1 "$base.csv" | grep -q "^$events, 195, .*[,] 15$"
  csvs+=("$base.csv")
  roots+=("$base.root")
done

hadd "$work/$sample.root" "${roots[@]}"
root -b -l -q "makePlots.cpp(\"$work/$sample.root\")"
images=("$work/plots/$sample-"*.png)
[[ ${#images[@]} -ge 30 ]]
for p in "${images[@]}" "$work/plots/$sample-"{PuppiPT,PuppiEta,PuppiPhi,PuppiPID}.png; do
  [[ -s "$p" ]]
done

exec 9>../.generation.lock
flock -w 7200 9 || { echo "Generation active. Retry merge later." >&2; exit 1; }
mkdir -p "$dest/plots" ../../plots
# Release space before writing the merged CSV. Keep all parts until publication.
for old in "$dest/$sample.csv" "$dest/$sample-calo.csv"; do
  if [[ -f "$old" ]]; then unlink "$old"; fi
done
gawk -F, -v n="$events" '
  function fail() {print "Invalid input: " FILENAME " line " FNR > "/dev/stderr"; exit 1}
  FNR==1 {
    if (NR==1) print
    event=0; slot=195
    next
  }
  {
    if (NF!=6) fail()
    if ($1!=event) {
      if ($1!=event+1 || slot!=195 || event>=n) fail()
      event++; slot=-1
    }
    if ($2<=slot || $2>195 || ($2>192 && $2!=slot+1)) fail()
    slot=$2+0
    if (slot<192 && $3<=0) fail()
    if (slot<144 ? ($6<0 || $6>7) : $6!=(slot<156?8:slot<168?9:slot<180?11:slot<192?10:slot-180)) fail()
    sub(/^[0-9]+/, (ARGIND-1)*n+event)
    print
  }
  ENDFILE {if (event!=n || slot!=195) fail()}
' "${csvs[@]}" > "$work/$sample.csv"
tail -1 "$work/$sample.csv" | grep -q "^$((parts*events)), 195, .*[,] 15$"
mv "$work/$sample"{.csv,.root} "$dest/"
mv "${images[@]}" "$dest/plots/"
if [[ $sample != training ]]; then
  plots=(PuppiPT PuppiEta PuppiPhi PuppiPID)
  if [[ $sample == ttbar ]]; then
    plots+=({EG,IsoEG,Jet,Tau}{PT,Eta,Phi} {MET,MHT}{PT,Phi} ETPT HTPT)
  fi
  for plot in "${plots[@]}"; do
    cp "$dest/plots/$sample-$plot.png" "$work/"
    mv "$work/$sample-$plot.png" ../../plots/
  done
fi
rmdir "$work/plots" "$work"
for file in "${csvs[@]}" "${roots[@]}"; do unlink "$file"; done
for file in "${csvs[@]}"; do rmdir "${file%/*}"; done
echo "DONE $sample ($((parts*events)) events)"
