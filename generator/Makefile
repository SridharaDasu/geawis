XX           = c++
CXXFLAGS      = $(OPT2) -g -std=c++17
LD            = c++
LDFLAGS       = $(OPT2)
SOFLAGS       = -dynamiclib -single_module -undefined $(UNDEFOPT)

PYTHIA8=$(shell echo $(ROOT_INCLUDE_PATH) | sed 's/\:/\n/g' | grep pythia8 | uniq | sed 's/include//g')
$(info PYTHIA8 is $(PYTHIA8))
PYINCLUDES = -I$(PYTHIA8)/include
$(info PYINCLUDES is $(PYINCLUDES))
PYLDLIBS = -L$(PYTHIA8)/lib -lpythia8 -lpythia8lhapdf6
$(info PYLDLIBS is $(PYLDLIBS))

# The CMSSW 15.1.2 FastJet build uses FMA in ClusterSequence::_best_strategy.
# Use the same release built for older CPUs when the host lacks FMA.
FASTJET := $(shell echo "$(ROOT_INCLUDE_PATH)" | tr ':' '\n' | sed -n '/\/fastjet\//{s|/include/*$$||;p;q;}')
CMS_FASTJET_DIR := /cvmfs/cms.cern.ch/el9_amd64_gcc12/external/fastjet
ifeq ($(FASTJET),$(CMS_FASTJET_DIR)/3.4.1-71044756ca7b67339b95a884df339811)
ifeq ($(shell grep -m1 -wo fma /proc/cpuinfo),)
FASTJET := $(CMS_FASTJET_DIR)/3.4.1-60250dbc57e73d9c09d81a3bd414eb4f
endif
endif
FASTJETINCLUDES = `$(FASTJET)/bin/fastjet-config --cxxflags`
$(info FASTJETINCLUDES is $(FASTJETINCLUDES))
FASTJETLDLIBS   = `$(FASTJET)/bin/fastjet-config --libs`
$(info FASTJETLDLIBS is $(FASTJETLDLIBS))

ROOTINCLUDES = -I$(ROOTSYS)/include
$(info ROOTINCLUDES is $(ROOTINCLUDES))
# Keep the C++ standard in CXXFLAGS; ROOT's --cflags would override it.
ROOTLDLIBS = $(shell $(ROOTSYS)/bin/root-config --glibs) -lEG
$(info ROOTLDLIBS is $(ROOTLDLIBS))

XILINXINCLUDES=-I$(XILINX_HLS)/include

CMSSWINCLUDES=-I${CMSSW_BASE}/src

INCLUDES = -I. -I../.. $(PYINCLUDES) $(FASTJETINCLUDES) $(ROOTINCLUDES) $(XILINXINCLUDES) $(CMSSWINCLUDES)
LDLIBS = -L. $(PYLDLIBS) $(FASTJETLDLIBS) $(ROOTLDLIBS)

all : generateData.exe
	@echo Built $@

clean :
	rm -rf generateData.exe tb_tau_ancestry.exe tb_fastjet.exe *.a *.o

generateData.exe : generateData.cc libGEAWisData.a TauAncestry.h
	$(LD) $(CXXFLAGS) $(INCLUDES) $(LDFLAGS) $(filter %.cc %.a,$^) $(LDLIBS) -o $@
	@echo Built $@

tb_tau_ancestry.exe : tb_tau_ancestry.cpp libGEAWisData.a TauAncestry.h
	$(LD) $(CXXFLAGS) $(INCLUDES) $(LDFLAGS) $(filter %.cpp %.a,$^) $(LDLIBS) -o $@

.PHONY: test-tau-ancestry
test-tau-ancestry : tb_tau_ancestry.exe
	./tb_tau_ancestry.exe hllhc-z-tau.cards 1000 25

libGEAWisData.a : libGEAWisData.a(EventAnalysis.o) libGEAWisData.a(UltraFastSim.o)
	@echo Built $@

EventAnalysis.cc : EventAnalysis.h ../firmware/geawis.h

UltraFastSim.cc : UltraFastSim.h EventData.h

.cc.a :
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $^
	ar rv $@ $*.o
	rm -f $*.o
	@echo Compiled $@

tb_fastjet.exe : tb_fastjet.cpp libGEAWisData.a
	$(LD) $(CXXFLAGS) $(INCLUDES) $(LDFLAGS) $^ $(LDLIBS) -o $@

.PHONY: test-fastjet
test-fastjet : tb_fastjet.exe
	./tb_fastjet.exe
