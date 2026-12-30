if { [ info exists env(CMSSW_BASE) ] } { 
    set CMSSW_BASE $env(CMSSW_BASE) 
} else { 
    set CMSSW_BASE /cvmfs/cms.cern.ch/el9_amd64_gcc12/cms/cmssw/CMSSW_15_1_2 
}
if { [ info exists env(ALGORITHM) ] } {
    set ALGORITHM $env(ALGORITHM)
} else {
    set ALGORITHM STATS
}

set cflags "-std=c++17 -I${CMSSW_BASE}/src -DALGORITHM=${ALGORITHM}"

# open the project
open_project -reset algo_top_${ALGORITHM}_csynth
set_top algo_top
add_files firmware/algo_top.cpp -cflags "${cflags}"
add_files firmware/topx.cpp -cflags "${cflags}"

if {$ALGORITHM eq "TAU"} {
    add_files firmware/tau.cpp -cflags "${cflags}"
} elseif {$ALGORITHM eq "LGN"} {
    add_files firmware/lgn.cpp -cflags "${cflags}"
} else {
    add_files firmware/stats.cpp -cflags "${cflags}"
}

# reset the solution
open_solution -reset "solution"
##   VCU118 dev kit (VU9P)
set_part {xcvu13p-flga2577-2-e}
create_clock -period 2.778 -name default

# make ap_rst also reset static/initialized state (the frame counters)
config_rtl -reset state

# synthethize the algorithm
csynth_design

exit
