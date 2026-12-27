#include <iostream>
#include <fstream>
#include <cassert>
#include <random>
#include <cmath>
#include <iomanip>
#include <cstdlib>
#include <string>

#include "firmware/geawis.h"
#include "firmware/topx.h"
#include "firmware/algo_top.h"

void writeTestVectors(const ap_uint<64> link_in[N_INPUT_LINKS],
                      const ap_uint<64> link_out[N_OUTPUT_LINKS],
                      const char* fileName) {
  static std::ofstream inputLinks(std::string(fileName) + ".inp");
  static std::ofstream outputLinks(std::string(fileName) + ".out");
  static unsigned long long wordCount = 0;
  if (!inputLinks.is_open() || !outputLinks.is_open()) {
    throw std::ios_base::failure("Failed to open input_links.txt or output_links.txt");
  }

  auto writeLinks = [](std::ostream& out, const ap_uint<64>* links,
                       int nLinks, unsigned long long count) {
    if (count == 0) {
      out << "#\n#WordCnt";
      for (int i = 0; i < nLinks; ++i) {
        out << "            LINK_" << std::setfill('0') << std::setw(2) << i
            << std::setfill(' ') << "   ";
      }
      out << "\n#BeginData\n";
    }
    out << "0x" << std::hex << std::uppercase << std::setfill('0')
        << std::setw(4) << count;
    for (int i = 0; i < nLinks; ++i) {
      out << "    0x" << std::setw(16) << links[i].to_uint64();
    }
    out << std::dec << std::nouppercase << std::setfill(' ') << '\n';
  };

  writeLinks(inputLinks, link_in, N_INPUT_LINKS, wordCount);
  writeLinks(outputLinks, link_out, N_OUTPUT_LINKS, wordCount);
  ++wordCount;
}

void getDataFromFile(const char* fileName, int event, int counter, ap_uint<64> link_in[N_INPUT_LINKS]) {
  static std::ifstream difs;
  static bool first = true;
  if (first) {
    difs.open(fileName);
    if (!difs.is_open()) {
      std::cerr << "Failed to open " << fileName << std::endl;
      exit(1);
    }
    std::string dummy;
    std::getline(difs, dummy);
    first = false;
  }
  static ap_uint<64> full_link_data[N_ACTIVE_INPUT_LINKS][N_INP_CANDIDATES];
  static const ap_uint<6> *link_numbers = TM18_01;
  if(counter == 0) {
    int link_counts[N_ACTIVE_INPUT_LINKS];
    for(int i = 0; i < N_ACTIVE_INPUT_LINKS; i++) {
      link_counts[i] = 0;
    }
    for(unsigned int i = 0; i < N_ACTIVE_INPUT_LINKS * N_INP_CANDIDATES; i++) {
      uint16_t ievent, iparticle, reliso, pid;
      int16_t motherid;
      float pt;
      int ieta, iphi;
      char comma;
      difs
        >> ievent >> comma
        >> iparticle >> comma
        >> pt >> comma
        >> ieta >> comma
        >> iphi >> comma
        >> pid >> comma
        >> reliso >> comma
        >> motherid;
      pt_t hwPt = pt;
      glbeta_t hwEta = ieta;
      glbphi_t hwPhi = iphi;
      // Find the link id based on hwEta
      float eta = Scales::floatEta(hwEta);
      int iActive = 0;
      if (eta < -3.0) {
        iActive = 10;
      }
      else if(eta < -2.5) {
        iActive = 8;
      }
      else if(eta < -1.5) {
        iActive = 6;
      }
      else if(eta < -1.0) {
        iActive = 0;
      }
      else if(eta < -0.5) {
        iActive = 1;
      }
      else if(eta < 0.0) {
        iActive = 2;
      }
      else if(eta < 0.5) {
        iActive = 3;
      }
      else if(eta < 1.0) {
        iActive = 4;
      }
      else if(eta < 1.5) {
        iActive = 5;
      }
      else if(eta < 2.5) {
        iActive = 7;
      }
      else if(eta < 3.0) {
        iActive = 9;
      }
      else if (eta >= 3.0 ) {
        iActive = 11;
      }
      ap_int<64> coded_value = 0;
      coded_value.range(13, 0) = hwPt.range();
      coded_value.range(23, 14) = hwEta;
      coded_value.range(33, 24) = hwPhi;
      coded_value.range(36, 34) = pid;
      full_link_data[iActive][link_counts[iActive]] = coded_value;
      if(link_counts[iActive] < (N_INP_CANDIDATES - 1)) link_counts[iActive]++;
    }
  }
  for (int i = 0; i < N_INPUT_LINKS; i++) {
    link_in[i] = 0;
  }
  for (int i = 0; i < N_ACTIVE_INPUT_LINKS; i++) {
    link_in[link_numbers[i]] = full_link_data[i][counter];
  }
  if (counter == N_INP_CANDIDATES - 1) {
    if(link_numbers == TM18_01) {
      link_numbers = TM18_07;
    }
    else if(link_numbers == TM18_07) {
      link_numbers = TM18_13;
    }
    else if(link_numbers == TM18_13) {
      link_numbers = TM18_01;
    }
  }
  return;
}

int main(int argc, char** argv) {
  try {
    // Get nevents from argument
    const int MAX_BUFFERED_EVENTS = 18;
    int nevents = MAX_BUFFERED_EVENTS;
    if (argc >= 2) {
      nevents = atoi(argv[1]);
    }
    const char* use_lgn_env = getenv("GEAWIS_USE_LGN");
    ap_uint<1> use_lgn = (use_lgn_env != nullptr && std::string(use_lgn_env) == "1") ? 1 : 0;
    bool fileInput = false;
    char *fileName;
    std::ifstream difs;
    if (argc >= 3) {
      fileInput = true;
      fileName = argv[2];
    }
    bool tvFiles = false;
    char *tvName;
    if (argc == 4) {
      tvFiles = true;
      tvName = argv[3];
    }
    // Setup random number generator
    static std::random_device rd;
    static std::mt19937 gen(rd());
    // Select uniformly distributed generators for the relevant ranges
    // 1. Define your desired target mean and standard deviation for the final output
    double target_mean = 100.0;
    double target_sd = 10.0;
    // 2. Convert target mean and SD to the underlying log-scale parameters (mu and sigma)
    double sigma = std::sqrt(std::log(1.0 + (target_sd * target_sd) / (target_mean * target_mean)));
    double mu = std::log(target_mean) - (sigma * sigma) / 2.0;
    static std::lognormal_distribution<double> distrib(mu, sigma); // LogNormal distribution with mean 0 and stddev 1
    ap_uint<64> link_in[N_INPUT_LINKS] = {};
    ap_uint<64> link_out[N_OUTPUT_LINKS] = {};
    // Event loop
    for (int event = 0; event < nevents; event++) {
      // Clock tick loop - 54 clock ticks (N_INP_CANDIDATES) completes input at TM6 - Only 9 clock ticks (N_OUT_CANDIDATES) provide output (TM1)
      for (int counter = 0; counter < N_INP_CANDIDATES; counter++) {
        // Setup link data per clock tick
        for (int i = 0; i < N_INPUT_LINKS; i++) link_in[i] = 0;
        if(fileInput) {
          getDataFromFile(fileName, event, counter, link_in);
        }
        else {
          for (int i = 0; i < N_INPUT_LINKS; i++) {
            pt_t pt = distrib(gen);
            link_in[i].range(13, 0) = pt.range();
          }
        }
        for (int i = 0; i < N_OUTPUT_LINKS; i++) {
          link_out[i] = 0; // Zero the output links
        }
        // Process the algorithm for this clock tick
        algo_top(link_in, link_out);
        // Write out the test vector files if needed
        if(tvFiles && event < MAX_BUFFERED_EVENTS) {
          writeTestVectors(link_in, link_out, tvName);
        }
        // Output link processing starts when one full cycle of input link data is sent to algo_top
        for (int i = 0; i < N_OUTPUT_LINKS; i++) {
#if DEBUG
          std::cout << "Event = " << event
                    << "; Clock Tick = " << counter
                    << "; raw = " << std::hex << link_out[i] << std::dec
                    << std::endl;
#endif
#if ALGORITHM == STATS
          // Note that the output is only valid on the last clock tick for the event
          if (counter == N_INP_CANDIDATES - 1) {
            pt_t average, maximum, minimum, variance;
            average.range() = link_out[i].range(13, 0);
            maximum.range() = link_out[i].range(27, 14);
            minimum.range() = link_out[i].range(41, 28);
            variance.range() = link_out[i].range(55, 42);
            std::cout << "Stats for event = " << event
                      << "; average = " << average
                      << "; max = " << maximum
                      << "; min = " << minimum
                      << "; variance = " << variance
                      << std::endl;
          }
#elif ALGORITHM == TAU
          // Note that the output is returned in the first 9 clock ticks after the first event is processed
          // Therefore, the last event output will be skipped because we need more calls to algo_top - run a minimum of 2 events to test with 1 event
          // For debugging just print the output for every clocktick although it is only valid for some clock ticks
          if (event > 0 and counter < N_OUT_CANDIDATES) {
            Tau_T tau;
            tau.hwPt = link_out[i].range(13, 0);
            tau.hwEta = link_out[i].range(23, 14);
            tau.hwPhi = link_out[i].range(33, 24);
            tau.charge = link_out[i].range(36, 34);
            tau.nProngs = link_out[i].range(39, 37);
            tau.nPhotons = link_out[i].range(43, 40);
            tau.totalIso = link_out[i].range(56, 44);
            std::cout << "Tau = " << counter
                      << "; Pt = " << tau.hwPt
                      << "; Eta = " << tau.hwEta
                      << "; Phi = " << tau.hwPhi
                      << "; Charge = " << tau.charge
                      << "; nProngs = " << tau.nProngs
                      << "; nPhotons = " << tau.nPhotons
                      << "; totalIso = " << tau.totalIso
                      << std::endl;
          }
#elif ALGORITHM == LGN
          // Note that the output is only valid on the last clock tick for the event
          if (counter == N_INP_CANDIDATES - 1) {
            ap_uint<2> lgn_class = link_out[i].range(1, 0);
            std::cout << "LGN for " << counter
                      << "; lgn_class = " << lgn_class
                      << std::endl;
          }
#endif
        } // Loop over output links
      } // Loop over clock ticks
    } // Event loop
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
  }
  return 0;
}
