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

#define NPARTICLES (N_ACTIVE_INPUT_LINKS * N_OUT_CANDIDATES)

class Particle_T {
public:
  pt_t hwPt;
  glbeta_t hwEta;
  glbphi_t hwPhi;
  ParticleID pid;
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
