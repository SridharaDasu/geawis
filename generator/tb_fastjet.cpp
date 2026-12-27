#include "UltraFastSim.h"
#include "Pythia8/Pythia.h"

#include <cmath>
#include <iostream>

int main() {
  Pythia8::Pythia pythia;
  pythia.rndm.init(12345);
  Pythia8::Event event;
  event.init("FastJet test", &pythia.particleData);
  event.reset();
  // Two collinear photons merge. The opposite photon makes a second jet.
  for (double px : {40., 30., -25.}) {
    event.append(22, 1, 0, 0, 0, 0, 0, 0, px, 0., 0., std::abs(px));
  }
  // Isolated soft photon and selected muon should not contribute.
  event.append(22, 1, 0, 0, 0, 0, 0, 0, 0., 3., 0., 3.);
  event.append(13, 1, 0, 0, 0, 0, 0, 0, 0., -40., 0., 40.);

  UltraFastSim sim;
  if (!sim.run(event, &pythia.rndm)) return 1;
  const auto& jets = sim.jetList();
  double forward = 0., backward = 0.;
  for (const auto& photon : sim.photonList()) {
    if (photon.Px() > 0.) forward += photon.Px();
    if (photon.Px() < 0.) backward += photon.Px();
  }
  if (jets.size() != 2 || !(jets[0].Pt() > jets[1].Pt()) ||
      !(std::abs(jets[0].Px() - forward) < 1e-6) ||
      !(std::abs(jets[1].Px() - backward) < 1e-6) ||
      !(std::abs(sim.getHT() - (forward - backward)) < 1e-6) ||
      !(std::abs(sim.getMHT().Px() + forward + backward) < 1e-6)) {
    std::cerr << "Unexpected FastJet jets or energy sums\n";
    return 1;
  }
  event.reset();
  if (!sim.run(event, &pythia.rndm) || !jets.empty() ||
      sim.getHT() != 0. || sim.getMHT().Pt() != 0.) return 1;
  std::cout << "FastJet checks passed\n";
}
