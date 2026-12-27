#!/bin/bash
# Run from a Condor submit host in the shared checkout.
set -euo pipefail
cd "$(dirname "$0")/.."
samples=(minbias hllhc-z hllhc-z-tau ttbar)
events=100000
parts=15
seed=1
if [[ ${1:-} == --training ]]; then
  samples=(training)
  events=30000
  parts=100
  seed=1001
  shift
fi
case ${1:-} in
  --prepare) ;;
  '') command -v condor_submit_dag >/dev/null ;;
  *) echo "Usage: $0 [--training] [--prepare]" >&2; exit 1 ;;
esac
mkdir -p ../data
batch=$(mktemp -d ../data/.condor.XXXXXXXX)
cp generateData.exe *.cards makePlots.cpp condor/{worker,merge}.sh "$batch/"
if [[ ${samples[0]} == training ]]; then
  cp minbias.cards "$batch/training.cards"
fi
cd "$batch"
echo "Batch directory: $PWD"
mkdir logs
cat > generate.sub <<'SUB'
universe = vanilla
executable = worker.sh
arguments = $(sample) $(seed) $(events)
request_cpus = 1
request_memory = 3GB
request_disk = 2GB
requirements = (Arch == "X86_64") && (OpSysMajorVer == 9)
should_transfer_files = YES
when_to_transfer_output = ON_SUCCESS
success_exit_code = 0
transfer_input_files = generateData.exe,$(sample).cards
transfer_output_files = $(sample)-$(seed)
output = logs/$(sample)-$(seed).out
error = logs/$(sample)-$(seed).err
log = logs/condor.log
queue
SUB
cat > merge.sub <<'SUB'
universe = local
executable = merge.sh
arguments = $(sample) $(first) $(parts) $(events)
output = logs/merge-$(sample).out
error = logs/merge-$(sample).err
log = logs/condor.log
queue
SUB
for sample in "${samples[@]}"; do
  first=$seed
  parents=()
  for ((i=0; i<parts; i++)); do
    node=generate_$seed
    parents+=("$node")
    echo "JOB $node generate.sub"
    echo "VARS $node sample=\"$sample\" seed=\"$seed\" events=\"$events\""
    echo "RETRY $node 2"
    ((seed+=1))
  done
  node=merge_$first
  echo "JOB $node merge.sub"
  echo "VARS $node sample=\"$sample\" first=\"$first\" parts=\"$parts\" events=\"$events\""
  echo "PARENT ${parents[*]} CHILD $node"
  echo "CATEGORY $node merge"
done > samples.dag
echo "MAXJOBS merge 1" >> samples.dag
if [[ ${1:-} != --prepare ]]; then
  condor_submit_dag samples.dag
fi
