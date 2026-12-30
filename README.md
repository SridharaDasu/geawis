# L1 TEST PROJECT

<p align="center">
    <img src="plots/structure.png" alt="algo_top firmware flow chart" width="80%">
</p>

## Overview

CMS Level-1 trigger processes data every LHC bunch crossing of 25ns. However, some systems are time multiplexed to provide additional time for processing using multiple cards. The Correlator Layer 1 (CL1) is time multiplexed at 18, much like the track trigger and the HGCAL trigger primitives systems, whereas the Correlator Layer 2 (CL2) operates time-multiplexed at 6.

### Correlator Layer 2 (CL2)

CL2 takes in puppi candidates and produces physics output. Since the CL2 input is coming from CL1, which operates time-multiplexed at 18, there are three TM18 slices processed per board in CL2.


### `algo_top` Architecture

The input to the CL2 are 32 25-Gbps links of barrel and hadron calorimeter data, of which 12 links are active for each TM6 interval. There are six more eGamma puppi candidate links that provide lower threshold objects, which are currently ignored here. The 32 links are organized in this setup as:

```
// TM18_01: B(00, 01, 02, 03, 04, 05), HE(06, 07), HFWD(08, 09), HF(30, 31)
// TM18_07: B(10, 11, 12, 13, 14, 15), HE(16, 17), HFWD(18, 09), HF(30, 31)
// TM18_13: B(20, 21, 22, 23, 24, 25), HE(26, 27), HFWD(28, 29), HF(30, 31)
```

The block `algo_top:processInputLinks` first selects one of above three sets of links in each TM6 interval that it processes. The other five identical cards handle (TM18_02, TM18_08, TM18_14), etc.

Since `algo_top` gets input data every clock-tick of 360 MHz clock, it gets 9 64-bit candidates in one LHC bunch crossing, i.e., 9x6=54 candidates in the TM6 time interval. Total count of objects received aggregated over all 12 active links are 54x12 = 648.

For each TM6 interval, the second part of ``processInputLinks`` keeps the 12 highest-pT candidates from each of the 12 selected links, reducing the list to 12x12 = 144 particles. The selected link group rotates among TM18_01, TM18_07 and TM18_13 on successive 54-cycle intervals. (Note that the ``deregionizer`` implemented by the CL2 team reduced even more to 128 candidates).

The main algorithm playground to process puppi candidates is `geawis`

The goal is to implement a Global Event Analysis (GEA) system that digests these 144 puppi candidates using an ML-based algorithm to create a(some) score(s) to classify the event. The score(s) for each event can be forwarded to the L1 Global Trigger, every bunch crossing, i.e. TM1, which can take a decision on the status of the event.

### Example algorithm: `StatsAlgo`

This block directly receives 144 PUPPI candidates and control token, and produces a Stats object, which contains average, variance, etc. This is just a test block which needs to be replaced with a useful algorithm. For instance, one can use this as a template for swapping in a real ML-based algorithm.

## Development of algorithms

The repository is setup to handle multiple algorithms. Each algorithm must be used separately in the current setup. Which algorithm is used is controlled by the environment variable ALGORITHM.

The available algorithms are presently: STATS, TAU and LGN

STATS algorithm is fully tested, all the way to the hardware testing. However, TAU algorithm is in development. LGN is from Lino, also in test.

For developing your own algorithm create code in files: `firmware/<your-algo-name>.h` and `firmware/<your-algo-name>.cpp`

Do edit `geawis.h`, `tb_algo_top.cpp`, `run_csim.tcl`, `run_cosim.tcl`, `run_csynth.tcl` and clone TAU sections with your algorithm name. All commands should then work with `ALGORITHM=<your-algo-name>` in the instructions given below.

## Usage Instructions

By default, the testbench sends uniformly distributed random values to Vitis. To use simulated events, follow the [CSV generation instructions](generator/README.md). Run the examples below from the repository root. Each sample’s CSV is in `data/<sample>/<sample>.csv`, such as `data/minbias/minbias.csv` or `data/hllhc-z-tau/hllhc-z-tau.csv`.

### 1. Setup `geawis`
The first step is to set up geawis.
```
git clone git@github.com:SridharaDasu/geawis.git
cd geawis
```

### 2. Run csim to verify that the testbench "simulation" works.

In this step we run C simulation using Vitis 2025.2. Compiling requires access to datatypes.h, which is in CMSSW area. If you are working on a machine with /cvmfs it should work fine. Load the local CMS and Vitis environment, then invoke `vitis-run`. `GEAWIS_NEVENTS` sets the number of events; `GEAWIS_INPUT` optionally selects a CSV input file. Leave `GEAWIS_INPUT` unset to use random input.
```
source setup.sh
ALGORITHM=STATS GEAWIS_NEVENTS=1000 vitis-run --mode hls --tcl run_csim.tcl
ALGORITHM=STATS GEAWIS_NEVENTS=1000 GEAWIS_INPUT=data/minbias/minbias.csv vitis-run --mode hls --tcl run_csim.tcl
```

### 3. Unit tests

There are some unit tests setup for checking code, which you can skip. It is best to prepare them as standalone binaries and run. Here is the command for that:

```
source setup.sh
c++ -DALGORITHM=STATS -I"$CMSSW_BASE/src" -std=c++17 -I"$XILINX_HLS/include" \
  -o ut_algo_top_stats.exe ut_algo_top_stats.cpp firmware/topx.cpp firmware/stats.cpp firmware/algo_top.cpp
./ut_algo_top_stats.exe 10000 data/minbias/minbias.csv
```

You can also avoid algo_top interface, i.e., avoid the handling of time multiplexing, and test your algorithm directly, for example:
```
c++ -DALGORITHM=STATS -I"$CMSSW_BASE/src" -std=c++17 -I"$XILINX_HLS/include" \
  -o ut_geawis_stats.exe ut_geawis_stats.cpp firmware/topx.cpp firmware/stats.cpp firmware/algo_top.cpp
./ut_geawis_stats.exe 10000 data/minbias/minbias.csv
```

Similarly, to check the tau output :
```
c++ -DALGORITHM=TAU -I"$CMSSW_BASE/src" -std=c++17 -I"$XILINX_HLS/include" \
  -o ut_algo_top_tau.exe ut_algo_top_tau.cpp firmware/topx.cpp firmware/tau.cpp firmware/algo_top.cpp
./ut_algo_top_tau.exe
```

### 4. Generate test vectors

You can also build the testbench itself using UNIX system compiler to prepare test vectors. Note that this executable also allows faster runs compared to using vitis_run. Therefore, you can use this executable to debug faster than always runing through vitis_run, although vitis_run using tcl scripts are necessary steps to validate CSIM, generate RTL and check with COSIM.

To generate STATS algorithm test vector files:
```
source setup.sh
c++ -DALGORITHM=STATS -I"$CMSSW_BASE/src" -std=c++17 -I"$XILINX_HLS/include" \
  -o tvgen_stats.exe tb_algo_top.cpp firmware/topx.cpp firmware/stats.cpp firmware/algo_top.cpp
./tvgen_stats.exe 100 data/minbias/minbias.csv hwtest/minbias
```

To generate TAU algorithm test vector files:

```
source setup.sh
c++ -DALGORITHM=TAU -I"$CMSSW_BASE/src" -std=c++17 -I"$XILINX_HLS/include" \
  -o tvgen_tau.exe ut_algo_top.cpp firmware/topx.cpp firmware/tau.cpp firmware/algo_top.cpp
./tvgen_tau.exe 100 data/hllhc-z-tau/hllhc-z-tau.csv hwtest/hllhc-z-tau
```

### 5. Generate "RTL"

This generates the firmware RTL, which is to be used with the core framework to produce a bitfile eventually.
```
source setup.sh
ALGORITHM=STATS vitis-run --mode hls --tcl run_csynth.tcl
```

### 6. Check with COSIM

The RTL generated should be checked with Xilix simulation tool before trying out on hardware.
The same environment variables used to configure CSIM also work for RTL co-simulation.
Here is an example:
```
ALGORITHM=STATS GEAWIS_NEVENTS=1000 GEAWIS_INPUT=data/minbias/minbias.csv vitis-run --mode hls --tcl run_cosim.tcl
```

### 7. Generate "bit file"

One needs to setup submodules directory APx core firmware following Ales Svetek's instructions. 

One needs to copy the generated RTL from step 3 to targets/xF13P/rtl/AlgoRTL/.

One can then run

```
source setup.sh
cd targets/xF13P/
make
```
The bitfile generation could take several hours.

## Alternative algorithms

### LGN classifier

This setup can run a trained **logic gate network (LGN)** classifier by using ALGORITHM=LGN.

Model training and compilation (PyTorch -> differentiable logic gate network -> a boolean circuit) happens entirely outside this repo, in [ligerlac/ctl2-lgn](https://github.com/ligerlac/ctl2-lgn). For training, select slots 0–143 from the [combined event CSV](generator/README.md#combined-event-csv) and zero-fill missing slots before passing the 144 PUPPI candidates to the external project. It returns a `circuit.json` (gate-level DAG) + `thresholds.csv` (per-feature thermometer-encoding thresholds) directory, e.g. `lgn_stuff/LogicModelTiny_20261102-180844/`.

Turning that handoff into firmware is a single codegen step:
```
python3 scripts/generate_lgn_firmware.py lgn_stuff/<model_dir>
```
This (re)generates `firmware/lgn.cpp` in full: the thresholds table, the boolean gate network (transcribed straight from `circuit.json`), and `lgn_classify()` tying them together. It's a committed, generated output -- re-run the script and re-commit after retraining. `firmware/lgn.h` is the one hand-written, stable file: just the `lgn_classify()` declaration `algo_top.cpp` calls.

To check the generated circuit is bit-exact with the reference C model the training pipeline emits:
```
source setup.sh
c++ -DALGORITHM=LGN -I"$CMSSW_BASE/src" -std=c++17 -I"$XILINX_HLS/include" -o ut_lgn.exe ut_lgn.cpp lgn_stuff/LogicModelTiny_20261102-180844/circuit.c firmware/lgn.cpp
./ut_lgn.exe
```
Above run should pass if all good.

To exercise the LGN path through the full `algo_top` csim, set `ALGORITHM=LGN`:
```
source setup.sh
GEAWIS_NEVENTS=1000 ALGORITHM=LGN vitis-run --mode hls --tcl run_csim.tcl
```

`ALGORITHM=LGN` can be used with run_cosim.tcl and run_csynth.tcl as well.
