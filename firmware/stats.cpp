#include "geawis.h"
#include "stats.h"
#include <hls_math.h>
#include <cassert>

#ifndef __SYNTHESIS__
#include <cstdio>
#endif

void geawis_stats(Particle_T in_particles[NPARTICLES], CalObject_T in_calobjects[N_INP_CANDIDATES], Stats &stats) {
  
  #pragma HLS pipeline II=54

  #pragma HLS ARRAY_PARTITION variable=in_particles complete
  #pragma HLS ARRAY_PARTITION variable=in_calobjects complete

  #pragma HLS aggregate variable=in_particles compact=bit
  #pragma HLS aggregate variable=in_calobjects compact=bit
  #pragma HLS aggregate variable=stats compact=bit

  #pragma HLS interface ap_none port=in_particles
  #pragma HLS interface ap_none port=in_calobjects
  #pragma HLS interface ap_none port=stats

  Proj_LOOP1:
  stats.maxval = 0;
  stats.minval = 0x3FFF;
  for(int i=0; i<NPARTICLES; ++i) {
    #pragma HLS unroll
    if (in_particles[i].hwPt > stats.maxval) stats.maxval = in_particles[i].hwPt;
    if (in_particles[i].hwPt < stats.minval) stats.minval = in_particles[i].hwPt;
  }
  Proj_LOOP2:
  stats.sum = 0;
  for(int i=0; i<NPARTICLES; ++i) {
    #pragma HLS unroll
    stats.sum += in_particles[i].hwPt;
  }
  Proj_LOOP3:
  // Preserve pt4_t's two fractional bits and factor 144 into 16 * 9.
  ap_uint<34> sumsq_raw = 0;
  for(int i=0; i<NPARTICLES; ++i) {
    #pragma HLS unroll
    ap_uint<14> pt_raw = in_particles[i].hwPt.range();
    ap_uint<28> pt_square_raw = pt_raw * pt_raw;
    sumsq_raw += pt_square_raw >> 2;
  }
  stats.average = stats.sum / NPARTICLES;
  pt2_t avesq = stats.average * stats.average;
  ap_uint<30> sumsq_div_16 = sumsq_raw >> 4;
  ap_uint<30> meansq_raw = sumsq_div_16 / 9;
  pt4_t meansq = 0;
  meansq.range() = meansq_raw;
  stats.variance = meansq - avesq;
  stats.range = stats.maxval - stats.minval;

  Proj_LOOP4:
  stats.neg = 0;
  stats.nisoeg = 0;
  stats.ntau = 0;
  stats.njet = 0;
  glbphi_t METPhi = 0, MHTPhi = 0;
  pt_t ET = 0, HT = 0;
  for(int i = 0; i < NCALOBJECTS; ++i) {
    #pragma HLS unroll
    // Empty GCTS slots are zero words, which share the EG object ID.
    if (in_calobjects[i].id.bits == CalObjectID::EG_OBJECT && in_calobjects[i].hwPt == 0) continue;
    if (in_calobjects[i].id.bits == CalObjectID::EG_OBJECT) {
      stats.neg++;
    }
    else if (in_calobjects[i].id.bits == CalObjectID::ISOEG_OBJECT) {
      stats.nisoeg++;
    }
    else if (in_calobjects[i].id.bits == CalObjectID::TAU_OBJECT) {
      stats.ntau++;
    }
    else if (in_calobjects[i].id.bits == CalObjectID::JET_OBJECT) {
      stats.njet++;
    }
    else if (in_calobjects[i].id.bits == CalObjectID::MET_OBJECT) {
      METPhi = in_calobjects[i].hwPhi;
    }
    else if (in_calobjects[i].id.bits == CalObjectID::MHT_OBJECT) {
      MHTPhi = in_calobjects[i].hwPhi;
    }
    else if (in_calobjects[i].id.bits == CalObjectID::ET_OBJECT) {
      ET = in_calobjects[i].hwPt;
    }
    else if (in_calobjects[i].id.bits == CalObjectID::HT_OBJECT) {
      HT = in_calobjects[i].hwPt;
    }
    else {
    }
  }
  if (METPhi > MHTPhi) {
    stats.met_mht_dphi = METPhi - MHTPhi;
  } else {
    stats.met_mht_dphi = MHTPhi - METPhi;
  }
  if (ET > HT) {
    stats.unclustered = ET - HT;
  } else {
    stats.unclustered = HT - ET;
  }
  stats.pileup_effect = 0;
  if (stats.neg > 4) {
    stats.pileup_effect += stats.neg;
  }
  if (stats.nisoeg > 4) {
    stats.pileup_effect += stats.nisoeg;
  }
  if (stats.njet > 4) {
    stats.pileup_effect += stats.njet;
  }
  if (stats.ntau > 4) {
    stats.pileup_effect += stats.ntau;
  }
  if (stats.unclustered / 16 > stats.sum) {
    stats.pileup_effect += 64;
  }
  else if (stats.unclustered / 8 > stats.sum) {
    stats.pileup_effect += 32;
  }
  else if (stats.unclustered / 4 > stats.sum) {
    stats.pileup_effect += 16;
  }
  else if (stats.unclustered / 2 > stats.sum) {
    stats.pileup_effect += 8;
  }
  else if (stats.unclustered > stats.sum) {
    stats.pileup_effect += 4;
  }
  if (stats.met_mht_dphi > 1.0) {
    stats.pileup_effect += 4;
  }
  if (stats.met_mht_dphi > 2.0) {
    stats.pileup_effect += 8;
  }
  return;

}
