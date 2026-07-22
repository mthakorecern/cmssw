/* 
 * Description: Phase 2 RCT emulator
 */

// system include files
#include <ap_int.h>
#include <array>
#include <cmath>
// #include <cstdint>
#include <cstdlib>  // for rand
#include <iostream>
#include <fstream>
#include <string>
#include <memory>
#include <sstream>
#include <iomanip>

#include <bitset>

// user include files
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/ESHandle.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"

#include "CalibFormats/CaloTPG/interface/CaloTPGTranscoder.h"
#include "CalibFormats/CaloTPG/interface/CaloTPGRecord.h"
#include "Geometry/CaloGeometry/interface/CaloGeometry.h"
#include "Geometry/EcalAlgo/interface/EcalBarrelGeometry.h"
#include "Geometry/HcalTowerAlgo/interface/HcalTrigTowerGeometry.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "DataFormats/HcalDetId/interface/HcalSubdetector.h"
#include "DataFormats/HcalDetId/interface/HcalDetId.h"

// ECAL TPs
#include "DataFormats/EcalDigi/interface/EcalDigiCollections.h"

// HCAL TPs
#include "DataFormats/HcalDigi/interface/HcalTriggerPrimitiveDigi.h"

// Output tower collection
#include "DataFormats/L1TCalorimeterPhase2/interface/CaloCrystalCluster.h"
#include "DataFormats/L1TCalorimeterPhase2/interface/CaloTower.h"
#include "DataFormats/L1TCalorimeterPhase2/interface/DigitizedClusterCorrelator.h"
#include "DataFormats/L1TCalorimeterPhase2/interface/DigitizedTowerCorrelator.h"
#include "DataFormats/L1TCalorimeterPhase2/interface/DigitizedClusterGT.h"
#include "DataFormats/L1Trigger/interface/BXVector.h"
#include "DataFormats/L1Trigger/interface/EGamma.h"
#include "DataFormats/HepMCCandidate/interface/GenParticle.h"
#include "CommonTools/BaseParticlePropagator/interface/BaseParticlePropagator.h"
#include "CommonTools/BaseParticlePropagator/interface/RawParticle.h"

#include "L1Trigger/L1CaloTrigger/interface/ParametricCalibration.h"
#include "L1Trigger/L1TCalorimeter/interface/CaloTools.h"

#include "FWCore/MessageLogger/interface/MessageLogger.h"

#include "L1Trigger/L1CaloTrigger/interface/Phase2L1CaloEGammaUtils.h"
#include "L1Trigger/L1CaloTrigger/interface/Phase2L1RCT.h"
#include "L1Trigger/L1CaloTrigger/interface/Phase2L1GCT.h"

// RCT CMSSW - firmware interface
#include "L1Trigger/L1CaloTrigger/interface/RCT_IO.h"

// RCT IP1 header files and data formats
#include "L1Trigger/L1CaloTrigger/interface/RCT_IP1_5x6_h.h"
#include "L1Trigger/L1CaloTrigger/interface/RCT_IP1_5x6_cpp.h"
#include "L1Trigger/L1CaloTrigger/interface/RCT_IP1_2x6_h.h"
#include "L1Trigger/L1CaloTrigger/interface/RCT_IP1_2x6_cpp.h"
#include "L1Trigger/L1CaloTrigger/interface/RCT_IP21_h.h"
#include "L1Trigger/L1CaloTrigger/interface/RCT_IP21_cpp.h"
#include "L1Trigger/L1CaloTrigger/interface/bitonicSort32_h.h"
#include "L1Trigger/L1CaloTrigger/interface/bitonicSort32_cpp.h"
#include "L1Trigger/L1CaloTrigger/interface/RCT_IP22_h.h"
#include "L1Trigger/L1CaloTrigger/interface/RCT_IP22_cpp.h"
#include "L1Trigger/L1CaloTrigger/interface/RCT_IP3_h.h"
#include "L1Trigger/L1CaloTrigger/interface/RCT_IP3_cpp.h"
#include "DataFormats/L1TCalorimeterPhase2/interface/RCT_output.h"

////////////////////////////////////////////////////////////////////////////////

// This part of the code is added to create inpute and output directories
void ensureDir(const std::string& dir) {
  std::string cmd = "mkdir -p \"" + dir + "\"";
  int ret = std::system(cmd.c_str());
  if (ret != 0) {
    throw cms::Exception("Phase2L1CaloL1RCTEmulator")
        << "Failed to create directory: " << dir;
  }
}

struct DumpDirs {
  std::string base;

  std::string input;
  std::string output;
  std::string decoded;
  std::string text;
  std::string crystals;

  std::string inputIP1;
  std::string inputIP21;
  std::string inputIP22;
  std::string inputIP3;

  std::string outputIP1;
  std::string outputIP21;
  std::string outputIP22;
  std::string outputIP3;

  std::string decodedIP1;
  std::string decodedIP21;
  std::string decodedIP22;
  std::string decodedIP3;
};

DumpDirs makeDumpDirs(int card, unsigned long long eventId) {
  DumpDirs d;

  std::string eventDir = "rct_IO/event_" + std::to_string(eventId);

  d.base = eventDir + "/card_" + std::to_string(card);

  d.input    = d.base + "/input";
  d.output   = d.base + "/output";
  d.decoded  = d.base + "/decoded";
  d.crystals = d.base + "/crystals";

  d.inputIP1  = d.input  + "/IP1";
  d.inputIP21 = d.input  + "/IP21";
  d.inputIP22 = d.input  + "/IP22";
  d.inputIP3  = d.input  + "/IP3";

  d.outputIP1  = d.output + "/IP1";
  d.outputIP21 = d.output + "/IP21";
  d.outputIP22 = d.output + "/IP22";
  d.outputIP3  = d.output + "/IP3";

  d.decodedIP1 = d.decoded + "/IP1";
  d.decodedIP21 = d.decoded + "/IP21";
  d.decodedIP22 = d.decoded + "/IP22";
  d.decodedIP3  = d.decoded + "/IP3";

  return d;
}

void ensureDumpDirs(const DumpDirs& d) {
  ensureDir(d.base);

  ensureDir(d.input);
  ensureDir(d.output);
  ensureDir(d.decoded);
  ensureDir(d.crystals);

  ensureDir(d.inputIP1);
  ensureDir(d.inputIP21);
  ensureDir(d.inputIP22);
  ensureDir(d.inputIP3);

  ensureDir(d.outputIP1);
  ensureDir(d.outputIP21);
  ensureDir(d.outputIP22);
  ensureDir(d.outputIP3);

  ensureDir(d.decodedIP1);
  ensureDir(d.decodedIP21);
  ensureDir(d.decodedIP22);
  ensureDir(d.decodedIP3);
}


std::string hexIndex(unsigned int i) {
  std::ostringstream os;
  os << std::hex << std::nouppercase << i;
  return os.str();
}

std::string formatApUint576(const ap_uint<576>& x) {
  if (x == 0) return "0";
  std::string s = x.to_string(16);
  if (s.rfind("0x", 0) == 0 || s.rfind("0X", 0) == 0) return s;
  return "0x" + s;
}


struct FWClusterDecoded {
  ap_uint<10> seedEnergy;
  ap_uint<12> energy;
  ap_uint<5> eta;
  ap_uint<5> phi;
  ap_uint<10> et5x5;
  ap_uint<10> et2x5;
  ap_uint<5> timing;
  ap_uint<1> spike;
  ap_uint<1> satur;
  ap_uint<2> brems;
  ap_uint<3> spare;
};

struct FWTowerDecoded {
  ap_uint<12> energy;
  ap_uint<5> timing;
  ap_uint<1> spike;
};

// Needed particularly for IP21, IP22
struct FWRctClusterDecoded {
  ap_uint<10> seedEnergy;
  ap_uint<12> energy;
  ap_uint<7> eta;
  ap_uint<5> phi;
  ap_uint<10> et5x5;
  ap_uint<7> wps;
  ap_uint<5> timing;
  ap_uint<1> spike;
  ap_uint<1> satur;
  ap_uint<2> brems;
  ap_uint<3> spare;
};

struct FWHcalTowerDecoded {
  ap_uint<10> energy;
  ap_uint<6> fb;
};

struct FWRctTowerDecoded {
  ap_uint<10> energy;
  ap_uint<4> hoe;
  ap_uint<2> flags;
};

std::string formatApUint64(const ap_uint<64>& x) {
  if (x == 0) return "0";
  std::string s = x.to_string(16);
  if (s.rfind("0x", 0) == 0 || s.rfind("0X", 0) == 0) return s;
  return "0x" + s;
}

std::string formatApUint18(const ap_uint<18>& x) {
  if (x == 0) return "0";
  std::string s = x.to_string(16);
  if (s.rfind("0x", 0) == 0 || s.rfind("0X", 0) == 0) return s;
  return "0x" + s;
}

std::string formatApUint16(const ap_uint<16>& x) {
  if (x == 0) return "0";
  std::string s = x.to_string(16);
  if (s.rfind("0x", 0) == 0 || s.rfind("0X", 0) == 0) return s;
  return "0x" + s;
}

FWClusterDecoded unpackFWCluster(ap_uint<64> word) {
  FWClusterDecoded c;
  c.seedEnergy = word.range(9, 0);
  c.energy     = word.range(21, 10);
  c.eta        = word.range(26, 22);
  c.phi        = word.range(31, 27);
  c.et5x5      = word.range(41, 32);
  c.et2x5      = word.range(51, 42);
  c.timing     = word.range(56, 52);
  c.spike      = word.range(57, 57);
  c.satur      = word.range(58, 58);
  c.brems      = word.range(60, 59);
  c.spare      = word.range(63, 61);
  return c;
}

FWRctClusterDecoded unpackFWRctCluster(ap_uint<64> word) {
  FWRctClusterDecoded c;

  c.seedEnergy = word.range(9, 0);
  c.energy     = word.range(21, 10);
  c.eta        = word.range(28, 22);
  c.phi        = word.range(33, 29);
  c.et5x5      = word.range(43, 34);
  c.wps        = word.range(50, 44);
  c.timing     = word.range(55, 51);
  c.spike      = word.range(56, 56);
  c.satur      = word.range(57, 57);
  c.brems      = word.range(59, 58);
  c.spare      = word.range(62, 60);

  return c;
}

FWTowerDecoded unpackFWTower(ap_uint<18> word) {
  FWTowerDecoded t;
  t.energy = word.range(11, 0);
  t.timing = word.range(16, 12);
  t.spike  = word.range(17, 17);
  return t;
}

FWHcalTowerDecoded unpackFWHcalTower(ap_uint<16> word) {
  FWHcalTowerDecoded t;
  t.energy = word.range(9, 0);
  t.fb     = word.range(15, 10);
  return t;
}

FWRctTowerDecoded unpackFWRctTower(ap_uint<16> word) {
  FWRctTowerDecoded t;
  t.energy = word.range(9, 0);
  t.hoe    = word.range(13, 10);
  t.flags  = word.range(15, 14);
  return t;
}

void dumpCardCrystalCSV(
    std::ofstream& out,
    int card,
    float crystalGrid[p2rctIO::N_TOWERS_ETA * p2rctIO::CRYSTALS_IN_TOWER_ETA]
                     [p2rctIO::N_TOWERS_PHI * p2rctIO::CRYSTALS_IN_TOWER_PHI]) {

  out << "card,ieta,iphi,energy,tower_ieta,tower_iphi,crystal_in_tower_ieta,crystal_in_tower_iphi\n";

  for (int iEta = 0; iEta < p2rctIO::N_TOWERS_ETA * p2rctIO::CRYSTALS_IN_TOWER_ETA; ++iEta) {
    for (int iPhi = 0; iPhi < p2rctIO::N_TOWERS_PHI * p2rctIO::CRYSTALS_IN_TOWER_PHI; ++iPhi) {
      int tower_iEta = iEta / p2rctIO::CRYSTALS_IN_TOWER_ETA;
      int tower_iPhi = iPhi / p2rctIO::CRYSTALS_IN_TOWER_PHI;
      int crystal_iEta_in_tower = iEta % p2rctIO::CRYSTALS_IN_TOWER_ETA;
      int crystal_iPhi_in_tower = iPhi % p2rctIO::CRYSTALS_IN_TOWER_PHI;

      out << card << ","
          << iEta << ","
          << iPhi << ","
          << crystalGrid[iEta][iPhi] << ","
          << tower_iEta << ","
          << tower_iPhi << ","
          << crystal_iEta_in_tower << ","
          << crystal_iPhi_in_tower
          << "\n";
    }
  }
}

std::vector<std::string> makeIP21InputSources() {
  return {
    "SLR3_out0", "SLR2_out0", "SLR1_out0", "SLR0_out0",
    "SLR3_out1", "SLR2_out1", "SLR1_out1", "SLR0_out1"
  };
}

void writeCSVHeader(std::ofstream& out) {
  out << "slr,block_type,object_type,index,raw_hex,"
      << "seedEnergy,clusterEnergy,eta,phi,et5x5,et2x5,"
      << "timing,spike,satur,brems,spare,towerEnergy\n";
}

// For IP21, IP22
void writeRctClusterCSVHeader(std::ofstream& out) {
  out << "card,event,component,direction,link_index,object_type,index,raw_hex,"
      << "seedEnergy,clusterEnergy,eta,phi,et5x5,wps,"
      << "timing,spike,satur,brems,spare\n";
}

void dumpDecodedIP1CSV(std::ofstream& out,
                               const std::string& slrLabel,
                               const std::string& blockType,
                               int nClusters,
                               int nTowers,
                               ap_uint<576> (&links)[2]) {
  // clusters from links[0]
  for (int i = 0; i < nClusters; ++i) {
    int start = i * 64;
    ap_uint<64> raw = (ap_uint<64>)links[0].range(start + 63, start);
    FWClusterDecoded c = unpackFWCluster(raw);

    out << slrLabel << ","
        << blockType << ","
        << "cluster" << ","
        << i << ","
        << formatApUint64(raw) << ","
        << (unsigned)c.seedEnergy << ","
        << (unsigned)c.energy << ","
        << (unsigned)c.eta << ","
        << (unsigned)c.phi << ","
        << (unsigned)c.et5x5 << ","
        << (unsigned)c.et2x5 << ","
        << (unsigned)c.timing << ","
        << (unsigned)c.spike << ","
        << (unsigned)c.satur << ","
        << (unsigned)c.brems << ","
        << (unsigned)c.spare << ","
        << ""
        << "\n";
  }

  // towers from links[1]
  for (int i = 0; i < nTowers; ++i) {
    int start = i * 18;
    ap_uint<18> raw = (ap_uint<18>)links[1].range(start + 17, start);
    FWTowerDecoded t = unpackFWTower(raw);

    int towerEta = i / 6;
    int towerPhi = i % 6;

    out << slrLabel << ","
        << blockType << ","
        << "tower" << ","
        << i << ","
        << formatApUint18(raw) << ","
        << "" << ","
        << "" << ","
        << towerEta << ","
        << towerPhi << ","
        << "" << ","
        << "" << ","
        << (unsigned)t.timing << ","
        << (unsigned)t.spike << ","
        << "" << ","
        << "" << ","
        << "" << ","
        << (unsigned)t.energy
        << "\n";
  }
}
// Needed specifically for IP21, IP22

void dumpDecodedEcalClusterLinksCSV(
    std::ofstream& out,
    int card,
    unsigned long long eventId,
    const std::string& component,
    const std::string& direction,
    const ap_uint<576>* links,
    const std::vector<int>& linkIndices,
    int nClustersPerLink
) {
  out << "card,event,component,direction,link_index,object_type,index,raw_hex,"
      << "seedEnergy,clusterEnergy,eta,phi,et5x5,et2x5,"
      << "timing,spike,satur,brems,spare,towerEnergy\n";

  for (int linkIdx : linkIndices) {
    for (int i = 0; i < nClustersPerLink; ++i) {
      int start = i * 64;

      ap_uint<64> raw =
          (ap_uint<64>)links[linkIdx].range(start + 63, start);

      FWClusterDecoded c = unpackFWCluster(raw);

      out << card << ","
          << eventId << ","
          << component << ","
          << direction << ","
          << linkIdx << ","
          << "cluster" << ","
          << i << ","
          << formatApUint64(raw) << ","
          << (unsigned)c.seedEnergy << ","
          << (unsigned)c.energy << ","
          << (unsigned)c.eta << ","
          << (unsigned)c.phi << ","
          << (unsigned)c.et5x5 << ","
          << (unsigned)c.et2x5 << ","
          << (unsigned)c.timing << ","
          << (unsigned)c.spike << ","
          << (unsigned)c.satur << ","
          << (unsigned)c.brems << ","
          << (unsigned)c.spare << ","
          << ""
          << "\n";
    }
  }
}

void dumpDecodedTowerLinksCSV(
    std::ofstream& out,
    int card,
    unsigned long long eventId,
    const std::string& component,
    const std::string& direction,
    const ap_uint<576>* links,
    const std::vector<int>& linkIndices,
    int nTowersPerLink
) {
  out << "card,event,component,direction,link_index,object_type,index,raw_hex,"
      << "seedEnergy,clusterEnergy,eta,phi,et5x5,et2x5,"
      << "timing,spike,satur,brems,spare,towerEnergy\n";

  for (int linkIdx : linkIndices) {
    for (int i = 0; i < nTowersPerLink; ++i) {
      int start = i * 18;

      ap_uint<18> raw =
          (ap_uint<18>)links[linkIdx].range(start + 17, start);

      FWTowerDecoded t = unpackFWTower(raw);

      out << card << ","
          << eventId << ","
          << component << ","
          << direction << ","
          << linkIdx << ","
          << "tower" << ","
          << i << ","
          << formatApUint18(raw) << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << (unsigned)t.timing << ","
          << (unsigned)t.spike << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << (unsigned)t.energy
          << "\n";
    }
  }
}
// Needed for IP3
void dumpDecodedIP3OutputCSV(
    std::ofstream& out,
    int card,
    unsigned long long eventId,
    ap_uint<576> (&links)[p2rctIP3::N_OUTPUT_LINKS]
) {
  out << "card,event,link_index,object_type,index,raw_hex,"
      << "seedEnergy,clusterEnergy,eta,phi,et5x5,wps,"
      << "timing,spike,satur,brems,spare,"
      << "towerEnergy,hoe,flags,towerPhiGroup,towerEtaIndex\n";

  // link 0: RCT clusters, 64-bit words
  for (int i = 0; i < p2rctIP3::N_CLUSTERS; ++i) {
    int start = i * 64;

    ap_uint<64> raw =
        (ap_uint<64>)links[0].range(start + 63, start);

    FWRctClusterDecoded c = unpackFWRctCluster(raw);

    out << card << ","
        << eventId << ","
        << 0 << ","
        << "rct_cluster" << ","
        << i << ","
        << formatApUint64(raw) << ","
        << (unsigned)c.seedEnergy << ","
        << (unsigned)c.energy << ","
        << (unsigned)c.eta << ","
        << (unsigned)c.phi << ","
        << (unsigned)c.et5x5 << ","
        << (unsigned)c.wps << ","
        << (unsigned)c.timing << ","
        << (unsigned)c.spike << ","
        << (unsigned)c.satur << ","
        << (unsigned)c.brems << ","
        << (unsigned)c.spare << ","
        << "" << ","
        << "" << ","
        << "" << ","
        << "" << ","
        << ""
        << "\n";
  }

  // links 1,2,3: RCT towers, 16-bit words.
  // Each link holds two phi columns:
  // link 1 -> phi 0 and 1
  // link 2 -> phi 2 and 3
  // link 3 -> phi 4 and 5
  for (int linkIdx = 1; linkIdx <= 3; ++linkIdx) {
    int phiA = 2 * (linkIdx - 1);
    int phiB = phiA + 1;

    for (int iEta = 0; iEta < p2rctIP3::N_TOWERS_IN_ETA; ++iEta) {
      int startA = iEta * 16;
      ap_uint<16> rawA =
          (ap_uint<16>)links[linkIdx].range(startA + 15, startA);

      FWRctTowerDecoded tA = unpackFWRctTower(rawA);

      out << card << ","
          << eventId << ","
          << linkIdx << ","
          << "rct_tower" << ","
          << iEta << ","
          << formatApUint16(rawA) << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << (unsigned)tA.energy << ","
          << (unsigned)tA.hoe << ","
          << (unsigned)tA.flags << ","
          << phiA << ","
          << iEta
          << "\n";

      int startB = iEta * 16 + 272;
      ap_uint<16> rawB =
          (ap_uint<16>)links[linkIdx].range(startB + 15, startB);

      FWRctTowerDecoded tB = unpackFWRctTower(rawB);

      out << card << ","
          << eventId << ","
          << linkIdx << ","
          << "rct_tower" << ","
          << iEta + p2rctIP3::N_TOWERS_IN_ETA << ","
          << formatApUint16(rawB) << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << "" << ","
          << (unsigned)tB.energy << ","
          << (unsigned)tB.hoe << ","
          << (unsigned)tB.flags << ","
          << phiB << ","
          << iEta
          << "\n";
    }
  }
}

void dumpDecodedRctClusterLinkCSV(
    std::ofstream& out,
    int card,
    unsigned long long eventId,
    const std::string& component,
    const std::string& direction,
    const ap_uint<576>* links,
    int linkIdx,
    int nClusters
) {
  writeRctClusterCSVHeader(out);

  for (int i = 0; i < nClusters; ++i) {
    int start = i * 64;

    ap_uint<64> raw =
        (ap_uint<64>)links[linkIdx].range(start + 63, start);

    FWRctClusterDecoded c = unpackFWRctCluster(raw);

    out << card << ","
        << eventId << ","
        << component << ","
        << direction << ","
        << linkIdx << ","
        << "rct_cluster" << ","
        << i << ","
        << formatApUint64(raw) << ","
        << (unsigned)c.seedEnergy << ","
        << (unsigned)c.energy << ","
        << (unsigned)c.eta << ","
        << (unsigned)c.phi << ","
        << (unsigned)c.et5x5 << ","
        << (unsigned)c.wps << ","
        << (unsigned)c.timing << ","
        << (unsigned)c.spike << ","
        << (unsigned)c.satur << ","
        << (unsigned)c.brems << ","
        << (unsigned)c.spare
        << "\n";
  }
}

void dumpDecodedHcalTowerLinksCSV(
      std::ofstream& out,
      int card,
      unsigned long long eventId,
      const std::string& component,
      const std::string& direction,
      const ap_uint<576>* links,
      const std::vector<int>& linkIndices,
      int nTowersPerLink
  ) {
    out << "card,event,component,direction,link_index,object_type,index,raw_hex,"
        << "hcalEnergy,fb\n";

    for (int linkIdx : linkIndices) {
      for (int i = 0; i < nTowersPerLink; ++i) {
        int start = i * 16;

        ap_uint<16> raw =
            (ap_uint<16>)links[linkIdx].range(start + 15, start);

        FWHcalTowerDecoded t = unpackFWHcalTower(raw);

        out << card << ","
            << eventId << ","
            << component << ","
            << direction << ","
            << linkIdx << ","
            << "hcal_tower" << ","
            << i << ","
            << formatApUint16(raw) << ","
            << (unsigned)t.energy << ","
            << (unsigned)t.fb
            << "\n";
      }
    }
  }

void dumpRawLinksCSV(std::ofstream& out,
                     int card,
                     unsigned long long eventId,
                     const std::string& component,
                     const std::string& direction,
                     const ap_uint<576>* links,
                     int nLinks,
                     const std::vector<std::string>* sourceLabels = nullptr) {
  out << "card,event,component,direction,link_index_dec,link_index_hex";
  if (sourceLabels) out << ",source";
  out << ",raw_hex\n";

  for (int i = 0; i < nLinks; ++i) {
    out << card << ","
        << eventId << ","
        << component << ","
        << direction << ","
        << i << ","
        << hexIndex(i);

    if (sourceLabels) {
      if (i < (int)sourceLabels->size()) out << "," << (*sourceLabels)[i];
      else out << ",UNKNOWN";
    }

    out << "," << formatApUint576(links[i]) << "\n";
  }
}

void writeRawLinksCSVFileInDir(const std::string& dir,
                               int card,
                               unsigned long long eventId,
                               const std::string& component,
                               const std::string& direction,
                               const ap_uint<576>* links,
                               int nLinks,
                               const std::vector<std::string>* sourceLabels = nullptr) {
  std::string fileName = dir + "/card_" + std::to_string(card)
                       + "_event_" + std::to_string(eventId)
                       + "_" + component + "_" + direction + "_links.csv";

  std::ofstream out(fileName);
  dumpRawLinksCSV(out, card, eventId, component, direction, links, nLinks, sourceLabels);
}

void dumpGenElectronsCSV(
    std::ofstream& out,
    const edm::Event& iEvent,
    const edm::EDGetTokenT<std::vector<reco::GenParticle>>& genParticleToken
) {
  out << "run,lumi,event,"
      << "gen_idx,pdgId,status,"
      << "gen_pt,gen_eta,gen_phi,gen_energy,"
      << "gen_vx,gen_vy,gen_vz,"
      << "gen_ecal_pt,gen_ecal_eta,gen_ecal_phi,"
      << "gen_rct_card,"
      << "gen_crystal_iEta,gen_crystal_iPhi,"
      << "gen_local_iEta,gen_local_iPhi"
      << "\n";

  edm::Handle<std::vector<reco::GenParticle>> genParticles;
  iEvent.getByToken(genParticleToken, genParticles);

  if (!genParticles.isValid()) {
    std::cout << "WARNING: genParticles collection not found. GEN CSV will be empty."
              << std::endl;
    return;
  }

  int nGenParticles = genParticles->size();
  int nGenElectrons = 0;
  int nEtaPreselected = 0;
  int nPropagated = 0;
  int nAssignedToRctCard = 0;

  for (size_t iGen = 0; iGen < genParticles->size(); ++iGen) {

    const reco::GenParticle& p = genParticles->at(iGen);

    const int pdgId = p.pdgId();
    const int absPdgId = std::abs(pdgId);

    if (absPdgId != 11) continue;
    nGenElectrons++;

    // Loose preselection before propagation.
    // This keeps barrel-ish electrons while allowing bending.
    // if (std::abs(p.eta()) > 2.0) continue;
    nEtaPreselected++;

    RawParticle particle(p.p4());

    particle.setVertex(
        p.vertex().x(),
        p.vertex().y(),
        p.vertex().z(),
        0.0
    );

    // CMSSW four-vectors are in GeV.
    particle.setMass(0.000511);

    // PDG convention: e- has pdgId = 11 and charge = -1.
    if (pdgId > 0) {
      particle.setCharge(-1.0);
    }
    else {
      particle.setCharge(1.0);
    }

    const float field_z = 4.0;

    BaseParticlePropagator prop(particle, 0.0, 0.0, field_z);
    prop.propagateToEcalEntrance();

    if (prop.getSuccess() == 0) continue;
    nPropagated++;

    GlobalVector propagated_ecal_position(
        prop.particle().vertex().x(),
        prop.particle().vertex().y(),
        prop.particle().vertex().z()
    );

    p2rctIO::SimpleCaloHit genHit;
    genHit.setPosition(propagated_ecal_position);
    genHit.setEt(p.pt());

    int genRctCard = -1;
    int genCrystalIEta = -999;
    int genCrystalIPhi = -999;
    int genLocalIEta = -999;
    int genLocalIPhi = -999;

    for (int cc = 0; cc < p2rctIO::N_CARDS; ++cc) {
      if (genHit.isInCard(cc)) {
        genRctCard = cc;

        genCrystalIEta = genHit.crystaliEta();
        genCrystalIPhi = genHit.crystaliPhi();

        genLocalIEta = genHit.crystalLocaliEta(cc);
        genLocalIPhi = genHit.crystalLocaliPhi(cc);

        break;
      }
    }

    if (genRctCard >= 0) nAssignedToRctCard++;

    out << iEvent.id().run() << ","
        << iEvent.id().luminosityBlock() << ","
        << iEvent.id().event() << ","
        << iGen << ","
        << pdgId << ","
        << p.status() << ","
        << p.pt() << ","
        << p.eta() << ","
        << p.phi() << ","
        << p.energy() << ","
        << p.vertex().x() << ","
        << p.vertex().y() << ","
        << p.vertex().z() << ","
        << prop.particle().Pt() << ","
        << propagated_ecal_position.eta() << ","
        << propagated_ecal_position.phi() << ","
        << genRctCard << ","
        << genCrystalIEta << ","
        << genCrystalIPhi << ","
        << genLocalIEta << ","
        << genLocalIPhi
        << "\n";
  }

  std::cout << "GEN information for event: " << iEvent.id().event()
            << " | nGenParticles = " << nGenParticles
            << " | nGenElectrons = " << nGenElectrons
            << " | nEtaPreselected = " << nEtaPreselected
            << " | nPropagated = " << nPropagated
            << " | nAssignedToRctCard = " << nAssignedToRctCard
            << std::endl;
}


// Declare the Phase2L1CaloL1RCTEmulator class and its methods

class Phase2L1CaloL1RCTEmulator : public edm::stream::EDProducer<> {
public:
  explicit Phase2L1CaloL1RCTEmulator(const edm::ParameterSet&);
  ~Phase2L1CaloL1RCTEmulator() override = default;

  static void fillDescriptions(edm::ConfigurationDescriptions&);

private:
  void produce(edm::Event&, const edm::EventSetup&) override;

  edm::EDGetTokenT<EcalEBTrigPrimDigiCollection> ecalTPEBToken_;
  edm::EDGetTokenT<edm::SortedCollection<HcalTriggerPrimitiveDigi>> hcalTPToken_;
  edm::EDGetTokenT<std::vector<reco::GenParticle>> genParticleToken_; // for GEN particle

  edm::ESGetToken<CaloTPGTranscoder, CaloTPGRecord> decoderTag_;

  edm::ESGetToken<CaloGeometry, CaloGeometryRecord> caloGeometryTag_;
  const CaloSubdetectorGeometry* ebGeometry;
  const CaloSubdetectorGeometry* hbGeometry;
  edm::ESGetToken<HcalTopology, HcalRecNumberingRecord> hbTopologyTag_;
  const HcalTopology* hcTopology_;
};

//////////////////////////////////////////////////////////////////

// Phase2L1CaloL1RCTEmulator initializer, destructor, and produce methods

Phase2L1CaloL1RCTEmulator::Phase2L1CaloL1RCTEmulator(const edm::ParameterSet& iConfig)
    : ecalTPEBToken_(consumes<EcalEBTrigPrimDigiCollection>(iConfig.getParameter<edm::InputTag>("ecalTPEB"))),
      hcalTPToken_(consumes<edm::SortedCollection<HcalTriggerPrimitiveDigi>>(iConfig.getParameter<edm::InputTag>("hcalTP"))),
      genParticleToken_(consumes<std::vector<reco::GenParticle>>(iConfig.getParameter<edm::InputTag>("genParticles"))),
      decoderTag_(esConsumes<CaloTPGTranscoder, CaloTPGRecord>(edm::ESInputTag("", ""))),
      caloGeometryTag_(esConsumes<CaloGeometry, CaloGeometryRecord>(edm::ESInputTag("", ""))),
      hbTopologyTag_(esConsumes<HcalTopology, HcalRecNumberingRecord>(edm::ESInputTag("", ""))) {
  produces<l1tp2::rctOutputLinkCollection>("LinkOut0");
  produces<l1tp2::rctOutputLinkCollection>("LinkOut1");
  produces<l1tp2::rctOutputLinkCollection>("LinkOut2");
  produces<l1tp2::rctOutputLinkCollection>("LinkOut3");
}

void Phase2L1CaloL1RCTEmulator::produce(edm::Event& iEvent, const edm::EventSetup& iSetup) {
  using namespace edm;

  // Output collections
  std::unique_ptr<l1tp2::rctOutputLinkCollection> link_out0(make_unique<l1tp2::rctOutputLinkCollection>());
  std::unique_ptr<l1tp2::rctOutputLinkCollection> link_out1(make_unique<l1tp2::rctOutputLinkCollection>());
  std::unique_ptr<l1tp2::rctOutputLinkCollection> link_out2(make_unique<l1tp2::rctOutputLinkCollection>());
  std::unique_ptr<l1tp2::rctOutputLinkCollection> link_out3(make_unique<l1tp2::rctOutputLinkCollection>());

  std::cout << "Starting the RCT Emulator..." << std::endl;

  const auto eventId = iEvent.id().event();


  // Detector geometry
  const auto& caloGeometry = iSetup.getData(caloGeometryTag_);
  ebGeometry = caloGeometry.getSubdetectorGeometry(DetId::Ecal, EcalBarrel);
  hbGeometry = caloGeometry.getSubdetectorGeometry(DetId::Hcal, HcalBarrel);

  const auto& hbTopology = iSetup.getData(hbTopologyTag_);
  hcTopology_ = &hbTopology;
  HcalTrigTowerGeometry theTrigTowerGeometry(hcTopology_);

  const auto& decoder = iSetup.getData(decoderTag_);

  //***************************************************//
  // Declare RCT output collections
  //***************************************************//

  auto L1EGXtalClusters = std::make_unique<l1tp2::CaloCrystalClusterCollection>();
  auto L1CaloTowers = std::make_unique<l1tp2::CaloTowerCollection>();

  //***************************************************//
  // Get the ECAL hits
  //***************************************************//
  edm::Handle<EcalEBTrigPrimDigiCollection> pcalohits;
  iEvent.getByToken(ecalTPEBToken_, pcalohits);

  // Initialize array of energies to all 0s
  float crystalEnergies[p2rctIO::N_CARDS][p2rctIO::N_TOWERS_ETA*p2rctIO::CRYSTALS_IN_TOWER_ETA][p2rctIO::N_TOWERS_PHI*p2rctIO::CRYSTALS_IN_TOWER_PHI] = {{{ 0 }}};

  for (const auto& hit : *pcalohits.product()) {
    if (hit.encodedEt() > 0)  // hit.encodedEt() returns an int corresponding to 2x the crystal Et
    {
      // Et is 10 bit, by keeping the ADC saturation Et at 120 GeV it means that you have to multiply by 0.125 (input LSB)
      float et = hit.encodedEt() * 0.125;
      if (et < 0.5) {
        continue;  // Reject hits with < 500 MeV ET
      }

      // std::cout << "pcalohit energy: " << et << std::endl;

      // Get cell coordinates and info
      auto cell = ebGeometry->getGeometry(hit.id());

      p2rctIO::SimpleCaloHit ehit;
      ehit.setPosition(GlobalVector(cell->getPosition().x(), cell->getPosition().y(), cell->getPosition().z()));
      ehit.setEt(et);

      // std::cout << "ehit energy: " << ehit.et() << std::endl;
      // std::cout << "ehit eta: " << ehit.position().eta() << std::endl;
      // std::cout << "ehit phi: " << ehit.position().phi() << std::endl;

      // Find the card that this hit is in
      for(int cc = 0; cc < p2rctIO::N_CARDS; cc++) {
        if (ehit.isInCard(cc)) {

          // Get the crystal iEta and iPhi, relative to the bottom left corner of the card
          int local_iEta = ehit.crystalLocaliEta(cc);
          int local_iPhi = ehit.crystalLocaliPhi(cc);

          // std::cout << "Local iEta: " << local_iEta << std::endl;
          // std::cout << "Local iPhi: " << local_iPhi << std::endl;

          crystalEnergies[cc][local_iEta][local_iPhi] = crystalEnergies[cc][local_iEta][local_iPhi] + ehit.et();

          // std::cout << "crystalEnergies local_iEta+1: " << crystalEnergies[cc][(local_iEta+1)%85][local_iPhi] << std::endl;
          // std::cout << "crystalEnergies (local_iEta, local_iPhi): " << crystalEnergies[cc][local_iEta][local_iPhi] << std::endl;
          // std::cout << "crystalEnergies local_iPhi+1: " << crystalEnergies[cc][local_iEta][(local_iPhi+1)%85] << std::endl;

        }
      }
      // break;
    }
  }

  //***************************************************//
  // Get the HCAL hits
  //***************************************************//
  edm::Handle<edm::SortedCollection<HcalTriggerPrimitiveDigi>> hbhecoll;
  iEvent.getByToken(hcalTPToken_, hbhecoll);

  // Initialize array of energies to all 0s
  //float HCALtowerEnergies[p2rctIO::N_CARDS][p2rctIO::TOWERS_IN_REGION_ETA*p2rctIO::REGIONS_IN_CARD_ETA][p2rctIO::TOWERS_IN_REGION_PHI*p2rctIO::REGIONS_IN_CARD_PHI] = {{{ 0 }}};
  float HCALtowerEnergies[p2rctIO::N_REGIONS_ETA][p2rctIO::N_REGIONS_PHI][p2rctIO::TOWERS_IN_REGION_ETA][p2rctIO::TOWERS_IN_REGION_PHI] = {{{{ 0 }}}};

  for (const auto& hit : *hbhecoll.product()) {
    float et = decoder.hcaletValue(hit.id(), hit.t0());
    // same thing as SOI_compressedEt() in HcalTriggerPrimitiveDigi.h///
    if (et <= 0)
      continue;

    if (!(hcTopology_->validHT(hit.id()))) {
      LogError("Phase2L1CaloL1RCTEmulator")
          << " -- Hcal hit DetID not present in HCAL Geom: " << hit.id() << std::endl;
      throw cms::Exception("Phase2L1CaloL1RCTEmulator");
      continue;
    }
    const std::vector<HcalDetId>& hcId = theTrigTowerGeometry.detIds(hit.id());
    if (hcId.empty()) {
      LogError("Phase2L1CaloL1RCTEmulator") << "Cannot find any HCalDetId corresponding to " << hit.id() << std::endl;
      throw cms::Exception("Phase2L1CaloL1RCTEmulator");
      continue;
    }
    if (hcId[0].subdetId() > 1) {
      continue;
    }
    GlobalVector hcal_tp_position = GlobalVector(0., 0., 0.);
    for (const auto& hcId_i : hcId) {
      if (hcId_i.subdetId() > 1) {
        continue;
      }
      // get the first HCAL TP/ cell
      auto cell = hbGeometry->getGeometry(hcId_i);
      if (cell == nullptr) {
        continue;
      }
      GlobalVector tmpVector = GlobalVector(cell->getPosition().x(), cell->getPosition().y(), cell->getPosition().z());
      hcal_tp_position = tmpVector;

      break;
    }
    p2rctIO::SimpleCaloHit hhit;
    hhit.setPosition(hcal_tp_position);
    hhit.setEt(et);

    int BCP_iEta = hhit.BCPcardiEta();
    int BCP_iPhi = hhit.BCPcardiPhi();
    int iEtaInBCP = hhit.iEtaInBCPcard();
    int iPhiInBCP = hhit.iPhiInBCPcard();

    HCALtowerEnergies[BCP_iEta][BCP_iPhi][iEtaInBCP][iPhiInBCP] = HCALtowerEnergies[BCP_iEta][BCP_iPhi][iEtaInBCP][iPhiInBCP] + hhit.et();

  }

  // Iterate through cells of crystalEnergies and fill a vector of p2rctIO::RCTcardECAL objects

  std::vector<p2rctIO::RCTcardECAL> cardsECAL(p2rctIO::N_CARDS);
  for(int cc=0; cc < p2rctIO::N_CARDS; cc++) {
    for(int iEtaCrystalCard=0; iEtaCrystalCard < p2rctIO::N_TOWERS_ETA*p2rctIO::CRYSTALS_IN_TOWER_ETA; iEtaCrystalCard++) {
      for(int iPhiCrystalCard=0; iPhiCrystalCard < p2rctIO::N_TOWERS_PHI*p2rctIO::CRYSTALS_IN_TOWER_PHI; iPhiCrystalCard++) {
        float thisCrystalEnergy = crystalEnergies[cc][iEtaCrystalCard][iPhiCrystalCard];
        cardsECAL[cc].addHit(thisCrystalEnergy, 0.0, 0, iEtaCrystalCard, iPhiCrystalCard);

        // if (thisCrystalEnergy > 0.0) {
          // std::cout << "Link local_iEta: " << (bitset<576>)cardsECAL[cc].getLink(iEtaCrystalCard/5, iPhiCrystalCard/5).Data() << std::endl;
        // }
      }
    }
  }

  // Iterate through towers of HCALtowerEnergies and fill an array of HCAL links via a BCPcardsHCAL object

  p2rctIO::BCPcardsHCAL cardsHCAL;
  for(int BCPiEta=0; BCPiEta < p2rctIO::N_REGIONS_ETA; BCPiEta++) {
    for(int BCPiPhi=0; BCPiPhi < p2rctIO::N_REGIONS_PHI; BCPiPhi++) {
      for(int iEtaInBCP=0; iEtaInBCP < p2rctIO::TOWERS_IN_REGION_ETA; iEtaInBCP++) {
        for(int iPhiInBCP=0; iPhiInBCP < p2rctIO::TOWERS_IN_REGION_PHI; iPhiInBCP++) {
          float thisTowerEnergy = HCALtowerEnergies[BCPiEta][BCPiPhi][iEtaInBCP][iPhiInBCP];
          cardsHCAL.addHit(thisTowerEnergy, 0, BCPiEta, BCPiPhi, iEtaInBCP, iPhiInBCP);
        }
      }
    }
  }
  
  // std::cout << "Card 0, link (0,0): " << (bitset<576>)cardsECAL[0].getLink(0, 0).Data() << std::endl;
  // std::cout << "Card 23, link (16,5): " << (bitset<576>)cardsECAL[23].getLink(16, 5).Data() << std::endl;

  // Loop through cards
  // const int debugCard = 0;
  
  {
  std::string eventDir = "rct_IO/event_" + std::to_string(eventId);
  ensureDir(eventDir);

  std::ofstream genCSV(
      eventDir + "/event_" + std::to_string(eventId) + "_gen_electrons.csv"
  );

  dumpGenElectronsCSV(
      genCSV,
      iEvent,
      genParticleToken_
  );
  }

  for(int cc=0; cc < p2rctIO::N_CARDS; cc++) {
    DumpDirs dirs = makeDumpDirs(cc, eventId);
    ensureDumpDirs(dirs); 

    std::string prefix = "card_" + std::to_string(cc) + "_";   
    std::ofstream crystalCSV(dirs.crystals + "/" + prefix + "input_crystals.csv");

    dumpCardCrystalCSV(crystalCSV, cc, crystalEnergies[cc]);
    //////////////////////////// IP1 ////////////////////////////

    // Separate out the hits into the 5x6 and 2x6 areas
    std::vector<ap_uint<576>> link_in_SLR3_vec = cardsECAL[cc].getAx6(5, 0);
    std::vector<ap_uint<576>> link_in_SLR2_vec = cardsECAL[cc].getAx6(5, 5);
    std::vector<ap_uint<576>> link_in_SLR1_vec = cardsECAL[cc].getAx6(5, 10);
    std::vector<ap_uint<576>> link_in_SLR0_vec = cardsECAL[cc].getAx6(2, 15);

    ap_uint<576>* link_in_SLR3 = &link_in_SLR3_vec[0];
    ap_uint<576>* link_in_SLR2 = &link_in_SLR2_vec[0];
    ap_uint<576>* link_in_SLR1 = &link_in_SLR1_vec[0];
    ap_uint<576>* link_in_SLR0 = &link_in_SLR0_vec[0];

    // // Zero input test
    // for (size_t i = 0; i < link_in_SLR3_vec.size(); ++i) link_in_SLR3_vec[i] = 0;
    // for (size_t i = 0; i < link_in_SLR2_vec.size(); ++i) link_in_SLR2_vec[i] = 0;
    // for (size_t i = 0; i < link_in_SLR1_vec.size(); ++i) link_in_SLR1_vec[i] = 0;
    // for (size_t i = 0; i < link_in_SLR0_vec.size(); ++i) link_in_SLR0_vec[i] = 0;

    // std::cout << "==================================================" << std::endl;
    // std::cout << "Card " << cc << " : IP1 INPUT LINKS" << std::endl;
    // printLinkVector("SLR3 input", link_in_SLR3_vec);
    // printLinkVector("SLR2 input", link_in_SLR2_vec);
    // printLinkVector("SLR1 input", link_in_SLR1_vec);
    // printLinkVector("SLR0 input", link_in_SLR0_vec);
    // dumpLinkVector(dumpFile, "SLR3_5x6_INPUT", link_in_SLR3_vec);
    // dumpLinkVector(dumpFile, "SLR2_5x6_INPUT", link_in_SLR2_vec);
    // dumpLinkVector(dumpFile, "SLR1_5x6_INPUT", link_in_SLR1_vec);
    // dumpLinkVector(dumpFile, "SLR0_2x6_INPUT", link_in_SLR0_vec);


    // Initialize output links for IP1
    ap_uint<576> link_outIP1_SLR3[p2rctIP1_5x6::N_OUTPUT_LINKS] = {0};
    ap_uint<576> link_outIP1_SLR2[p2rctIP1_5x6::N_OUTPUT_LINKS] = {0};
    ap_uint<576> link_outIP1_SLR1[p2rctIP1_5x6::N_OUTPUT_LINKS] = {0};
    ap_uint<576> link_outIP1_SLR0[p2rctIP1_2x6::N_OUTPUT_LINKS] = {0};

    // Apply IP1 algo_top
    p2rctIP1_5x6::algo_top(link_in_SLR3, link_outIP1_SLR3);
    p2rctIP1_5x6::algo_top(link_in_SLR2, link_outIP1_SLR2);
    p2rctIP1_5x6::algo_top(link_in_SLR1, link_outIP1_SLR1);
    p2rctIP1_2x6::algo_top(link_in_SLR0, link_outIP1_SLR0);
    
    writeRawLinksCSVFileInDir(dirs.inputIP1, cc, eventId, "IP1_SLR3_5x6", "input",
                          link_in_SLR3, static_cast<int>(link_in_SLR3_vec.size()));

    writeRawLinksCSVFileInDir(dirs.inputIP1, cc, eventId, "IP1_SLR2_5x6", "input",
                              link_in_SLR2, static_cast<int>(link_in_SLR2_vec.size()));

    writeRawLinksCSVFileInDir(dirs.inputIP1, cc, eventId, "IP1_SLR1_5x6", "input",
                              link_in_SLR1, static_cast<int>(link_in_SLR1_vec.size()));

    writeRawLinksCSVFileInDir(dirs.inputIP1, cc, eventId, "IP1_SLR0_2x6", "input",
                              link_in_SLR0, static_cast<int>(link_in_SLR0_vec.size()));

    writeRawLinksCSVFileInDir(dirs.outputIP1, cc, eventId, "IP1_SLR3_5x6", "output",
                              link_outIP1_SLR3, p2rctIP1_5x6::N_OUTPUT_LINKS);

    writeRawLinksCSVFileInDir(dirs.outputIP1, cc, eventId, "IP1_SLR2_5x6", "output",
                              link_outIP1_SLR2, p2rctIP1_5x6::N_OUTPUT_LINKS);

    writeRawLinksCSVFileInDir(dirs.outputIP1, cc, eventId, "IP1_SLR1_5x6", "output",
                              link_outIP1_SLR1, p2rctIP1_5x6::N_OUTPUT_LINKS);

    writeRawLinksCSVFileInDir(dirs.outputIP1, cc, eventId, "IP1_SLR0_2x6", "output",
                              link_outIP1_SLR0, p2rctIP1_2x6::N_OUTPUT_LINKS);



    // ------------------------------------------------------------------
    // Write emulator IP1 outputs in the same shape as FW tester outputs
    // ------------------------------------------------------------------

    // Per-SLR CSVs with same columns as FW tester
    {
      std::ofstream csv(dirs.decodedIP1 + "/"  + prefix + "SLR3_emu_decoded.csv");
      writeCSVHeader(csv);
      dumpDecodedIP1CSV(csv, "SLR3", "5x6", 9, 30, link_outIP1_SLR3);
    }

    {
      std::ofstream csv(dirs.decodedIP1 + "/"  + prefix + "SLR2_emu_decoded.csv");
      writeCSVHeader(csv);
      dumpDecodedIP1CSV(csv, "SLR2", "5x6", 9, 30, link_outIP1_SLR2);
    }

    {
      std::ofstream csv(dirs.decodedIP1 + "/"  + prefix + "SLR1_emu_decoded.csv");
      writeCSVHeader(csv);
      dumpDecodedIP1CSV(csv, "SLR1", "5x6", 9, 30, link_outIP1_SLR1);
    }

    {
      std::ofstream csv(dirs.decodedIP1 + "/"  + prefix + "SLR0_emu_decoded.csv");
      writeCSVHeader(csv);
      dumpDecodedIP1CSV(csv, "SLR0", "2x6", 3, 12, link_outIP1_SLR0);
    }
    
    // dumpLinkArray(dumpFile, "SLR3_5x6_OUTPUT", link_outIP1_SLR3);
    // dumpLinkArray(dumpFile, "SLR2_5x6_OUTPUT", link_outIP1_SLR2);
    // dumpLinkArray(dumpFile, "SLR1_5x6_OUTPUT", link_outIP1_SLR1);
    // dumpLinkArray(dumpFile, "SLR0_2x6_OUTPUT", link_outIP1_SLR0);


    // Reorganize links to be input links for IP21
    ap_uint<576> link_inIP21[p2rctIP1_5x6::N_OUTPUT_LINKS*3 + p2rctIP1_2x6::N_OUTPUT_LINKS];
    for(int i=0; i<2; i++) {
      link_inIP21[i*4] = link_outIP1_SLR3[i];
      link_inIP21[i*4 + 1] = link_outIP1_SLR2[i];
      link_inIP21[i*4 + 2] = link_outIP1_SLR1[i];
      link_inIP21[i*4 + 3] = link_outIP1_SLR0[i];
    }

    // Initialize output links for IP21
    ap_uint<576> link_outIP21[p2rctIP21::N_OUTPUT_LINKS];

    // Apply IP21 algo_top (using ss vars from firmware IP21 test bench)
    p2rctIP21::algo_top(link_inIP21, link_outIP21,126, 125, 125, 124, 123, 123, 122, 122, 121, 121, 121, 121, 121, 120, 120, 120, 120, 120, 120, 120, 120, 120, 120, 120, 120);

    std::vector<std::string> ip21Sources = makeIP21InputSources();

    writeRawLinksCSVFileInDir(dirs.inputIP21, cc, eventId, "IP21", "input",
                              link_inIP21,
                              p2rctIP1_5x6::N_OUTPUT_LINKS*3 + p2rctIP1_2x6::N_OUTPUT_LINKS,
                              &ip21Sources);

    // IP21 input: links 0-3 are ecalcluster links.
    // Links 0,1,2 have 9 clusters each. Link 3 has 3 clusters,
    // but decoding 9 is safe if unused words are zero; for cleaner output,
    // write link 3 separately with 3.
    {
      std::ofstream csv(
          dirs.decodedIP21 + "/" + prefix + "IP21_input_clusters_decoded.csv"
      );

      dumpDecodedEcalClusterLinksCSV(
          csv,
          cc,
          eventId,
          "IP21",
          "input",
          link_inIP21,
          {0, 1, 2},
          9
      );
    }

    {
      std::ofstream csv(
          dirs.decodedIP21 + "/" + prefix + "IP21_input_clusters_SLR0_decoded.csv"
      );

      dumpDecodedEcalClusterLinksCSV(
          csv,
          cc,
          eventId,
          "IP21",
          "input",
          link_inIP21,
          {3},
          3
      );
    }

    // IP21 input: links 4-7 are tower links passed through from IP1.
    {
      std::ofstream csv(
          dirs.decodedIP21 + "/" + prefix + "IP21_input_towers_5x6_decoded.csv"
      );

      dumpDecodedTowerLinksCSV(
          csv,
          cc,
          eventId,
          "IP21",
          "input",
          link_inIP21,
          {4, 5, 6},
          30
      );
    }

    // IP21 input: link 7 is SLR0 2x6, 12 towers.
    {
      std::ofstream csv(
          dirs.decodedIP21 + "/" + prefix + "IP21_input_towers_SLR0_decoded.csv"
      );

      dumpDecodedTowerLinksCSV(
          csv,
          cc,
          eventId,
          "IP21",
          "input",
          link_inIP21,
          {7},
          12
      );
    }

    writeRawLinksCSVFileInDir(dirs.outputIP21, cc, eventId, "IP21", "output",
                              link_outIP21, p2rctIP21::N_OUTPUT_LINKS);
    
    // IP21 output link 0: top 9 RCT clusters sent to IP3.
    {
      std::ofstream csv(
          dirs.decodedIP21 + "/" + prefix + "IP21_output_rct_clusters_decoded.csv"
      );

      dumpDecodedRctClusterLinkCSV(
          csv,
          cc,
          eventId,
          "IP21",
          "output",
          link_outIP21,
          0,
          9
      );
    }

    // IP21 output links 1-3: rejected ecalclusters sent to IP22.
    {
      std::ofstream csv(
          dirs.decodedIP21 + "/" + prefix + "IP21_output_rejected_clusters_decoded.csv"
      );

      dumpDecodedEcalClusterLinksCSV(
          csv,
          cc,
          eventId,
          "IP21",
          "output",
          link_outIP21,
          {1, 2, 3},
          9
      );
    }

    // IP21 Output: links 4-6 are 5x6 tower links, 30 towers each.
      {
    std::ofstream csv(
        dirs.decodedIP21 + "/" + prefix + "IP21_output_towers_5x6_decoded.csv"
    );

    dumpDecodedTowerLinksCSV(
        csv,
        cc,
        eventId,
        "IP21",
        "output",
        link_outIP21,
        {4, 5, 6},
        30
    );
  }

  // IP21 output: link 7 is SLR0 2x6, 12 towers.
  {
    std::ofstream csv(
        dirs.decodedIP21 + "/" + prefix + "IP21_output_towers_SLR0_decoded.csv"
    );

    dumpDecodedTowerLinksCSV(
        csv,
        cc,
        eventId,
        "IP21",
        "output",
        link_outIP21,
        {7},
        12
    );
  }
                              

    


    // Initialize output links for IP22
    ap_uint<576> link_outIP22[p2rctIP22::N_OUTPUT_LINKS];

    // Apply IP22 algo_top (link_outIP21 = link_inIP22)
    p2rctIP22::algo_top(link_outIP21, link_outIP22);

    writeRawLinksCSVFileInDir(dirs.inputIP22, cc, eventId, "IP22", "input",
                          link_outIP21, p2rctIP21::N_OUTPUT_LINKS);
    
    // IP22 input link 0: RCT clusters passed through from IP21 to IP3.
    {
      std::ofstream csv(
          dirs.decodedIP22 + "/" + prefix + "IP22_input_rct_clusters_decoded.csv"
      );

      dumpDecodedRctClusterLinkCSV(
          csv,
          cc,
          eventId,
          "IP22",
          "input",
          link_outIP21,
          0,
          9
      );
    }

    // IP22 input links 1-3: rejected ecalclusters from IP21.
    {
      std::ofstream csv(
          dirs.decodedIP22 + "/" + prefix + "IP22_input_rejected_clusters_decoded.csv"
      );

      dumpDecodedEcalClusterLinksCSV(
          csv,
          cc,
          eventId,
          "IP22",
          "input",
          link_outIP21,
          {1, 2, 3},
          9
      );
    }

    // IP22 input links 4-7: tower links from IP21.
    // IP22 input: links 4-6 are 5x6 tower links, 30 towers each.
{
  std::ofstream csv(
      dirs.decodedIP22 + "/" + prefix + "IP22_input_towers_5x6_decoded.csv"
  );

  dumpDecodedTowerLinksCSV(
      csv,
      cc,
      eventId,
      "IP22",
      "input",
      link_outIP21,
      {4, 5, 6},
      30
  );
}

  // IP22 input: link 7 is SLR0 2x6, 12 towers.
  {
    std::ofstream csv(
        dirs.decodedIP22 + "/" + prefix + "IP22_input_towers_SLR0_decoded.csv"
    );

    dumpDecodedTowerLinksCSV(
        csv,
        cc,
        eventId,
        "IP22",
        "input",
        link_outIP21,
        {7},
        12
    );
  }
                        
    

    writeRawLinksCSVFileInDir(dirs.outputIP22, cc, eventId, "IP22", "output",
                              link_outIP22, p2rctIP22::N_OUTPUT_LINKS);

    // IP22 output link 0: same RCT clusters passed through to IP3.
    {
      std::ofstream csv(
          dirs.decodedIP22 + "/" + prefix + "IP22_output_rct_clusters_decoded.csv"
      );

      dumpDecodedRctClusterLinkCSV(
          csv,
          cc,
          eventId,
          "IP22",
          "output",
          link_outIP22,
          0,
          9
      );
    }

    // IP22 output links 1-4: ECAL towers sent to IP3.
    {
      std::ofstream csv(
          dirs.decodedIP22 + "/" + prefix + "IP22_output_towers_decoded.csv"
      );

      dumpDecodedTowerLinksCSV(
          csv,
          cc,
          eventId,
          "IP22",
          "output",
          link_outIP22,
          {1, 2, 3},
          30
      );
    }

    // IP22 output link 4: SLR0 has only 12 towers.
    {
      std::ofstream csv(
          dirs.decodedIP22 + "/" + prefix + "IP22_output_towers_SLR0_decoded.csv"
      );

      dumpDecodedTowerLinksCSV(
          csv,
          cc,
          eventId,
          "IP22",
          "output",
          link_outIP22,
          {4},
          12
      );
    }


    // Append HCAL links to link_outIP22 to form link_inIP3
    ap_uint<576> link_inIP3[p2rctIP3::N_INPUT_LINKS];
    // IP22 output links
    for(int i=0; i<p2rctIP22::N_OUTPUT_LINKS; i++) {
      link_inIP3[i] = link_outIP22[i];
    }
    // HCAL links
    bool secondhalfstarts = (((cc + 3) % 4) > 1); //True for cards 0,3,4,7,etc.
    std::cout << "Card " << cc
          << " uses HCAL mapping: "
          << (secondhalfstarts ? "HCALsecondhalfstarts" : "default")
          << std::endl;

    int BCPiPhiLow = (3*(cc / 2)) / 2;
    int BCPiPhiHigh = BCPiPhiLow + 1;
    if((cc % 2) == 1) {
      // Positive eta
      int BCPiEtaLow = 2;
      int BCPiEtaHigh = 3;

      if (!secondhalfstarts) {
        link_inIP3[5] = cardsHCAL.getLink(BCPiEtaLow,BCPiPhiLow).Data();
        link_inIP3[6] = cardsHCAL.getLink(BCPiEtaHigh,BCPiPhiLow).Data();
        link_inIP3[7] = cardsHCAL.getLink(BCPiEtaLow,BCPiPhiHigh).Data();
        link_inIP3[8] = cardsHCAL.getLink(BCPiEtaHigh,BCPiPhiHigh).Data();
      }
      else {
        link_inIP3[5] = cardsHCAL.getLink(BCPiEtaLow,BCPiPhiHigh).Data();
        link_inIP3[6] = cardsHCAL.getLink(BCPiEtaHigh,BCPiPhiHigh).Data();
        link_inIP3[7] = cardsHCAL.getLink(BCPiEtaLow,BCPiPhiLow).Data();
        link_inIP3[8] = cardsHCAL.getLink(BCPiEtaHigh,BCPiPhiLow).Data();
      }
    }
    else {
      // Negative eta
      int BCPiEtaLow = 0;
      int BCPiEtaHigh = 1;

      if (!secondhalfstarts) {
        link_inIP3[5] = cardsHCAL.getLink(BCPiEtaHigh,BCPiPhiHigh).Data();
        link_inIP3[6] = cardsHCAL.getLink(BCPiEtaLow,BCPiPhiHigh).Data();
        link_inIP3[7] = cardsHCAL.getLink(BCPiEtaHigh,BCPiPhiLow).Data();
        link_inIP3[8] = cardsHCAL.getLink(BCPiEtaLow,BCPiPhiLow).Data();
      }
      else {
        link_inIP3[5] = cardsHCAL.getLink(BCPiEtaHigh,BCPiPhiLow).Data();
        link_inIP3[6] = cardsHCAL.getLink(BCPiEtaLow,BCPiPhiLow).Data();
        link_inIP3[7] = cardsHCAL.getLink(BCPiEtaHigh,BCPiPhiHigh).Data();
        link_inIP3[8] = cardsHCAL.getLink(BCPiEtaLow,BCPiPhiHigh).Data();
      }
    }

    // Initialize output links for IP3
    ap_uint<576> link_outIP3[p2rctIP3::N_OUTPUT_LINKS];

    // Apply IP3 algo_top, or algo_top_HCALsecondhalfstarts
    if (!secondhalfstarts) {
      p2rctIP3::algo_top(link_inIP3, link_outIP3);
    }
    else {
      p2rctIP3::algo_top_HCALsecondhalfstarts(link_inIP3, link_outIP3);
    }

    // // Print outputs for comparison purposes
    // std::cout << "------------------------------" << std::endl;
    // std::cout << "New emulator RCT outputs of card: " << cc << std::endl;

    // // Print output clusters
    // std::cout << "Clusters:" << std::endl;
    // p2rctIO::printIP3OutputClusters(link_outIP3[0]);

    // // Print towers
    // std::cout << "Tower iPhi 0 and 1:" << std::endl;
    // p2rctIO::printIP3OutputTowers(link_outIP3[1]);
    // std::cout << "Tower iPhi 2 and 3:" << std::endl;
    // p2rctIO::printIP3OutputTowers(link_outIP3[2]);
    // std::cout << "Tower iPhi 4 and 5:" << std::endl;
    // p2rctIO::printIP3OutputTowers(link_outIP3[3]);

    // Move outputs into output vectors
    link_out0->push_back(link_outIP3[0]);
    link_out1->push_back(link_outIP3[1]);
    link_out2->push_back(link_outIP3[2]);
    link_out3->push_back(link_outIP3[3]);

    writeRawLinksCSVFileInDir(dirs.inputIP3, cc, eventId, "IP3", "input",
                          link_inIP3, p2rctIP3::N_INPUT_LINKS);
    
    // IP3 input link 0: RCT clusters.
    {
      std::ofstream csv(
          dirs.decodedIP3 + "/" + prefix + "IP3_input_rct_clusters_decoded.csv"
      );

      dumpDecodedRctClusterLinkCSV(
          csv,
          cc,
          eventId,
          "IP3",
          "input",
          link_inIP3,
          0,
          9
      );
    }

    // IP3 input links 1-3: ECAL 5x6 towers.
    {
      std::ofstream csv(
          dirs.decodedIP3 + "/" + prefix + "IP3_input_ecal_towers_5x6_decoded.csv"
      );

      dumpDecodedTowerLinksCSV(
          csv,
          cc,
          eventId,
          "IP3",
          "input",
          link_inIP3,
          {1, 2, 3},
          30
      );
    }

    // IP3 input link 4: ECAL SLR0 2x6 towers.
    {
      std::ofstream csv(
          dirs.decodedIP3 + "/" + prefix + "IP3_input_ecal_towers_SLR0_decoded.csv"
      );

      dumpDecodedTowerLinksCSV(
          csv,
          cc,
          eventId,
          "IP3",
          "input",
          link_inIP3,
          {4},
          12
      );
    }

    // IP3 input links 5-8: HCAL towers, 16-bit.
    {
      std::ofstream csv(
          dirs.decodedIP3 + "/" + prefix + "IP3_input_hcal_towers_decoded.csv"
      );

      dumpDecodedHcalTowerLinksCSV(
          csv,
          cc,
          eventId,
          "IP3",
          "input",
          link_inIP3,
          {5, 6, 7, 8},
          32
      );
    }


    writeRawLinksCSVFileInDir(dirs.outputIP3, cc, eventId, "IP3", "output",
                          link_outIP3, p2rctIP3::N_OUTPUT_LINKS);

    {
    std::ofstream csv(
        dirs.decodedIP3 + "/" + prefix + "IP3_output_decoded.csv"
    );

    dumpDecodedIP3OutputCSV(csv, cc, eventId, link_outIP3);
  }
  // dumpFile.close();
  crystalCSV.close();

  }

  iEvent.put(std::move(link_out0), "LinkOut0");
  iEvent.put(std::move(link_out1), "LinkOut1");
  iEvent.put(std::move(link_out2), "LinkOut2");
  iEvent.put(std::move(link_out3), "LinkOut3");
}

//////////////////////////////////////////////////////////////////////////

void Phase2L1CaloL1RCTEmulator::fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
  // l1tPhase2L1CaloL1RCTEmulator
  edm::ParameterSetDescription desc;
  desc.add<edm::InputTag>("ecalTPEB", edm::InputTag("simEcalEBTriggerPrimitiveDigis"));
  desc.add<edm::InputTag>("hcalTP", edm::InputTag("simHcalTriggerPrimitiveDigis"));
  desc.add<edm::InputTag>("genParticles", edm::InputTag("genParticles", "", "HLT"));
  {
    edm::ParameterSetDescription psd0;
    psd0.add<std::vector<double>>("etaBins",
                                  {
                                      0.087,
                                      0.174,
                                      0.261,
                                      0.348,
                                      0.435,
                                      0.522,
                                      0.609,
                                      0.696,
                                      0.783,
                                      0.87,
                                      0.957,
                                      1.044,
                                      1.131,
                                      1.218,
                                      1.305,
                                      1.392,
                                      1.479,
                                  });
    psd0.add<std::vector<double>>("ptBins",
                                  {
                                      12,
                                      20,
                                      30,
                                      40,
                                      55,
                                      90,
                                      1000000.0,
                                  });
    psd0.add<std::vector<double>>("scale",
                                  {
                                      1.298,  1.287,
                                      1.309,  1.298,
                                      1.309,  1.309,
                                      1.309,  1.298,
                                      1.309,  1.298,
                                      1.309,  1.309,
                                      1.309,  1.32,
                                      1.309,  1.32,
                                      1.309,  1.1742,
                                      1.1639, 1.1639,
                                      1.1639, 1.1639,
                                      1.1639, 1.1639,
                                      1.1742, 1.1742,
                                      1.1639, 1.1639,
                                      1.1742, 1.1639,
                                      1.1639, 1.1742,
                                      1.1742, 1.1536000000000002,
                                      1.11,   1.11,
                                      1.11,   1.11,
                                      1.11,   1.11,
                                      1.11,   1.11,
                                      1.11,   1.11,
                                      1.11,   1.11,
                                      1.11,   1.11,
                                      1.11,   1.11,
                                      1.1,    1.09,
                                      1.09,   1.09,
                                      1.09,   1.09,
                                      1.09,   1.09,
                                      1.09,   1.09,
                                      1.09,   1.09,
                                      1.09,   1.09,
                                      1.09,   1.09,
                                      1.09,   1.09,
                                      1.07,   1.07,
                                      1.07,   1.07,
                                      1.07,   1.07,
                                      1.07,   1.08,
                                      1.07,   1.07,
                                      1.08,   1.08,
                                      1.07,   1.08,
                                      1.08,   1.08,
                                      1.08,   1.06,
                                      1.06,   1.06,
                                      1.06,   1.05,
                                      1.05,   1.06,
                                      1.06,   1.06,
                                      1.06,   1.06,
                                      1.06,   1.06,
                                      1.06,   1.06,
                                      1.06,   1.06,
                                      1.04,   1.04,
                                      1.04,   1.04,
                                      1.05,   1.04,
                                      1.05,   1.05,
                                      1.05,   1.05,
                                      1.05,   1.05,
                                      1.05,   1.05,
                                      1.05,   1.05,
                                      1.05,
                                  });
    desc.add<edm::ParameterSetDescription>("calib", psd0);
  }
  descriptions.addWithDefaultLabel(desc);
}

//define this as a plug-in
DEFINE_FWK_MODULE(Phase2L1CaloL1RCTEmulator);
