#ifndef GEAWIS_STATS_H
#define GEAWIS_STATS_H

#include "geawis.h"

struct Stats{
  pt2_t sum;
  pt_t average;
  pt_t maxval;
  pt_t minval;
  pt_t range;
  pt_t variance; 
  pt_t unclustered;
  glbphi_t met_mht_dphi;
  ap_uint<4> neg;
  ap_uint<4> nisoeg;
  ap_uint<4> njet;
  ap_uint<4> ntau;
  ap_uint<8> pileup_effect;
};

void geawis_stats(Particle_T in_particles[NPARTICLES], CalObject_T in_calobjects[N_INP_CANDIDATES], Stats &stats);

#endif
