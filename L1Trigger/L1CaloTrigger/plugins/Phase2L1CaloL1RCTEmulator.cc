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
  std::string textIP1;
};

DumpDirs makeDumpDirs(int card, unsigned long long eventId) {
  DumpDirs d;

  d.base     = "rct_dumps/card_" + std::to_string(card) + "_event_" + std::to_string(eventId);

  d.input    = d.base + "/input";
  d.output   = d.base + "/output";
  d.decoded  = d.base + "/decoded";
  d.text     = d.base + "/text";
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
  d.textIP1    = d.text + "/IP1";

  return d;
}

void ensureDumpDirs(const DumpDirs& d) {
  ensureDir(d.base);

  ensureDir(d.input);
  ensureDir(d.output);
  ensureDir(d.decoded);
  ensureDir(d.text);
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
  ensureDir(d.textIP1);
}



// This prints each 576-bit link in hex, which is much more readable than dumping 576 bits.
template <int N>
void printLinkArray(const std::string& label, ap_uint<576> (&links)[N]) {
  std::cout << label << " (" << N << " links)" << std::endl;
  for (int i = 0; i < N; ++i) {
    std::cout << "  [" << i << "] = " << links[i].to_string(16) << std::endl;
  }
}

void printLinkVector(const std::string& label, const std::vector<ap_uint<576>>& links) {
  std::cout << label << " (" << links.size() << " links)" << std::endl;
  for (size_t i = 0; i < links.size(); ++i) {
    std::cout << "  [" << i << "] = " << links[i].to_string(16) << std::endl;
  }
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


void dumpLinkVector(std::ofstream& out, const std::string& title,
                    const std::vector<ap_uint<576>>& links) {
  out << title << "\n";
  for (size_t i = 0; i < links.size(); ++i) {
    out << "link_in[" << hexIndex(i) << "]: "
        << formatApUint576(links[i]) << "\n";
  }
  out << "\n";
}

template <int N>
void dumpLinkArray(std::ofstream& out, const std::string& title,
                   ap_uint<576> (&links)[N], const std::string& base = "link_out") {
  out << title << "\n";
  for (int i = 0; i < N; ++i) {
    out << base << "[" << hexIndex(i) << "]: "
        << formatApUint576(links[i]) << "\n";
  }
  out << "\n";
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

FWTowerDecoded unpackFWTower(ap_uint<18> word) {
  FWTowerDecoded t;
  t.energy = word.range(11, 0);
  t.timing = word.range(16, 12);
  t.spike  = word.range(17, 17);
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

void writeFWStyleCSVHeader(std::ofstream& out) {
  out << "slr,block_type,object_type,index,raw_hex,"
      << "seedEnergy,clusterEnergy,eta,phi,et5x5,et2x5,"
      << "timing,spike,satur,brems,spare,towerEnergy\n";
}

void dumpDecodedIP1CSV_FWStyle(std::ofstream& out,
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


void printClusterDetailedToFile(std::ofstream& out, int idx, ap_uint<64> raw, const FWClusterDecoded& c) {
  out << "  cluster[" << idx << "]"
      << " raw=" << formatApUint64(raw)
      << " seedEnergy=" << c.seedEnergy
      << " energy=" << c.energy
      << " eta=" << c.eta
      << " phi=" << c.phi
      << " et5x5=" << c.et5x5
      << " et2x5=" << c.et2x5
      << " timing=" << c.timing
      << " spike=" << c.spike
      << " satur=" << c.satur
      << " brems=" << c.brems
      << " spare=" << c.spare
      << "\n";
}

void printTowerDetailedToFile(std::ofstream& out, int idx, ap_uint<18> raw, const FWTowerDecoded& t) {
  out << "  tower[" << idx << "]"
      << " raw=" << formatApUint18(raw)
      << " energy=" << t.energy
      << " timing=" << t.timing
      << " spike=" << t.spike
      << "\n";
}

bool isNonZeroCluster(const FWClusterDecoded& c) {
  return (c.seedEnergy != 0) || (c.energy != 0) || (c.et5x5 != 0) ||
         (c.et2x5 != 0) || (c.timing != 0) || (c.spike != 0) ||
         (c.satur != 0) || (c.brems != 0) || (c.spare != 0);
}

bool isNonZeroTower(const FWTowerDecoded& t) {
  return (t.energy != 0) || (t.timing != 0) || (t.spike != 0);
}

void dumpRawOutputsFWStyle(std::ofstream& out,
                           const std::string& sectionName,
                           bool is5x6,
                           ap_uint<576> (&links)[2]) {
  out << "========================================\n";
  out << sectionName << "\n";

  out << "raw outputs\n";
  for (int i = 0; i < 2; ++i) {
    out << "link_out[" << hexIndex(i) << "]: " << formatApUint576(links[i]) << "\n";
  }

  if (is5x6) {
    out << "decoded FW clusters (9)\n";
    for (int i = 0; i < 9; ++i) {
      int start = i * 64;
      ap_uint<64> raw = (ap_uint<64>)links[0].range(start + 63, start);
      FWClusterDecoded c = unpackFWCluster(raw);
      printClusterDetailedToFile(out, i, raw, c);
    }

    out << "decoded FW towers (30)\n";
    for (int i = 0; i < 30; ++i) {
      int start = i * 18;
      ap_uint<18> raw = (ap_uint<18>)links[1].range(start + 17, start);
      FWTowerDecoded t = unpackFWTower(raw);
      printTowerDetailedToFile(out, i, raw, t);
    }

    out << "nonzero FW clusters summary\n";
    bool found_cluster = false;
    for (int i = 0; i < 9; ++i) {
      int start = i * 64;
      ap_uint<64> raw = (ap_uint<64>)links[0].range(start + 63, start);
      FWClusterDecoded c = unpackFWCluster(raw);
      if (isNonZeroCluster(c)) {
        found_cluster = true;
        printClusterDetailedToFile(out, i, raw, c);
      }
    }
    if (!found_cluster) out << "  none\n";

    out << "nonzero FW towers summary\n";
    bool found_tower = false;
    for (int i = 0; i < 30; ++i) {
      int start = i * 18;
      ap_uint<18> raw = (ap_uint<18>)links[1].range(start + 17, start);
      FWTowerDecoded t = unpackFWTower(raw);
      if (isNonZeroTower(t)) {
        found_tower = true;
        printTowerDetailedToFile(out, i, raw, t);
      }
    }
    if (!found_tower) out << "  none\n";
  } else {
    out << "decoded FW clusters (3)\n";
    for (int i = 0; i < 3; ++i) {
      int start = i * 64;
      ap_uint<64> raw = (ap_uint<64>)links[0].range(start + 63, start);
      FWClusterDecoded c = unpackFWCluster(raw);
      printClusterDetailedToFile(out, i, raw, c);
    }

    out << "decoded FW towers (12)\n";
    for (int i = 0; i < 12; ++i) {
      int start = i * 18;
      ap_uint<18> raw = (ap_uint<18>)links[1].range(start + 17, start);
      FWTowerDecoded t = unpackFWTower(raw);
      printTowerDetailedToFile(out, i, raw, t);
    }

    out << "nonzero FW clusters summary\n";
    bool found_cluster = false;
    for (int i = 0; i < 3; ++i) {
      int start = i * 64;
      ap_uint<64> raw = (ap_uint<64>)links[0].range(start + 63, start);
      FWClusterDecoded c = unpackFWCluster(raw);
      if (isNonZeroCluster(c)) {
        found_cluster = true;
        printClusterDetailedToFile(out, i, raw, c);
      }
    }
    if (!found_cluster) out << "  none\n";

    out << "nonzero FW towers summary\n";
    bool found_tower = false;
    for (int i = 0; i < 12; ++i) {
      int start = i * 18;
      ap_uint<18> raw = (ap_uint<18>)links[1].range(start + 17, start);
      FWTowerDecoded t = unpackFWTower(raw);
      if (isNonZeroTower(t)) {
        found_tower = true;
        printTowerDetailedToFile(out, i, raw, t);
      }
    }
    if (!found_tower) out << "  none\n";
  }

  out << "\n";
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
  const int debugCard = 0;
  
  for(int cc=0; cc < p2rctIO::N_CARDS; cc++) {
    if (cc != debugCard) continue;
    DumpDirs dirs = makeDumpDirs(cc, eventId);
    ensureDumpDirs(dirs); 

    std::string prefix = "card_" + std::to_string(cc) + "_event_" + std::to_string(eventId) + "_";
    std::ofstream dumpFile(dirs.textIP1 + "/card_" + std::to_string(cc) +
                       "_event_" + std::to_string(eventId) + "_ip1_io.txt");
    

    std::ofstream crystalCSV(dirs.crystals + "/card_" + std::to_string(cc) +
                         "_event_" + std::to_string(eventId) + "_input_crystals.csv");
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

    std::cout << "==================================================" << std::endl;
    std::cout << "Card " << cc << " : IP1 INPUT LINKS" << std::endl;
    printLinkVector("SLR3 input", link_in_SLR3_vec);
    printLinkVector("SLR2 input", link_in_SLR2_vec);
    printLinkVector("SLR1 input", link_in_SLR1_vec);
    printLinkVector("SLR0 input", link_in_SLR0_vec);
    dumpLinkVector(dumpFile, "SLR3_5x6_INPUT", link_in_SLR3_vec);
    dumpLinkVector(dumpFile, "SLR2_5x6_INPUT", link_in_SLR2_vec);
    dumpLinkVector(dumpFile, "SLR1_5x6_INPUT", link_in_SLR1_vec);
    dumpLinkVector(dumpFile, "SLR0_2x6_INPUT", link_in_SLR0_vec);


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
      writeFWStyleCSVHeader(csv);
      dumpDecodedIP1CSV_FWStyle(csv, "SLR3", "5x6", 9, 30, link_outIP1_SLR3);
    }

    {
      std::ofstream csv(dirs.decodedIP1 + "/"  + prefix + "SLR2_emu_decoded.csv");
      writeFWStyleCSVHeader(csv);
      dumpDecodedIP1CSV_FWStyle(csv, "SLR2", "5x6", 9, 30, link_outIP1_SLR2);
    }

    {
      std::ofstream csv(dirs.decodedIP1 + "/"  + prefix + "SLR1_emu_decoded.csv");
      writeFWStyleCSVHeader(csv);
      dumpDecodedIP1CSV_FWStyle(csv, "SLR1", "5x6", 9, 30, link_outIP1_SLR1);
    }

    {
      std::ofstream csv(dirs.decodedIP1 + "/"  + prefix + "SLR0_emu_decoded.csv");
      writeFWStyleCSVHeader(csv);
      dumpDecodedIP1CSV_FWStyle(csv, "SLR0", "2x6", 3, 12, link_outIP1_SLR0);
    }

    // One text file with FW-tester-like output formatting
    {
      std::ofstream txt(dirs.textIP1 + "/" + prefix + "ip1_emulator_fwstyle.txt");
      dumpRawOutputsFWStyle(txt, "SLR3_5x6_OUTPUT", true,  link_outIP1_SLR3);
      dumpRawOutputsFWStyle(txt, "SLR2_5x6_OUTPUT", true,  link_outIP1_SLR2);
      dumpRawOutputsFWStyle(txt, "SLR1_5x6_OUTPUT", true,  link_outIP1_SLR1);
      dumpRawOutputsFWStyle(txt, "SLR0_2x6_OUTPUT", false, link_outIP1_SLR0);
    }

    std::cout << "Card " << cc << " : IP1 OUTPUT LINKS" << std::endl;
    printLinkArray("SLR3 output", link_outIP1_SLR3);
    printLinkArray("SLR2 output", link_outIP1_SLR2);
    printLinkArray("SLR1 output", link_outIP1_SLR1);
    printLinkArray("SLR0 output", link_outIP1_SLR0);
    
    dumpLinkArray(dumpFile, "SLR3_5x6_OUTPUT", link_outIP1_SLR3);
    dumpLinkArray(dumpFile, "SLR2_5x6_OUTPUT", link_outIP1_SLR2);
    dumpLinkArray(dumpFile, "SLR1_5x6_OUTPUT", link_outIP1_SLR1);
    dumpLinkArray(dumpFile, "SLR0_2x6_OUTPUT", link_outIP1_SLR0);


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

    writeRawLinksCSVFileInDir(dirs.outputIP21, cc, eventId, "IP21", "output",
                              link_outIP21, p2rctIP21::N_OUTPUT_LINKS);



    // Initialize output links for IP22
    ap_uint<576> link_outIP22[p2rctIP22::N_OUTPUT_LINKS];

    // Apply IP22 algo_top (link_outIP21 = link_inIP22)
    p2rctIP22::algo_top(link_outIP21, link_outIP22);

    writeRawLinksCSVFileInDir(dirs.inputIP22, cc, eventId, "IP22", "input",
                          link_outIP21, p2rctIP21::N_OUTPUT_LINKS);

    writeRawLinksCSVFileInDir(dirs.outputIP22, cc, eventId, "IP22", "output",
                              link_outIP22, p2rctIP22::N_OUTPUT_LINKS);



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

    writeRawLinksCSVFileInDir(dirs.outputIP3, cc, eventId, "IP3", "output",
                          link_outIP3, p2rctIP3::N_OUTPUT_LINKS);
  
  dumpFile.close();
  crystalCSV.close();

  break;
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
