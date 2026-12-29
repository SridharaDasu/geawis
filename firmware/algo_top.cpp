// #include <iostream>
#include "algo_top.h"
#include "topx.h"
#include "geawis.h"

void processInputLinks(
  ap_uint<2> link_group,
  ap_uint<64> link_in[N_INPUT_LINKS], 
  Particle_T in_particles[NPARTICLES]
) {
#pragma HLS ARRAY_PARTITION variable=link_in complete dim=0
#pragma HLS ARRAY_PARTITION variable=in_particles complete dim=0
  static ap_uint<6> counter[N_ACTIVE_PUPPI_INPUT_LINKS] = {};
#pragma HLS ARRAY_PARTITION variable=counter complete dim=0
  // Loop over active links to select the input data
  static ap_uint<64> mask = 0x0000000000003FFF;
  static ap_uint<64> selected_input[N_ACTIVE_PUPPI_INPUT_LINKS][N_OUT_CANDIDATES];
#pragma HLS ARRAY_PARTITION variable=selected_input complete dim=0

  // Note that PUPPI links input data in TM18, whereas this CL2 processing is at TM6
  // So, we need to select one of the three link sets for each TM6 intervals

  for(int i = 0; i < N_ACTIVE_PUPPI_INPUT_LINKS; ++i) {
#pragma HLS UNROLL
    ap_uint<6> link_number = TM18_01[i];
    if (link_group == 1) {
      link_number = TM18_07[i];
    }
    else if (link_group == 2) {
      link_number = TM18_13[i];
    }
    ap_uint<64> value = link_in[link_number];
    counter[i] = get_topx(counter[i], value, selected_input[i], mask);
  }

  // Counter is reset to zero in topx on completion of the TM6 interval, so send the selected data out
  
  if (counter[0] == 0) {
    for(int i = 0; i < N_ACTIVE_PUPPI_INPUT_LINKS; ++i) {
#pragma HLS UNROLL
      for (int j = 0; j < N_OUT_CANDIDATES; j++) {
#pragma HLS UNROLL
        ap_uint<64> value = selected_input[i][j];
        unsigned int ip = i * N_OUT_CANDIDATES + j;
        in_particles[ip].hwPt.range() = value.range(13, 0);
        in_particles[ip].hwEta = value.range(23, 14);
        in_particles[ip].hwPhi = value.range(33, 24);
        in_particles[ip].pid.bits = value.range(36, 34);
      }
    }
  }
}

// GCTS delivers one object per TM6 tick, followed by two padding words.
CalObject_T processGCTSInput(ap_uint<64> link_in) {
  CalObject_T calobject;
  calobject.hwPt.range() = link_in.range(13, 0);
  calobject.hwEta = link_in.range(23, 14);
  calobject.hwPhi = link_in.range(33, 24);
  calobject.id.bits = link_in.range(37, 34);
  return calobject;
}

#if ALGORITHM == TAU
void processOutputLinks(Tau_T &tau, ap_uint<64> &link_out) {
#pragma HLS PIPELINE II=1
  ap_uint<64> packed = 0;
  packed.range(13,  0) = tau.hwPt;
  packed.range(23, 14) = tau.hwEta;
  packed.range(33, 24) = tau.hwPhi;
  packed.range(36, 34) = tau.charge;
  packed.range(39, 37) = tau.nProngs;
  packed.range(43, 40) = tau.nPhotons;
  packed.range(56, 44) = tau.totalIso;
  link_out = packed;
}
#elif ALGORITHM == LGN
void processOutputLinks(ap_uint<2> lgn_class, ap_uint<64> &link_out) {
#pragma HLS PIPELINE II=1
  ap_uint<64> packed = 0;
  packed.range(1, 0) = lgn_class;
  link_out = packed;
}
#else
void processOutputLinks(Stats &stats, ap_uint<64> &link_out) {
#pragma HLS PIPELINE II=1
  ap_uint<64> packed = 0;
  packed.range(13, 0) = stats.average.range();
  packed.range(27, 14) = stats.maxval.range();
  packed.range(41, 28) = stats.minval.range();
  packed.range(55, 42) = stats.variance.range();
  packed.range(63, 56) = stats.pileup_effect.range();
  link_out = packed;
}
#endif

void algo_top(ap_uint<64> link_in[N_INPUT_LINKS], ap_uint<64> link_out[N_OUTPUT_LINKS]){
#pragma HLS ARRAY_PARTITION variable=link_in complete dim=0
#pragma HLS ARRAY_PARTITION variable=link_out complete dim=0
#pragma HLS PIPELINE II=1
#pragma HLS INTERFACE ap_ctrl_hs port=return

  Particle_T in_particles[NPARTICLES];
  static CalObject_T in_calobjects[N_INP_CANDIDATES];
  
  static ap_uint<6> clock_tick = 0;
  static ap_uint<2> tm18_counter = 0;

  // Only the first link is used - set others to 0xDEADBEEF
  for (int i = 1; i < N_OUTPUT_LINKS; i++) {
#pragma HLS UNROLL
    link_out[i] = 0xDEADBEEF;
  }

  processInputLinks(tm18_counter, link_in, in_particles);
  in_calobjects[clock_tick] = processGCTSInput(link_in[GCTS_LINK_INDEX]);
  clock_tick++;
#if ALGORITHM == TAU
  static Tau_T taus[NTAUS];
#pragma HLS ARRAY_PARTITION variable=taus complete dim=0
  if (clock_tick == N_INP_CANDIDATES) { // Processes data only when all input candidates are available
    geawis_taus(in_particles, taus);
  }
  if (clock_tick <= NTAUS) { // Return the previous event's results on the first NTAUS ticks.
    processOutputLinks(taus[clock_tick - 1], link_out[0]);
  }
  else {
    link_out[0] = 0;
  }
#elif ALGORITHM == LGN
  if (clock_tick == N_INP_CANDIDATES) { // Processes data only when all input candidates are available and returns results on the first output link
    ap_uint<2> lgn_class;
    lgn_classify(in_particles, lgn_class);
    processOutputLinks(lgn_class, link_out[0]);
  }
  else {
    link_out[0] = 0;
  }
#else
  if (clock_tick == N_INP_CANDIDATES) { // Processes data only when all input candidates are available and returns results on the first output link
    Stats stats;
    geawis_stats(in_particles, in_calobjects, stats);
    processOutputLinks(stats, link_out[0]);
  }
  else {
    link_out[0] = 0;
  }
#endif
  if (clock_tick == N_INP_CANDIDATES) {
    clock_tick = 0;
    if (tm18_counter == 2) {
      tm18_counter = 0;
    }
    else {
      tm18_counter++;
    }
  }
}
