/*
 * Copyright (C) 2017 CAMELab
 *
 * This file is part of SimpleSSD.
 *
 * SimpleSSD is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * SimpleSSD is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with SimpleSSD.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef __ICL_ICL__
#define __ICL_ICL__

#include "dram/abstract_dram.hh"
#include "ftl/ftl.hh"
#include "icl/abstract_cache.hh"
#include "util/simplessd.hh"
#include "icl/global_point.hh"


namespace SimpleSSD {

namespace ICL {

class ICL : public StatObject {
 private:
  FTL::FTL *pFTL;
  DRAM::AbstractDRAM *pDRAM;

  ConfigReader &conf;
  AbstractCache *pCache;

  uint64_t totalLogicalPages;
  uint32_t logicalPageSize;
  struct FeatureSet {
    long long reuseDistance;  // Reuse distance
    uint64_t frequency;      // Frequency of the address
    uint64_t recency;        // Recency value
    float period;  
    uint64_t size;   
    uint64_t accessCount;    
    uint64_t CurrentRequest; 
    uint64_t CurrentICL; 
    bool ReadWriteFlag; 
    bool label;     // Period value
    // Add other features as needed
};
struct  {
  size_t predictionHits = 0;
   size_t predictionMisses = 0;
    size_t truePositives = 0;
    size_t trueNegatives = 0;
    size_t falsePositives = 0;
    size_t falseNegatives = 0;
     size_t totalRequests = 0;
} PredictionStats;
struct {
   uint32_t totalRequestedPredictions;
   uint32_t totalTruePredictions;
   uint32_t totalHistoryBasedTruePredictions;



} deadpagePredictions;
  //std::deque<uint64_t> accessQueueSlidingWindow;
  std::unordered_map<uint64_t, int> lpnFrequency;

  std::unordered_map<long long int, uint32_t> ReuseDistanceMap;
  std::unordered_map<uint64_t, uint64_t> lastAccessPosition; // Tracks last access index for each address
  std::unordered_map<uint64_t, std::pair<uint64_t, uint64_t>> MinMaxReuseDistance; // Min/Max reuse distance
std::unordered_map<uint64_t, std::vector<uint64_t>> allReuseDistances;
std::unordered_map<uint64_t, std::vector<FeatureSet>> addressFeatures;
//extern std::unordered_map<uint64_t, FeatureSet> addressDistanceMapForReuse;
uint64_t requestClassificationCount[7]; // 0 total no of req, dead on ariival, bypassed,  totalBypass
std::unordered_map<uint64_t, uint32_t> lastAccessBucket;
 std::map<std::string, uint32_t> bucketTransitionCount;
    std::list<std::pair<uint64_t, uint64_t>> sequenceList;
std::unordered_map<uint32_t, uint32_t> ReadCountPerBucket;
std::unordered_map<uint32_t, uint32_t> WriteCountPerBucket;
std::unordered_map<uint64_t, uint32_t> accessCountBucket;
std::deque<uint64_t> accessQueueSlidingWindow;
std::unordered_map<uint64_t, uint64_t> lastAccessDP; 
std::unordered_map<uint64_t, std::vector<float>> addressToFeatureMap;
std::unordered_map<uint64_t, int> addressFrequencyMap; 
std::string trainingFilePath;
std::unordered_map<uint64_t, std::pair<int, std::list<uint64_t>::iterator>> addressFreqMap;
std::list<uint64_t> recencyList;
std::vector<uint64_t> addressHistory;
//
    // Hash map to store address and corresponding iterator in the list
    std::unordered_map<uint64_t, std::list<std::pair<uint64_t, uint64_t>>::iterator> addressMap;
unordered_map<uint64_t, uint64_t> lastAccess; 
 public:
  ICL(ConfigReader &);
  ~ICL();
 void  InitializeTrainingFilePath(const std::string& externalFileName);
    long long computeReuseDistance(uint64_t address, uint64_t sequenceNumber);
 void FeatureEngineeringAndTraining(uint64_t address, uint64_t size, bool isWrite, uint64_t requestCounter);
 void updateSlidingFrequency(uint64_t address);
std::vector<float> extractFeatureVector(uint64_t address, uint64_t size, bool isWrite, uint64_t requestCounter);
void TrainFeatureToFile(uint64_t address, uint64_t size, bool isWrite, uint64_t requestCounter);
    void TestPrediction(uint64_t address, uint64_t size, bool isWrite, uint64_t requestCounter);
  void  PrintPredictionStats();
 void FlushFeatureMapToFile();
 void evaluateOnoptimalResults();
 void evaluateModelOnSingleFile(const std::string& filePath);
size_t optimalDeadCheck(uint64_t address);
 void writeToCacheMimic(uint64_t &);
  void read(Request &, uint64_t &);
  void write(Request &, uint64_t &);

  void flush(LPNRange &, uint64_t &);
  void trim(LPNRange &, uint64_t &);
  void format(LPNRange &, uint64_t &);
  bool extractFeatures(uint64_t,uint64_t,bool);
  uint32_t getlpnFrequency(uint64_t);
  float getPeriodValue(uint32_t , uint32_t );
void handleMLCodeGeneration();
void printStatsML(iofeatures);
void printReuseDistanceMap();
void updateReuseDistance(iofeatures iorequest);
bool processAddress(iofeatures);
void precessBucketStats(uint32_t, uint64_t);
    void printReuseDistanceStats();
    void computerCDF();
    long long getNewReuseDistance(uint64_t, uint64_t);

  void getLPNInfo(uint64_t &, uint32_t &);
  uint64_t getUsedPageCount(uint64_t, uint64_t);

  void getStatList(std::vector<Stats> &, std::string) override;
  void getStatValues(std::vector<double> &) override;
  void resetStatValues() override;
};

}  // namespace ICL

}  // namespace SimpleSSD

#endif
