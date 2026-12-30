#ifndef GEAWIS_H
#define GEAWIS_H

#include "DataFormats/L1TParticleFlow/interface/datatypes.h"
using namespace l1ct;

#include "ap_int.h"
#include "ap_fixed.h"
typedef ap_ufixed<34, 32, AP_TRN, AP_SAT> pt4_t;

#include <hls_math.h>

#include "algo_top.h"
#include "topx.h"

#define NPARTICLES (N_ACTIVE_PUPPI_INPUT_LINKS * N_OUT_CANDIDATES)

class Particle_T {
public:
  pt_t hwPt;
  glbeta_t hwEta;
  glbphi_t hwPhi;
  ParticleID pid;
};

#define NEG 12
#define NISOEG 12
#define NJETS 12
#define NCALTAUS 12
#define NSUMS 4
#define NCALOBJECTS (NEG + NISOEG + NJETS + NCALTAUS + NSUMS)

struct CalObjectID {
  ap_uint<4> bits;
  enum PID {
    NONE = 8,
    EG_OBJECT = 8,
    ISOEG_OBJECT = 9,
    TAU_OBJECT = 10,
    JET_OBJECT = 11,
    MET_OBJECT = 12,
    MHT_OBJECT = 13,
    ET_OBJECT = 14,
    HT_OBJECT = 15
  };
  CalObjectID(PID val = NONE) : bits(val) {}
  CalObjectID &operator=(PID val) {
    bits = val;
    return *this;
  }
};

class CalObject_T {
public:
  pt_t hwPt;
  glbeta_t hwEta;
  glbphi_t hwPhi;
  CalObjectID id;
};

#define STATS 1
#define TAU 2
#define LGN 3
#define VAE 4

#if ALGORITHM == TAU
#include "tau.h"
#elif ALGORITHM == LGN
#include "lgn.h"
#else // ALGORITHM == STATS is the default
#include "stats.h"
#endif

#endif
