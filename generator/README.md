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

The generator creates `../data/minbias/` automatically and writes the CSV
(144 PUPPI candidates per event) and ROOT histograms there. The plotting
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

## Tau ancestry checks

After generating the hard event, `TauAncestry.h` collects all descendants of
every tau, including intermediate tau copies and subsequent hadron decays,
before repurposing `mother2`. The stored value is the ancestor's signed PDG
ID (`15` or `-15`); all other particles get zero. Pileup particles are appended
with both parent indices cleared because those indices refer to a different
event. Pileup tau decays are intentionally not tagged as hard-process taus.
Pythia mother-history queries must precede this conversion.

`UltraFastSim` copies the tag into ROOT's second-mother field, preserves it
through smearing and sorting, and `EventAnalysis` writes it to CSV `motherid`.
The tag identifies an ancestor species/sign, not a unique generated tau when
an event contains additional tau pairs. Existing CSVs retain the old mixed
encoding: even `motherid = 15` can be a background mother index. Regenerate
them before using these tags as truth labels or quoting recovery efficiencies.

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

Histograms from ../data/ttbar/ttbar.root, ../data/hllhc-z/hllhc-z.root and ../data/minbias/minbias.root:

<p align="center">
    <img src="../plots/ttbar-PuppiPT.png" width="30%">
    <img src="../plots/hllhc-z-PuppiPT.png" width="30%">
    <img src="../plots/minbias-PuppiPT.png" width="30%">
</p>
<p align="center">
    <img src="../plots/ttbar-PuppiEta.png" width="30%">
    <img src="../plots/hllhc-z-PuppiEta.png" width="30%">
    <img src="../plots/minbias-PuppiEta.png" width="30%">
</p>
<p align="center">
    <img src="../plots/ttbar-PuppiPhi.png" width="30%">
    <img src="../plots/hllhc-z-PuppiPhi.png" width="30%">
    <img src="../plots/minbias-PuppiPhi.png" width="30%">
</p>
<p align="center">
    <img src="../plots/ttbar-PuppiPID.png" width="30%">
    <img src="../plots/hllhc-z-PuppiPID.png" width="30%">
    <img src="../plots/minbias-PuppiPID.png" width="30%">
</p>
