#include "EventAnalysis.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>
#include <string>
#include <map>
#include <fstream>
#include <iomanip>
using namespace std;

#include "Pythia8/Pythia.h"
using namespace Pythia8;

#include "TH1F.h"
#include "TTree.h"
#include "TFile.h"
#include "TSystem.h"
#include "TMath.h"

#include "UltraFastSim.h"

#include "geawis/firmware/geawis.h"

#include "DataFormats/L1TParticleFlow/interface/datatypes.h"
using namespace l1ct;

namespace {
constexpr int objectsPerType = 12;

CalObject_T makeCalo(CalObjectID::PID id, double pt, double eta, double phi) {
  CalObject_T obj;
  obj.id = id;
  obj.hwPt = Scales::makePtFromFloat(pt);
  // Clamp before converting to a signed 12-bit coordinate to prevent wraparound.
  const double limit = Scales::maxAbsGlbEta();
  obj.hwEta = Scales::makeGlbEta(std::clamp(eta, -limit, limit));
  obj.hwPhi = Scales::makeGlbPhi(std::remainder(phi, 2.0 * M_PI));
  return obj;
}
}

EventAnalysis::EventAnalysis(string fileName)
    : dofs(fileName + ".csv") {
  if (!dofs) throw runtime_error("Cannot open CSV output for " + fileName);
  dofs << "iEvent, iObject, pt, eta, phi, id\n";
  // Define histograms
  file = new TFile((fileName + ".root").c_str(), "recreate");
  histograms["NStableParticles"] = new TH1F("NStableParticles", "Number of Stable Particles", 50, 0., 10000.);
  histograms["NVisibleParticles"] = new TH1F("NVisibleParticles", "Number of Visible Particles", 50, 0., 10000.);
  histograms["NInvisibleParticles"] = new TH1F("NInvisibleParticles", "Number of Invisible Particles", 10, 0., 10.);
  histograms["RecoParticleET"] = new TH1F("RecoParticleET", "Transverse energy of reconstructed particles (GeV)", 100, 0., 100.);
  histograms["RecoParticleEta"] = new TH1F("RecoParticleEta", "Eta of reconstructed particles", 100, -7., 7.);
  histograms["RecoParticlePhi"] = new TH1F("RecoParticlePhi", "Phi energy of reconstructed particles", 100, -7, 7.);

  histograms["PuppiPt"] = new TH1F("PuppiPT", "Transverse energy of particles (GeV)", 4096, 0., 4096.); // 12-bits
  histograms["PuppiEta"] = new TH1F("PuppiEta", "Eta of puppi candidates", 1024, -512., 512.); // 10-bits
  histograms["PuppiPhi"] = new TH1F("PuppiPhi", "Phi of puppi candidates", 1024, -512., 512.); // 10-bits
  histograms["PuppiPID"] = new TH1F("PuppiPID", "PID of puppi candidates", 10, 0., 10.); // 3-bits; but less than 8

  auto book = [&](string name, int bins, double low, double high) {
    histograms[name] = new TH1F(name.c_str(), name.c_str(), bins, low, high);
  };
  for (string type : {"EG", "IsoEG", "Jet", "Tau", "MET", "MHT", "ET", "HT"}) {
    book(type + "PT", 4096, 0., 4096.);
    book(type + "Phi", 2048, -1024., 1024.);
  }
  for (string type : {"EG", "IsoEG", "Jet", "Tau"}) {
    book(type + "Eta", 4096, -2048., 2048.);
  }
}

void EventAnalysis::writeCaloEvent(UltraFastSim& ufs) {
  int slot = NPARTICLES;
  auto save = [&](const string& type, const CalObject_T& obj, bool hasEta) {
    const int index = slot++;
    if (hasEta && obj.hwPt == 0) return;
    dofs << evt << ", " << index << ", " << obj.hwPt << ", "
         << obj.hwEta << ", " << obj.hwPhi << ", " << obj.id.bits << '\n';
    histograms.at(type + "PT")->Fill(obj.hwPt.to_double());
    histograms.at(type + "Phi")->Fill(obj.hwPhi.to_int());
    if (hasEta) histograms.at(type + "Eta")->Fill(obj.hwEta.to_int());
  };

  // Rank before quantization and keep the simulation collections intact.
  auto saveLeading = [&](const string& type, CalObjectID::PID id, const auto& candidates) {
    vector<size_t> order;
    for (size_t i = 0; i < candidates.size(); ++i) order.push_back(i);
    stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
      return candidates[a].Pt() > candidates[b].Pt();
    });
    const int nextGroup = slot + objectsPerType;
    for (size_t i = 0; i < order.size() && i < objectsPerType; ++i) {
      const auto& c = candidates[order[i]];
      save(type, makeCalo(id, c.Pt(), c.Eta(), c.Phi()), true);
    }
    // Keep fixed hardware slot numbers without writing padding rows.
    slot = nextGroup;
  };
  saveLeading("EG", CalObjectID::EG_OBJECT, ufs.egList());
  saveLeading("IsoEG", CalObjectID::ISOEG_OBJECT, ufs.isoEGList());
  saveLeading("Jet", CalObjectID::JET_OBJECT, ufs.jetList());
  saveLeading("Tau", CalObjectID::TAU_OBJECT, ufs.tauList());

  const auto& met = ufs.getMET();
  const auto& mht = ufs.getMHT();
  save("MET", makeCalo(CalObjectID::MET_OBJECT, met.Pt(), 0., met.Phi()), false);
  save("MHT", makeCalo(CalObjectID::MHT_OBJECT, mht.Pt(), 0., mht.Phi()), false);
  // Scalar sums have no direction.
  save("ET", makeCalo(CalObjectID::ET_OBJECT, ufs.getET(), 0., 0.), false);
  save("HT", makeCalo(CalObjectID::HT_OBJECT, ufs.getHT(), 0., 0.), false);
}

void EventAnalysis::processEvent(Event& event, UltraFastSim &ufs) {
  evt++;

  // Process the generator level event

  int nStableParticles = 0;
  int nVisibleParticles = 0;
  int nInvisibleParticles = 0;
  for(int i = 0; i < event.size(); ++i) {
    Particle& particle = event[i];
    // Consider only particles with good status
    if(particle.status() > 0) {   // If status is less than zero, the particle decayed
      nStableParticles++;
      // Consider only visible particles -- ignores neutrinos
      if(particle.isVisible()) {
        nVisibleParticles++;
        // hNVisibleParticles->Fill(nVisibleParticles);
      }
      else {
        nInvisibleParticles++;
      }
    }
  }
  histograms["NStableParticles"]->Fill(nStableParticles);
  histograms["NVisibleParticles"]->Fill(nVisibleParticles);
  histograms["NInvisibleParticles"]->Fill(nInvisibleParticles);

  // Process the reconstructed event

  for (size_t i = 0; i < NPARTICLES && i < ufs.particleList().size(); ++i) {
    Particle_T puppi;
    TParticle particle(ufs.particleList()[i]);
    double pt = particle.Pt();
    double eta = particle.Eta();
    double phi = particle.Phi();
    if (phi > M_PI) phi -= 2.0 * M_PI;
    histograms["RecoParticleET"]->Fill(pt);
    histograms["RecoParticleEta"]->Fill(eta);
    histograms["RecoParticlePhi"]->Fill(phi);
    puppi.hwPt = l1ct::Scales::makePtFromFloat(pt);
    puppi.hwEta = l1ct::Scales::makeGlbEta(eta);
    puppi.hwPhi = l1ct::Scales::makeGlbPhi(phi);
    if (particle.GetPdgCode() == 11) {
      puppi.pid = l1ct::ParticleID::PID::ELEMINUS;
    }
    else if (particle.GetPdgCode() == -11) {
      puppi.pid = l1ct::ParticleID::PID::ELEPLUS;
    }
    else if (particle.GetPdgCode() == 13) {
      puppi.pid = l1ct::ParticleID::PID::MUMINUS;
    }
    else if (particle.GetPdgCode() == -13) {
      puppi.pid = l1ct::ParticleID::PID::MUPLUS;
    }
    else if (particle.GetPdgCode() == 22) {
      puppi.pid = l1ct::ParticleID::PID::PHOTON;
    }
    else if (particle.GetPdgCode() == 211 || particle.GetPdgCode() == 321 || particle.GetPdgCode() == 2212) {
      puppi.pid = l1ct::ParticleID::PID::HADPLUS;
    }
    else if (particle.GetPdgCode() == -211 || particle.GetPdgCode() == -321 || particle.GetPdgCode() == -2212) {
      puppi.pid = l1ct::ParticleID::PID::HADMINUS;
    }
    else {
      puppi.pid = l1ct::ParticleID::PID::HADZERO;
    }
    if (puppi.hwPt == 0) continue;
    dofs
      << evt << ", "
      << i << ", "
      << puppi.hwPt << ", "
      << puppi.hwEta << ", "
      << puppi.hwPhi << ", "
      << puppi.pid.bits << '\n';
    histograms["PuppiPt"]->Fill(puppi.hwPt);
    histograms["PuppiEta"]->Fill(puppi.hwEta);
    histograms["PuppiPhi"]->Fill(puppi.hwPhi);
    histograms["PuppiPID"]->Fill(puppi.pid.bits);
  }
  writeCaloEvent(ufs);
}

void EventAnalysis::finalize() {
  dofs.close();
  if (!dofs) throw runtime_error("Failed to write event CSV");
  file->cd();
  file->Write();
  file->Close();
}
