#ifndef GEAWIS_RANDOM_GCTS_H
#define GEAWIS_RANDOM_GCTS_H

#include <algorithm>
#include <random>
#include "firmware/geawis.h"

struct GctsCounts {
  int eg, isoeg, jets, taus;
};

inline GctsCounts randomGcts(std::mt19937 &gen, ap_uint<64> words[N_INP_CANDIDATES]) {
  std::uniform_int_distribution<int> coordinate(0, 1023);
  std::uniform_int_distribution<int> rawPt(1, 0x3fff);
  for (int i = 0; i < N_INP_CANDIDATES; ++i) words[i] = 0;

  int slot = 0;
  auto collection = [&](CalObjectID::PID id, int capacity) {
    const int count = std::uniform_int_distribution<int>(0, capacity)(gen);
    for (int i = 0; i < count; ++i) {
      auto &word = words[slot + i];
      word.range(13, 0) = rawPt(gen);
      word.range(23, 14) = coordinate(gen);
      word.range(33, 24) = coordinate(gen);
      word.range(37, 34) = id;
    }
    std::sort(words + slot, words + slot + count, [](const ap_uint<64> &a, const ap_uint<64> &b) {
      return a.range(13, 0).to_uint() > b.range(13, 0).to_uint();
    });
    slot += capacity;
    return count;
  };

  GctsCounts counts;
  counts.eg = collection(CalObjectID::EG_OBJECT, NEG);
  counts.isoeg = collection(CalObjectID::ISOEG_OBJECT, NISOEG);
  counts.jets = collection(CalObjectID::JET_OBJECT, NJETS);
  counts.taus = collection(CalObjectID::TAU_OBJECT, NCALTAUS);

  // Only vector sums carry phi. All sums have zero eta.
  for (auto id : {CalObjectID::MET_OBJECT, CalObjectID::MHT_OBJECT,
                  CalObjectID::ET_OBJECT, CalObjectID::HT_OBJECT}) {
    words[slot].range(13, 0) = rawPt(gen);
    if (id == CalObjectID::MET_OBJECT || id == CalObjectID::MHT_OBJECT)
      words[slot].range(33, 24) = coordinate(gen);
    words[slot++].range(37, 34) = id;
  }
  return counts;
}

#endif
