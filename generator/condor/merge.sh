#!/bin/bash
# Run in the batch directory, where Condor returned one folder per seed.
set -euo pipefail
sample=$1 first=$2 parts=$3 events=$4
export LC_ALL=C
work=$(mktemp -d "merge-$sample.XXXXXXXX")
for ((seed=first; seed<first+parts; seed++)); do
  base="$sample-$seed/$sample"
  puppi+=("$base.csv")
  calo+=("$base-calo.csv")
  roots+=("$base.root")
done

# Preserve the payload verbatim, including sparse hardware slot numbers.
combine() {
  local last=$1
  shift
  awk -F, -v n="$events" -v last="$last" '
    function fail() {print "Invalid input: " FILENAME " line " FNR > "/dev/stderr"; exit 1}
    FNR==1 {
      if (NR==1) {header=$0; print}
      if ($0!=header) fail()
      event=0; slot=last; sums=0
      next
    }
    {
      if ($1!=event) {
        if ($1!=event+1 || slot!=last || event>=n) fail()
        event++; slot=-1
      }
      if ($2<=slot || $2>last || ($2!=slot+1 && (last==143 || $2>48))) fail()
      slot=$2+0
      sub(/^[0-9]+/, (ARGIND-1)*n+event)
      print
    }
    ENDFILE {if (event!=n || slot!=last) fail()}
  ' "$@"
}
combine 143 "${puppi[@]}" > "$work/$sample.csv"
combine 51 "${calo[@]}" > "$work/$sample-calo.csv"
hadd "$work/$sample.root" "${roots[@]}"
root -b -l -q "makePlots.cpp(\"$work/$sample.root\")"
images=("$work/plots/$sample-"*.png)
[[ ${#images[@]} -ge 32 ]]
for p in "${images[@]}" "$work/plots/$sample-"{PuppiPT,PuppiEta,PuppiPhi,PuppiPID}.png; do
  [[ -s "$p" ]]
done
echo "Validated $work ($((parts*events)) events)"
exec 9>../.generation.lock
flock -w 300 9 || { echo "Local batch active. Outputs retained in $work. Retry merge after it stops." >&2; exit 1; }
mkdir -p "../$sample/plots" ../../plots
mv "$work/$sample"{.csv,-calo.csv,.root} "../$sample/"
mv "${images[@]}" "../$sample/plots/"
if [[ $sample != training ]]; then
  for p in "../$sample/plots/$sample-"{PuppiPT,PuppiEta,PuppiPhi,PuppiPID}.png; do
    cp "$p" "$work/"
    mv "$work/${p##*/}" ../../plots/
  done
fi
rmdir "$work/plots" "$work"
echo "DONE $sample"
