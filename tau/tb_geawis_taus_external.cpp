#include "event_csv.h"

#include <array>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <vector>
#include <iostream>
#include <string>

namespace {

struct Efficiency {
  unsigned long long references = 0, matched = 0, isolated = 0;

  void report(const char *selection, unsigned long long count) const {
    std::cout << "  " << selection << " " << count << '/' << references;
    if (references)
      std::cout << " (" << std::fixed << std::setprecision(2) << 100.0 * count / references << "%)";
    else
      std::cout << " (N/A)";
    std::cout << '\n';
  }
};

using Candidates = std::array<bool, NTAUS>;

// Find a maximum one-to-one matching, allowing a previous match to move
// when a second reference has only one possible partner.
unsigned matchCount(const std::vector<EventCsv::CaloTau> &refs, const Tau_T taus[NTAUS],
                    const Candidates &selected) {
  constexpr double maxDR = 0.20;
  std::array<Candidates, NCALTAUS> nearby{};
  for (size_t r = 0; r < refs.size(); ++r) {
    for (int i = 0; i < NTAUS; ++i) {
      if (!selected[i]) continue;
      const int deta = refs[r].eta - taus[i].hwEta.to_int();
      const double dphi = std::remainder(refs[r].phi - taus[i].hwPhi.to_int(), Scales::INTPHI_TWOPI);
      nearby[r][i] = (deta * deta + dphi * dphi) * Scales::ETAPHI_LSB * Scales::ETAPHI_LSB
                     < maxDR * maxDR;
    }
  }
  std::array<int, NTAUS> owner;
  owner.fill(-1);
  auto assign = [&](auto &&self, int r, Candidates &visited) -> bool {
    for (int i = 0; i < NTAUS; ++i) {
      if (!nearby[r][i] || visited[i]) continue;
      visited[i] = true;
      if (owner[i] < 0 || self(self, owner[i], visited)) {
        owner[i] = r;
        return true;
      }
    }
    return false;
  };
  unsigned matches = 0;
  for (size_t r = 0; r < refs.size(); ++r) {
    Candidates visited{};
    if (assign(assign, r, visited)) ++matches;
  }
  return matches;
}

void runEvent(const std::string &fileName, unsigned eventNumber,
              Particle_T particles[NPARTICLES], const std::vector<EventCsv::CaloTau> &refs,
              unsigned long long &tauCount, Efficiency &eff) {
  Candidates selected{}, isolated{};
  Tau_T taus[NTAUS];
  geawis_taus(particles, taus);
  for (int i = 0; i < NTAUS; ++i) {
    if (!taus[i].valid || taus[i].hwPt <= 10) continue;
    const double tauPt = taus[i].hwPt.to_double();
    const double relIso = taus[i].totalIso.to_double() / tauPt;
    selected[i] = true;
    isolated[i] = relIso < 0.10;
    std::cout << fileName << " event=" << eventNumber << " pt="
              << std::fixed << std::setprecision(2) << tauPt
              << " eta=" << taus[i].hwEta.to_int()
              << " phi=" << taus[i].hwPhi.to_int()
              << " charge=" << taus[i].charge.to_int()
              << " prongs=" << taus[i].nProngs.to_uint()
              << " photons=" << taus[i].nPhotons.to_uint()
              << " reliso=" << std::setprecision(4) << relIso << '\n';
    ++tauCount;
  }
  if (refs.empty()) return;
  eff.references += refs.size();
  eff.matched += matchCount(refs, taus, selected);
  eff.isolated += matchCount(refs, taus, isolated);
}

bool processFile(const char *fileName) {
  Particle_T particles[NPARTICLES];
  ap_uint<64> gcts[N_INP_CANDIDATES];
  const bool measureEfficiency = std::filesystem::path(fileName).filename() == "hllhc-z-tau.csv";
  Efficiency eff;
  std::vector<EventCsv::CaloTau> refs;
  unsigned long long eventCount = 0;
  unsigned long long tauCount = 0;
  try {
    EventCsv input(fileName);
    while (input.hasNext()) {
      unsigned event = input.read(particles, gcts, measureEfficiency ? &refs : nullptr);
      runEvent(fileName, event, particles, refs, tauCount, eff);
      ++eventCount;
    }
  } catch (const std::exception &e) {
    std::cerr << fileName << " " << e.what() << '\n';
    return false;
  }
  if (!eventCount) {
    std::cerr << fileName << " has no event rows\n";
    return false;
  }
  std::cout << fileName << ": processed " << eventCount << " events, found "
            << tauCount << " taus\n";
  if (!measureEfficiency) return true;
  std::cout << fileName << " efficiency relative to calo taus (pT > 10 GeV reconstructed, dR < 0.20)\n";
  eff.report("Before isolation", eff.matched);
  eff.report("Relative isolation < 10%", eff.isolated);
  return true;
}

bool isNonPuppiFile(const char *fileName) {
  const std::string path(fileName);
  return (path.size() >= 8 && path.compare(path.size() - 8, 8, "-128.csv") == 0) ||
         (path.size() >= 9 && path.compare(path.size() - 9, 9, "-calo.csv") == 0);
}

}  // namespace

int main(int argc, char **argv) {
  if (argc < 2) {
    std::cerr << "Usage: " << argv[0] << " data/hllhc-z-tau/hllhc-z-tau.csv\n";
    return 1;
  }

  for (int i = 1; i < argc; ++i) {
    if (isNonPuppiFile(argv[i])) {
      std::cerr << "Skipping non-PUPPI or stale input file " << argv[i] << '\n';
      continue;
    }
    if (!processFile(argv[i])) return 1;
  }
  return 0;
}
