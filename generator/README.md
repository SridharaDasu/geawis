# Pythia8 and UltraFastSim based puppi candidate data generator

## Build the generator

Start at the repository root and stay in `generator/` for the remaining commands.

```bash
source setup.sh
cd generator
make
```

## Generate events and plots

Keep Pythia8 cards in `generator/`. For example, `minbias.cards` and
`hllhc-z.cards` simulate proton-proton collisions at 13.6 TeV.

```bash
./generateData.exe minbias.cards
root -b -l -q 'makePlots.cpp("../data/minbias/minbias.root")'
```

The generator creates `../data/minbias/` automatically and writes one [combined event CSV](#combined-event-csv)
and ROOT histograms there. The plotting
macro creates `plots/` beside the ROOT file and saves one PNG per histogram.

```text
data/minbias/
├── minbias.csv
├── minbias.root
└── plots/
    ├── minbias-PuppiPT.png
    └── ...
```

### Use a new cards file

Save the new file in `generator/` and set `sample` to its name without
`.cards`. For example, to run `my-sample.cards`:

```bash
sample=my-sample
./generateData.exe "${sample}.cards" &&
  root -b -l -q "makePlots.cpp(\"../data/${sample}/${sample}.root\")"
```

The generator creates `data/` if needed. The macro creates the sample’s `plots/` directory.
Reusing a sample name overwrites its CSV, ROOT file, and matching PNGs.
Git ignores `data/`. The example images below are snapshots in the
repository’s top-level `plots/` directory.

If ROOT stalls while processing the macro in the CMS environment, open a fresh shell with standalone ROOT available, change to `generator/`, and rerun the plotting command. Set `sample` again if using the new-card example.

## Regenerate all four samples

After building, run these commands from `generator/`:

```bash
./run_in_background.sh
tail -f ../data/*/*_generateData.log
```

The launcher runs minbias, hllhc-z, hllhc-z-tau and ttbar in parallel.
It generates 1,500,000 events per sample by default. Pass a positive count
to change it, for example `./run_in_background.sh 10000`. In a managed
terminal that stops detached processes, use `./run_in_background.sh --wait`
and keep the terminal open.

Each worker generates fresh files in a temporary directory under its sample,
checks the final HT row and renders the ROOT histograms with
`/usr/bin/root`. After these checks it replaces the sample outputs and
refreshes the four PUPPI README images in the repository’s `plots/` directory.
Check the end of each log for `DONE` or `FAILED`. A failed run leaves its
temporary directory for inspection.

## Run on HTCondor

From the shared checkout on `login06.hep.wisc.edu`, use a current
`generator/generateData.exe` built for the worker CPUs. From `generator/` run

```bash
./condor/submit.sh
condor_q -dag
```

This submits 50 jobs of 30,000 events for each of the four samples.
The launcher snapshots the executable, cards and scripts in a new
`data/.condor.*` directory and prints its path. Each worker uses a distinct
run number (1–200) and transfers its output back to that directory.
DAGMan retries failed generation jobs up to twice.

After all 50 jobs for a sample succeed, the merge checks the returned
files, combines ROOT histograms with `hadd` and renders the plots. It takes
a shared generation lock and **deletes the old sample CSV and its legacy
calorimeter companion before writing the merged CSV** to limit peak disk use.
During this interval the sample CSV is unavailable. The merge renumbers
events in seed order and checks slot ordering, IDs and all four sums.

After publication it removes the per-job CSVs, ROOT files and their folders.
The DAG and logs remain. If merging fails before publication, the parts
remain available to retry. The merge also updates the README snapshots,
including the ttbar calorimeter plots. Avoid running the local launcher
during a Condor batch.

Use `./condor/submit.sh --prepare` to create the batch without submitting.
From the printed directory, run `condor_submit_dag samples.dag` to submit.
Check `samples.dag.dagman.out` and `logs/merge-*.out` for progress.

### Minbias training sample

Run `./condor/submit.sh --training` from `generator/` to generate 3,000,000
minbias events in 100 jobs of 30,000 events each. The batch copies
`minbias.cards` as `training.cards` and uses seeds 1001–1100, separate from
the standard batch’s seeds 1–200. Repeating the command reuses these seeds.

The merge writes `training.csv`, `training.root` and
`plots/` under `data/training/`. The original minbias files and the README
snapshots stay separate.

## Combined event CSV

Each `<sample>.csv` contains one header and 4 to 196 rows per event.
The header is `iEvent, iObject, pt, eta, phi, id`. Events start at 1.
Within an event, `iObject` increases and retains the original slot even
when preceding candidates are absent. The high bit of the four-bit ID
distinguishes calorimeter objects from PUPPI particles.

| Object slots | Collection | ID |
| --- | --- | --- |
| 0–143 | PUPPI | 0–7 |
| 144–155 | EG | 8 |
| 156–167 | Isolated EG | 9 |
| 168–179 | Jet | 11 |
| 180–191 | Tau | 10 |
| 192 | MET | 12 |
| 193 | MHT | 13 |
| 194 | ET | 14 |
| 195 | HT | 15 |

The generator skips candidates with zero quantized pT. It always writes
all four sums, even when zero, so HT ends every event. ID 0 is a valid
neutral hadron. Each calorimeter collection holds up to 12 candidates
in descending pT order.

To reconstruct an event, clear all 144 particle slots and 54 GCTS words.
Place PUPPI particles at `iObject` and GCTS words at `iObject - 144`.
The final two GCTS ticks remain zero. See [the shared reader](../event_csv.h).
Readers of the former two-file format must switch to the combined schema.

The 14-bit unsigned pT field uses GeV in 0.25 GeV steps. Eta and phi are
signed 12-bit and 11-bit hardware coordinates. All sums use zero eta.
Scalar ET and HT also use zero phi.

The ROOT file includes PT, Eta and Phi histograms for EG, IsoEG, Jet and
Tau, plus PT and Phi for each sum. They use the quantized values in the
CSV.

## FastJet reconstruction

UltraFastSim clusters reconstructed photons, electrons and hadrons with
anti-kT (R = 0.5). It keeps jets with transverse momentum of at least
15 GeV in descending order for the HT and MHT calculations. The particle
CSV format is unchanged.

Run `make test-fastjet` from `generator/` to check clustering, jet ordering,
energy sums and the reset between events.

On CPUs without fused multiply-add (FMA), the default FastJet library
from CMSSW 15.1.2 can abort with an illegal instruction. The Makefile
selects a compatible FastJet 3.4.1 build from CVMFS on these hosts.
Rebuild on the machine where you will run the generator. To specify a
local installation, use `make -B FASTJET=/path/to/fastjet` with the
directory containing `bin/fastjet-config`.

## Tau ancestry checks

After generating the hard event, `TauAncestry.h` collects all descendants of
every tau, including intermediate tau copies and subsequent hadron decays,
before repurposing `mother2`. The stored value is the ancestor's signed PDG
ID (`15` or `-15`); all other particles get zero. Pileup particles are appended
with both parent indices cleared because those indices refer to a different
event. Pileup tau decays are intentionally not tagged as hard-process taus.
Pythia mother-history queries must precede this conversion.

`UltraFastSim` preserves the tag through smearing and sorting for the
generator's ancestry test. The combined CSV omits ancestry and relative
isolation fields.

To check the entire path against the original, unmodified Pythia mother graph:

```
source ../setup.sh
make test-tau-ancestry OPT2=-O2
```

The test checks tau-copy and multigeneration decay fixtures, a background
mother at event index 15, signed-tag conversion, pileup, smearing, sorting,
and the visible-tau four-vector sum. It reports tag coverage before detector
cuts, after pT > 1 GeV and |eta| < 5, and after keeping the 144 leading particles.
For a shorter run or no pileup, build `tb_tau_ancestry.exe` and run, for example,
`./tb_tau_ancestry.exe hllhc-z-tau.cards 100 0` (arguments: cards, events, mean pileup).
The test does not overwrite generated CSV or ROOT files.

Both `hllhc-z*.cards` files set `PhaseSpace:mHatMin = 50 GeV`, requiring a
generated dilepton mass above 50 GeV. Older samples used the 4 GeV default
and contain many soft taus; regenerate them to apply the new cut. Two
generated taus per event still does not imply two visible tau clusters above
10 GeV, even with complete ancestry tagging.

You can use minbias data to learn about the backgrounds. Hopefully, the
anomaly detection algorithm can be used to distinguish the backgrounds from
any type of signal.

## PUPPI histograms

Each column shows the latest published sample. Rows show pT, eta, phi and particle ID.

| ttbar | hllhc-z | hllhc-z-tau | minbias |
| --- | --- | --- | --- |
| ![ttbar PuppiPT](../plots/ttbar-PuppiPT.png) | ![hllhc-z PuppiPT](../plots/hllhc-z-PuppiPT.png) | ![hllhc-z-tau PuppiPT](../plots/hllhc-z-tau-PuppiPT.png) | ![minbias PuppiPT](../plots/minbias-PuppiPT.png) |
| ![ttbar PuppiEta](../plots/ttbar-PuppiEta.png) | ![hllhc-z PuppiEta](../plots/hllhc-z-PuppiEta.png) | ![hllhc-z-tau PuppiEta](../plots/hllhc-z-tau-PuppiEta.png) | ![minbias PuppiEta](../plots/minbias-PuppiEta.png) |
| ![ttbar PuppiPhi](../plots/ttbar-PuppiPhi.png) | ![hllhc-z PuppiPhi](../plots/hllhc-z-PuppiPhi.png) | ![hllhc-z-tau PuppiPhi](../plots/hllhc-z-tau-PuppiPhi.png) | ![minbias PuppiPhi](../plots/minbias-PuppiPhi.png) |
| ![ttbar PuppiPID](../plots/ttbar-PuppiPID.png) | ![hllhc-z PuppiPID](../plots/hllhc-z-PuppiPID.png) | ![hllhc-z-tau PuppiPID](../plots/hllhc-z-tau-PuppiPID.png) | ![minbias PuppiPID](../plots/minbias-PuppiPID.png) |

## Calorimeter histograms for ttbar

The η and φ axes use integer hardware coordinates. Select a plot to open the full-size PNG.

### Calorimeter objects

| Collection | pT (GeV) | η | φ |
| :--- | :---: | :---: | :---: |
| **EG** | [![ttbar EG pT](../plots/ttbar-EGPT.png)](../plots/ttbar-EGPT.png) | [![ttbar EG η](../plots/ttbar-EGEta.png)](../plots/ttbar-EGEta.png) | [![ttbar EG φ](../plots/ttbar-EGPhi.png)](../plots/ttbar-EGPhi.png) |
| **Isolated EG** | [![ttbar Isolated EG pT](../plots/ttbar-IsoEGPT.png)](../plots/ttbar-IsoEGPT.png) | [![ttbar Isolated EG η](../plots/ttbar-IsoEGEta.png)](../plots/ttbar-IsoEGEta.png) | [![ttbar Isolated EG φ](../plots/ttbar-IsoEGPhi.png)](../plots/ttbar-IsoEGPhi.png) |
| **Jet** | [![ttbar Jet pT](../plots/ttbar-JetPT.png)](../plots/ttbar-JetPT.png) | [![ttbar Jet η](../plots/ttbar-JetEta.png)](../plots/ttbar-JetEta.png) | [![ttbar Jet φ](../plots/ttbar-JetPhi.png)](../plots/ttbar-JetPhi.png) |
| **Tau** | [![ttbar Tau pT](../plots/ttbar-TauPT.png)](../plots/ttbar-TauPT.png) | [![ttbar Tau η](../plots/ttbar-TauEta.png)](../plots/ttbar-TauEta.png) | [![ttbar Tau φ](../plots/ttbar-TauPhi.png)](../plots/ttbar-TauPhi.png) |

### Missing transverse energy and momentum

| Sum | Magnitude (GeV) | φ |
| :--- | :---: | :---: |
| **MET** | [![ttbar MET magnitude](../plots/ttbar-METPT.png)](../plots/ttbar-METPT.png) | [![ttbar MET φ](../plots/ttbar-METPhi.png)](../plots/ttbar-METPhi.png) |
| **MHT** | [![ttbar MHT magnitude](../plots/ttbar-MHTPT.png)](../plots/ttbar-MHTPT.png) | [![ttbar MHT φ](../plots/ttbar-MHTPhi.png)](../plots/ttbar-MHTPhi.png) |

### Scalar sums

| ET (GeV) | HT (GeV) |
| :---: | :---: |
| [![ttbar ET](../plots/ttbar-ETPT.png)](../plots/ttbar-ETPT.png) | [![ttbar HT](../plots/ttbar-HTPT.png)](../plots/ttbar-HTPT.png) |
