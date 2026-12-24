#ifndef GEAWIS_TAU_H
#define GEAWIS_TAU_H

#include "geawis.h"

#define NTAUS 9

struct Tau_T {
  pt2_t hwPt;
  glbeta_t hwEta;
  glbphi_t hwPhi;
  ap_int<16> motherid;
  ap_int<3> charge;
  ap_uint<3> nProngs;
  ap_uint<4> nPhotons;
  pt2_t chargedHadronIso;
  pt2_t electronIso;
  pt2_t muonIso;
  pt2_t photonIso;
  pt2_t neutralHadronIso;
  pt2_t totalIso;
  bool valid;
};

void geawis_taus(Particle_T in_particles[NPARTICLES], Tau_T taus[NTAUS]);

#endif
