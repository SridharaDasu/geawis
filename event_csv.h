#ifndef GEAWIS_EVENT_CSV_H
#define GEAWIS_EVENT_CSV_H

#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include "firmware/geawis.h"

// Read a generated PUPPI event and its sparse, slot-indexed GCTS companion.
class EventCsv {
  std::ifstream puppi, calo;

public:
  explicit EventCsv(std::string path) : puppi(path) {
    if (!puppi) throw std::runtime_error("Failed to open " + path);
    if (path.size() >= 4 && path.substr(path.size() - 4) == ".csv") path.resize(path.size() - 4);
    path += "-calo.csv";
    calo.open(path);
    if (!calo) throw std::runtime_error("Failed to open " + path);
    std::string header;
    std::getline(puppi, header);
    std::getline(calo, header);
  }

  void read(Particle_T particles[NPARTICLES], ap_uint<64> gcts[N_INP_CANDIDATES]) {
    unsigned event = 0, rowEvent;
    int slot, eta, phi, id;
    double pt;
    char a, b, c, d, e;
    for (int i = 0; i < NPARTICLES; ++i) {
      if (!(puppi >> rowEvent >> a >> slot >> b >> pt >> c >> eta >> d >> phi >> e >> id) ||
          a != ',' || b != ',' || c != ',' || d != ',' || e != ',' ||
          slot != i || (i && rowEvent != event))
        throw std::runtime_error("Invalid or incomplete PUPPI event at particle " + std::to_string(i));
      puppi.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
      event = rowEvent;
      particles[i].hwPt = pt;
      particles[i].hwEta = eta;
      particles[i].hwPhi = phi;
      particles[i].pid.bits = id;
    }

    for (int i = 0; i < N_INP_CANDIDATES; ++i) gcts[i] = 0;
    // The four mandatory sums end each event, with HT in the last slot.
    int previous = -1;
    while (previous < NCALOBJECTS - 1) {
      if (!(calo >> rowEvent >> a >> slot >> b >> pt >> c >> eta >> d >> phi >> e >> id) ||
          a != ',' || b != ',' || c != ',' || d != ',' || e != ',' ||
          rowEvent != event || slot <= previous || slot >= NCALOBJECTS ||
          slot > (previous < NCALOBJECTS - NSUMS ? NCALOBJECTS - NSUMS : previous + 1) ||
          id < 0 || id > 15)
        throw std::runtime_error("Invalid or mismatched GCTS data for event " + std::to_string(event));
      pt_t hwPt = pt;
      gcts[slot].range(13, 0) = hwPt.range();
      gcts[slot].range(23, 14) = eta;
      gcts[slot].range(33, 24) = phi;
      gcts[slot].range(37, 34) = id;
      previous = slot;
    }
  }
};

#endif
