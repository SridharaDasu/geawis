#!/bin/bash
# The executable and one card are transferred into the job sandbox.
set -eo pipefail
sample=$1
seed=$2
export GEAWIS_GENERATOR_EVENTS=$3
source /cvmfs/cms.cern.ch/cmsset_default.sh
pushd /cvmfs/cms.cern.ch/el9_amd64_gcc12/cms/cmssw/CMSSW_15_1_2/src
eval "$(scram runtime -sh)"
popd
mkdir cards
mv "$sample.cards" cards/
chmod +x generateData.exe
./generateData.exe "cards/$sample.cards" "$seed"
out="data/$sample"
tail -1 "$out/$sample.csv" | grep -q "^$3, 143, "
tail -1 "$out/$sample-calo.csv" | grep -q "^$3, 51, "
test -s "$out/$sample.root"
mv "$out" "$sample-$seed"
