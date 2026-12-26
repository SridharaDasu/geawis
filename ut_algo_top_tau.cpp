#include <iostream>

#include "firmware/geawis.h"
#include "firmware/algo_top.h"

void processOutputLinks(Tau_T &tau, ap_uint<64> &link_out);

int main() {
  ap_uint<64> link_in[N_INPUT_LINKS] = {};
  ap_uint<64> link_out[N_OUTPUT_LINKS] = {};
  Particle_T particles[NPARTICLES] = {};
  Tau_T taus[NTAUS];
  ap_uint<64> expected[NTAUS];

  for (int i = 0; i < NTAUS; ++i) {
    const int tick = NTAUS - 1 - i;
    particles[i].hwPt.range() = 80 + 4 * tick;
    particles[i].hwEta = -400 + 100 * tick;
    particles[i].pid.bits = ParticleID::HADPLUS;
  }
  geawis_taus(particles, taus);
  for (int i = 0; i < NTAUS; ++i) {
    processOutputLinks(taus[i], expected[i]);
    if (!taus[i].valid || expected[i] == 0 ||
        (i > 0 && expected[i] == expected[i - 1])) {
      std::cerr << "Invalid reference tau " << i << std::endl;
      return 1;
    }
  }

  for (int event = 0; event < 3; ++event) {
    for (int tick = 0; tick < N_INP_CANDIDATES; ++tick) {
      for (int i = 0; i < N_INPUT_LINKS; ++i) link_in[i] = 0;
      if (event == 0 && tick < NTAUS) {
        ap_int<10> eta = -400 + 100 * tick;
        link_in[TM18_01[0]].range(13, 0) = 80 + 4 * tick;
        link_in[TM18_01[0]].range(23, 14) = eta;
        link_in[TM18_01[0]].range(36, 34) = ParticleID::HADPLUS;
      }

      algo_top(link_in, link_out);
      const ap_uint<64> reference =
          event == 1 && tick < NTAUS ? expected[tick] : ap_uint<64>(0);
      if (link_out[0] != reference) {
        std::cerr << "Incorrect tau output at event " << event
                  << ", tick " << tick << ": got " << link_out[0].to_string(16)
                  << ", expected " << reference.to_string(16) << std::endl;
        return 1;
      }
    }
  }
  std::cout << "Tau output timing passed." << std::endl;
  return 0;
}
