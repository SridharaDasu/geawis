#ifndef GEAWIS_EVENT_CSV_H
#define GEAWIS_EVENT_CSV_H

#include <cmath>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "firmware/geawis.h"

// Sparse event slots retain PUPPI rank followed by the GCTS clock index.
class EventCsv {
  std::ifstream input;
  unsigned lineNumber = 1;
  unsigned lastEvent = 0;

  static bool validId(int slot, int id) {
    if (slot < NPARTICLES) return id >= 0 && id < 8;
    int tick = slot - NPARTICLES;
    if (tick < NEG) return id == CalObjectID::EG_OBJECT;
    if (tick < NEG + NISOEG) return id == CalObjectID::ISOEG_OBJECT;
    if (tick < NEG + NISOEG + NJETS) return id == CalObjectID::JET_OBJECT;
    if (tick < NCALOBJECTS - NSUMS) return id == CalObjectID::TAU_OBJECT;
    return id == CalObjectID::MET_OBJECT + tick - (NCALOBJECTS - NSUMS);
  }

public:
  explicit EventCsv(const std::string &path) : input(path) {
    if (!input) throw std::runtime_error("Failed to open " + path);
    std::string header;
    if (!std::getline(input, header) || header != "iEvent, iObject, pt, eta, phi, id")
      throw std::runtime_error("Expected a combined six-column event CSV in " + path);
  }

  bool hasNext() { return input.peek() != std::ifstream::traits_type::eof(); }

  // Preserve full CSV coordinates for diagnostics before packing the narrower link.
  struct CaloTau { pt_t pt; int eta, phi; };

  unsigned read(Particle_T particles[NPARTICLES], ap_uint<64> gcts[N_INP_CANDIDATES],
                std::vector<CaloTau> *caloTaus = nullptr) {
    if (caloTaus) caloTaus->clear();
    for (int i = 0; i < NPARTICLES; ++i) {
      particles[i].hwPt = 0;
      particles[i].hwEta = 0;
      particles[i].hwPhi = 0;
      particles[i].pid.bits = 0;
    }
    for (int i = 0; i < N_INP_CANDIDATES; ++i) gcts[i] = 0;

    constexpr int end = NPARTICLES + NCALOBJECTS;
    constexpr int firstSum = end - NSUMS;
    int previous = -1;
    unsigned event = 0;
    std::string line;
    while (previous < end - 1) {
      unsigned rowEvent;
      int slot, eta, phi, id, consumed = 0;
      double pt;
      ++lineNumber;
      if (!std::getline(input, line) ||
          std::sscanf(line.c_str(), "%u, %d, %lf, %d, %d, %d %n",
                      &rowEvent, &slot, &pt, &eta, &phi, &id, &consumed) != 6 ||
          consumed != static_cast<int>(line.size()) ||
          (previous < 0 ? rowEvent <= lastEvent : rowEvent != event) ||
          slot <= previous || slot >= end || (slot > firstSum && slot != previous + 1) ||
          !validId(slot, id) || !std::isfinite(pt) || pt < 0 || pt >= 4096 ||
          (slot < firstSum && pt == 0) || eta < -2048 || eta > 2047 || phi < -1024 || phi > 1023)
        throw std::runtime_error("Invalid or incomplete event CSV at line " + std::to_string(lineNumber));
      event = rowEvent;
      previous = slot;
      if (slot < NPARTICLES) {
        particles[slot].hwPt = pt;
        particles[slot].hwEta = eta;
        particles[slot].hwPhi = phi;
        particles[slot].pid.bits = id;
      } else {
        auto &word = gcts[slot - NPARTICLES];
        pt_t hwPt = pt;
        if (caloTaus && id == CalObjectID::TAU_OBJECT) caloTaus->push_back({hwPt, eta, phi});
        word.range(13, 0) = hwPt.range();
        word.range(23, 14) = eta;
        word.range(33, 24) = phi;
        word.range(37, 34) = id;
      }
    }
    lastEvent = event;
    return event;
  }
};

#endif
