## Tau Finder Testing Code

Run these commands from the repository root.

To measure efficiency on the Z → ττ sample, build and run the testbench.
```
source ./setup.sh
c++ -I"$XILINX_HLS/include" -I"$CMSSW_BASE/src" -I. -DALGORITHM=TAU -std=c++17 tau/tb_geawis_taus_external.cpp firmware/tau.cpp -o tb_geawis_taus_external
./tb_geawis_taus_external data/hllhc-z-tau/hllhc-z-tau.csv
```
The testbench reads the [combined CSV](../generator/README.md#combined-event-csv),
zero-fills missing PUPPI slots and reports reconstructed taus per event.

### Efficiency relative to calorimeter taus

Only `hllhc-z-tau.csv` gets an efficiency summary. Other inputs still produce
reconstructed tau rows and counts. The efficiency uses all stored calorimeter taus (ID 10, slots 180–191)
as the denominator, including those in events without a reconstructed tau.
The numerator counts unique matches to valid firmware taus with pT > 10 GeV.
The testbench computes the maximum number of one-to-one matches per event
within ΔR < 0.20, using the full CSV coordinates and wrapping φ at ±π.
It repeats the matching with relative isolation < 10% on reconstructed taus.
Both efficiencies use the same denominator. Files without references show N/A.

This measures agreement with the simulated calorimeter selection, which
requires pT > 15 GeV and isolation energy below 5% of tau energy before
quantization. For generator ancestry checks, see the
[generator test](../generator/README.md#tau-ancestry-checks).

The tau finder tests signal-cone radii 0.20, 0.15, and 0.10 around each
charged seed and keeps the widest valid one- or three-prong hypothesis with
unit charge. This collects wider decays while recovering compact cores when
extra tracks invalidate a larger cone. Overlapping hypotheses compete by
reconstructed pT so a signal constituent cannot appear in two output taus.
Particles outside the selected core contribute to the R=0.4 isolation cone;
the finder applies no isolation cut. The function interface is unchanged.

To make the tau histograms and eta-phi plots from its captured output, use the Python script with gnuplot:
```
source ./setup.sh
./tb_geawis_taus_external data/hllhc-z-tau/hllhc-z-tau.csv > tau_run.log
python3 tau/plot_tau_output.py tau_run.log
```
The script writes two SVG dashboards per CSV (all printed taus and those with relative isolation below 10%), each with an eta-phi scatter plot, plus histogram data files and the generated gnuplot script in `tau_plots/` by default. The testbench prints taus with pT above 10 and reports relative isolation as cone energy divided by reconstructed tau pT. For another simulation dataset, pass its CSV file(s) to the testbench, capture the output to a log, then pass that log to the Python script. Choose a different plot destination with `--output-dir`.
