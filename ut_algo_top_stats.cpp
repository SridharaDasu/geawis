#include <iostream>

#include "firmware/geawis.h"
#include "firmware/algo_top.h"

int main() {
  const ap_uint<6>* groups[] = {TM18_01, TM18_07, TM18_13};
  ap_uint<64> link_in[N_INPUT_LINKS] = {};
  ap_uint<64> link_out[N_OUTPUT_LINKS] = {};

  for (int event = 0; event < 5; ++event) {
    const unsigned int expected = event == 3 ? 0 : event == 4 ? 40 : 41 + 16 * event;
    for (int tick = 0; tick < N_INP_CANDIDATES; ++tick) {
      for (int i = 0; i < N_INPUT_LINKS; ++i) link_in[i] = 0;
      for (int i = 0; i < N_ACTIVE_PUPPI_INPUT_LINKS; ++i) {
        const unsigned int value = event == 4 ? (tick % 2 == 0 ? 32 : 48) : expected;
        link_in[groups[event % 3][i]] = tick < N_OUT_CANDIDATES ? value : 0;
      }

      if (event == 4 && tick < NCALOBJECTS) {
        if (tick < NCALOBJECTS - NSUMS) link_in[GCTS_LINK_INDEX].range(13, 0) = 4;
        const CalObjectID::PID ids[] = {CalObjectID::EG_OBJECT, CalObjectID::ISOEG_OBJECT,
                                        CalObjectID::JET_OBJECT, CalObjectID::TAU_OBJECT};
        link_in[GCTS_LINK_INDEX].range(37, 34) = tick < NCALOBJECTS - NSUMS
            ? ids[tick % 4] : CalObjectID::MET_OBJECT + tick - (NCALOBJECTS - NSUMS);
      }
      algo_top(link_in, link_out);
      if (tick != N_INP_CANDIDATES - 1) {
        if (link_out[0] != 0) {
          std::cerr << "Unexpected output at event " << event
                    << ", tick " << tick << std::endl;
          return 1;
        }
      } else if (link_out[0].range(13, 0) != expected ||
                 link_out[0].range(27, 14) != (event == 4 ? 48 : expected) ||
                 link_out[0].range(41, 28) != (event == 4 ? 32 : expected) ||
                 link_out[0].range(55, 42) != (event == 4 ? 16 : 0)) {
        std::cerr << "Incorrect statistics at event " << event
                  << ": " << link_out[0].to_string(16) << std::endl;
        return 1;
      } else {
        const ap_uint<8> pileup_effect = link_out[0].range(63, 56);
        std::cout << "Event " << event << "; pileup_effect = " << pileup_effect << std::endl;
        if (pileup_effect != (event == 4 ? NCALOBJECTS - NSUMS : 0)) {
          std::cerr << "Incorrect pileup_effect at event " << event << std::endl;
          return 1;
        }
        pt_t average = 0;
        average.range() = link_out[0].range(13, 0);
        if (average != static_cast<double>(expected) / 4) {
          std::cerr << "Incorrect decoded average at event " << event << std::endl;
          return 1;
        }
      }
    }
  }
  std::cout << "Statistics timing and link rotation passed." << std::endl;
  return 0;
}
