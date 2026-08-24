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

#ifndef __ICL_GENERIC_CACHE__
#define __ICL_GENERIC_CACHE__

#include <functional>
#include <random>
#include <vector>
#include <set>
#include<unordered_set>
#include "icl/abstract_cache.hh"
//#include "/home/waqar/MLCache/ESL/SimpleSSD-Standalone-BACKUP/simplessd/icl/global_point.hh"
#include <algorithm>
#include <deque>
namespace SimpleSSD {

namespace ICL {

class GenericCache : public AbstractCache {
 private:
  const uint32_t superPageSize;
  const uint32_t parallelIO;
  uint32_t lineCountInSuperPage;
  uint32_t lineCountInMaxIO;
  uint32_t lineSize;
  uint32_t setSize;
  uint32_t waySize;
  uint32_t ghostWaySize;
  uint64_t lastWriteToFTLTick;

  const uint32_t prefetchIOCount;
  const float prefetchIORatio;

  const bool useReadCaching;
  const bool useWriteCaching;
  const bool useReadPrefetch;

  bool bSuperPage;

  struct SequentialDetect {
    bool enabled;
    Request lastRequest;
    uint32_t hitCounter;
    uint32_t accessCounter;

    SequentialDetect() : enabled(false), hitCounter(0), accessCounter(0) {
      lastRequest.reqID = 1;
    }
  } readDetect;

struct EvictionRecord {
    uint64_t tag;
    uint64_t recency;
    uint64_t lifetimeLatency;
    uint64_t frequency;
    uint32_t accessCount;
    uint32_t lifeTimeAccess;
    EvictionRecord():tag(0),recency(0),lifetimeLatency(0),frequency(0),accessCount(0),lifeTimeAccess(0){}

    // Constructor
    
};

  uint64_t prefetchTrigger;
  uint64_t lastPrefetched;
  
  PREFETCH_MODE prefetchMode;
  EVICT_MODE evictMode;
  EVICT_POLICY policy;
  EVICT_POLICY policyAtGc;
  std::function<uint32_t(uint32_t, uint64_t &)> evictFunction;
  std::function<uint32_t(uint32_t, uint64_t &)> evictFunction1;

  std::function<Line *(Line *, Line *)> compareFunction;
    std::function<Line *(Line *, Line *)> compareFunction1;

  std::random_device rd;
  std::mt19937 gen;
  std::uniform_int_distribution<uint32_t> dist;

  std::vector<Line *> cacheData;
  std::vector<Line **> evictData;
  std::vector<Line *> ghostCacheData;
  std::vector<Line **> ghostEvictData;
  std:: vector<int>VectorArray[5];
  std::vector<uint64_t>EvictedVectorMap;
std::unordered_map<uint64_t, int> addressFrequency;
std::unordered_map<uint64_t, uint64_t> tagClassMap;
std::unordered_map<uint64_t, uint64_t> lifeTimeAccessMap; // this map will give the last iclCount of each LPN
std::unordered_map<uint64_t, uint64_t> LifeTimeDistanceMap; // this map will give the last iclCount of each LPN
std::unordered_map<uint64_t, uint32_t> pageEvictionsStatsMap;
std::unordered_map<uint64_t, long long int> EvictionReuseBucket;
std::unordered_map<uint64_t, long long int> ReuseDistanceMapInCache;
std::map<uint64_t, uint64_t> activeAddresses2;
std::unordered_map<uint64_t, uint64_t> deadEntriesTotal;
std::map<uint64_t, uint64_t> readCount;
std::map<uint64_t, uint64_t> writeCount;
uint64_t lastEvictedPage ;
    std::deque<uint64_t> accessQueue;
std::vector<std::deque<uint64_t>> lruQueues; 
std::unordered_map<uint64_t, std::deque<uint64_t>> accessQueuePerSet;
std::unordered_map<uint64_t, std::unordered_map<uint64_t, uint32_t>> addressFrequencyPerSet;

std::vector<std::unordered_map<uint64_t, std::deque<uint64_t>::iterator>> setMaps; 
  uint64_t getCacheLatency();
  uint64_t middleWayOfSet(uint64_t);
bool ifAddressInSetLruQueue(uint64_t,bool);
bool returnOptimalBypassing(uint64_t,bool);
//bool returnOptimalBypassing2(uint64_t,bool);
  uint32_t calcSetIndex(uint64_t);
  void calcIOPosition(uint64_t, uint32_t &, uint32_t &);
uint32_t getEvictedWay(uint32_t,uint64_t);
  uint32_t getEmptyWay(uint32_t, uint64_t &);
  uint32_t getGhostEmptyWay(uint32_t, uint64_t &);
uint32_t optimalEviction(uint32_t, uint64_t &);
uint32_t practicalOptimalReplacement(uint32_t, uint64_t &);
uint32_t optimalCleanEviction(uint32_t, uint64_t &);
uint32_t LRUAccessBasedEviction(uint32_t, uint64_t &);
uint32_t BasicLRUReplacement(uint32_t, uint64_t &);
uint32_t BasicWriteAwareReplacement(uint32_t, uint64_t &);
uint32_t BasicAccessCountReplacement(uint32_t, uint64_t &);
uint32_t BasicReadPriorityReplacement(uint32_t, uint64_t &);
uint32_t FrequencyRecencyAwareReplacement(uint32_t, uint64_t &);
uint32_t CFLRUReplacement(uint32_t, uint64_t &);
uint32_t LRUAccessBasedEvictionUpdateWithTick(uint32_t, uint64_t &,bool);
uint32_t LRUWSR(uint32_t, uint64_t &);
uint32_t ReUseDistanceBasedEviction(uint32_t, uint64_t &);
uint32_t ReUseDistanceBasedEvictionAge(uint32_t, uint64_t &);
uint32_t ReUseDistanceBasedEvictionAgeAndAccessCount(uint32_t, uint64_t &);
  uint32_t getValidWay(uint64_t, uint64_t &);
  uint32_t getWayForDirtyUpdate(uint64_t);
  uint32_t getNewValidWay(uint64_t, uint64_t &);
  bool evictionValueofLPN(uint64_t);
  bool extractFeaturesForEvictionCandidated(uint64_t );
bool extractFeaturesForDeadPagePrediction(uint64_t lpn, std::vector<double> &featureVector);

  void printFeaturesOnEviction(uint64_t lpn);
  bool printFeaturesOnEvictionPerSet(uint64_t lpn);
  void printFeaturesOnEvictionAll();
  void handleReuseTracking(uint64_t );
  bool isRegionPresent(uint64_t regionid);
   void handleICLRequestMapForErases(uint64_t );
  size_t optimalDeadCheck(uint64_t );
  unordered_map<uint64_t, uint64_t> lastAccess; 
  set<uint64_t> activeAddresses;
  std::unordered_map<uint64_t, std::set<uint64_t>> activeAddressesPerSet; // setIndex → sequenceNumbers
std::unordered_map<uint64_t, std::unordered_map<uint64_t, uint64_t>> lastAccessPerSet; // setIndex → (address → sequenceNumber)


  long long computeReuseDistance(uint64_t address, uint64_t sequenceNumber);// this is the function for calculating the reuse distance computeReuseDistanceEfficient
  long long computeReuseDistanceEfficient(uint64_t address, uint64_t sequenceNumber);
  long long computeSetWiseReuseDistance(uint64_t address, uint64_t sequenceNumber);
  void computerCDF(); 
  void processEvictedLine(const Line* line, uint64_t currentTime);
  void checkSequential(Request &, SequentialDetect &);
  void print();
  void displayEvictLines();
  void printEvictData();
  void computeCacheAccessAtEnd();
  void printIncommingRequest(Request &);
  void getCacheAccessCountStats(uint64_t,uint64_t);
  void getEvictedPageStats(uint64_t);
 void displayOptmap();
  void ghostEviction(uint64_t , bool = true);
 void displayGhostCache();

 //void updateGhostCacheOnHit(uint32_t,uint32_t,uint64_t &);
 void updateGhostCacheForReads(uint32_t,uint32_t,uint64_t &);
 void updateGhostCacheForWrites(uint32_t,uint32_t,uint64_t &);
 bool pageEvictionIndication(uint64_t);
  bool pageEvictedByHost(uint64_t);
  void createOptimalMap(uint64_t);
  void createOptimalMapForBypassing(uint64_t);
  uint32_t getlpnFrequency(uint64_t);
  uint32_t getlpnFrequencyPerSet(uint64_t);
  void printFeatureVector(uint64_t,const double* inputFeatures, size_t featureSize);
  void getMlPrediction(uint64_t,bool);
  void updateAgeOfEachWay();
  double getPeriodValue(double,double);
  double getReadWritRatio(uint32_t,uint32_t);
  uint32_t getLabel(uint64_t);
    uint64_t getCacheAccessCount(uint64_t);
  //void score(double * input, double * output);
  void handleMLCodeGeneration();
  void printAccessCountToFile();
      void predictionAccuracy(uint64_t);
  uint32_t score_precdiction(double *input);
  bool perSetHistoryForDeadPages(uint64_t lpn, std::vector<double> &featureVector);
   bool ExtendedperSetFeaturesForDeadPages(uint64_t lpn, std::vector<double> &featureVector, bool isWrite);
   bool predictDeadOnArrival(uint64_t address, bool& bypassFlag);
uint32_t CheckAndinsertAddress(uint64_t addr);
  //void addfeaturesToQueue()
  
// DecisionTree<> dt;
// RandomForest<> rf;
// LinearSVM<> sv;
  void evictCache(uint64_t , bool = true);
struct SetEntry {
    uint64_t lpn;
    long long distance;
    double recency;
    double trueRecency;
    uint32_t frequency;
    double periodValue;
    uint64_t accessCount;
    uint64_t lastAccess;
    uint64_t firstAccess;

    // Add derived features
    double spatialDistance;
    double isSeenBefore;
    uint32_t isWrite; // or requestType
    uint32_t isRead;
    double readFrequency;
    double writeFrequency;
    uint64_t timeSinceFirstAccess;
    double temporalLocalityScore;
    double entropyApprox;
    SetEntry()
        : lpn(0), distance(0), recency(0), trueRecency(0), frequency(0), periodValue(0),
          accessCount(0), lastAccess(0), firstAccess(0), spatialDistance(0),
          isSeenBefore(0), isWrite(0), isRead(0), readFrequency(0), writeFrequency(0),
          timeSinceFirstAccess(0), temporalLocalityScore(0), entropyApprox(0) {}
};
// For each set, maintain:
 uint64_t lastLPN = std::numeric_limits<uint64_t>::max();
std::unordered_map<uint64_t, std::list<SetEntry>> featureHistoryPerSet;
std::unordered_map<uint64_t, std::unordered_map<uint64_t, std::list<SetEntry>::iterator>> featureMapPerSet;
//std::vector<uint64_t> addressHistoryInCacheModule;
std::vector<std::pair<uint64_t, bool>> addressHistoryInCacheModule;

// struct RegionStats {
//     float confidenceScore = 1.0f;
//     int misPredictionCount = 0;
//     int correctDeadPredictionCount = 0;
//     bool isLiveRegion = false;
//     int totalLiveRegions = 0;


//     void penalize() {
//         if (!isLiveRegion) {
//             confidenceScore *= 0.9f;
//             misPredictionCount++;
//             int total = misPredictionCount + correctDeadPredictionCount;
//             float misRate = total ? (float)misPredictionCount / total : 0.0f;
//             if (total >= 8 && misRate > 0.1f) {
//                 isLiveRegion = true;
//                 totalLiveRegions++;
//                // printf("TotalLiveREgions %d\n",totalLiveRegions);
//             }
//         }
//     }

//     void reward() {
//         if (!isLiveRegion) {
//             //confidenceScore = std::min(1.0f, confidenceScore + 0.07f);
//             correctDeadPredictionCount++;

//         }
//     }

//     bool canPredict() const {
//         return !isLiveRegion && confidenceScore > 0.7f;
//     }
// };


// struct RegionStats {
//     float confidenceScore = 1.0f;
//     int misPredictionCount = 0;
//     int correctDeadPredictionCount = 0;
//     bool isLiveRegion = false;
//     int totalLiveRegions = 0;

//     // Sliding window of last N outcomes (1 = correct dead, 0 = mispred)
//     static const int WINDOW_SIZE = 32;
//     std::deque<int> recentOutcomes;  

//     // ---- Helper: update sliding window ----
//     void updateOutcome(bool correct) {
//         if ((int)recentOutcomes.size() >= WINDOW_SIZE) {
//             recentOutcomes.pop_front();
//         }
//         recentOutcomes.push_back(correct ? 1 : 0);
//     }

//     // ---- Compute misRate from sliding window ----
//     float currentMisRate() const {
//         if (recentOutcomes.empty()) return 0.0f;
//         int mis = 0;
//         for (int x : recentOutcomes) if (x == 0) mis++;
//         return (float)mis / recentOutcomes.size();
//     }

//     // ---- Penalize on misprediction ----
//     void penalize() {
//         if (!isLiveRegion) {
//             // Stronger penalty if confidence was high
//             confidenceScore -= std::max(0.05f, confidenceScore * 0.15f);
//             confidenceScore = std::max(0.0f, confidenceScore);
//             misPredictionCount++;
//             updateOutcome(false);

//             // Check misrate only in recent window
//             float misRate = currentMisRate();
//             if ((int)recentOutcomes.size() >= 8 && misRate > 0.1f) {
//                 isLiveRegion = true;
//                 totalLiveRegions++;
//             }
//         }
//     }

//     // ---- Reward on correct dead prediction ----
//     void reward() {
//         if (!isLiveRegion) {
//             // Confidence grows faster if already strong
//             confidenceScore += (1.0f - confidenceScore) * 0.1f;
//             confidenceScore = std::min(1.0f, confidenceScore);
//             correctDeadPredictionCount++;
//             updateOutcome(true);
//         } else {
//             // Recovery: if region was live but improves strongly, flip back
//             if (confidenceScore > 0.9f && correctDeadPredictionCount > 20) {
//                 isLiveRegion = false;
//             }
//         }
//     }

//     // ---- Dynamic prediction threshold ----
//     bool canPredict() const {
//         float dynamicThreshold = 0.5f + 
//                                  (float)totalLiveRegions / (totalLiveRegions + 50.0f);
//         return !isLiveRegion && confidenceScore > dynamicThreshold;
//     }
// };


struct RegionStatsSummary {
    uint64_t insertCount = 0;
    uint64_t bypassCount = 0;
};

std::unordered_map<uint64_t, RegionStatsSummary> regionSummary;
   void updateRegionSummary(uint64_t regionID, bool bypassFlag);
    void dumpRegionSummary(const std::string &filename);
struct RegionStats {

    //float confidenceScore = 1.0f;
    uint8_t confidenceCounter = 15; 
    int misPredictionCount = 0;
    int correctDeadPredictionCount = 0;
    bool isLiveRegion = false;
    int totalLiveRegions = 0;
   static const int WINDOW_SIZE = 64;  // You can tune this
    int recentResults[WINDOW_SIZE];     // 1 = correct, 0 = incorrect
    int windowIndex = 0;
    int windowCount = 0;
    int correctInWindow = 0;
    // Declarations only
    void updateOutcome(bool correct);
    float currentMisRate() const;
    void penalize();
    void reward();
    bool canPredict() const;
    float getRecentAccuracy() const;

 
};
// struct RegionStats {
//     uint8_t confidenceScore : 3; // 3-bit value (0 to 7)
//     int misPredictionCount = 0;
//     int correctDeadPredictionCount = 0;
//     bool isLiveRegion = false;
//     int totalLiveRegions = 0;

//     RegionStats() : confidenceScore(7) {} // initialize to max (111b = 7)

//     void penalize() {
//         if (!isLiveRegion) {
//             if (confidenceScore > 0) {
//                 confidenceScore--; // decrement, saturating at 0
//             }
//             misPredictionCount++;

//             int total = misPredictionCount + correctDeadPredictionCount;
//             float misRate = total ? (float)misPredictionCount / total : 0.0f;
//             if (total >= 8 && misRate > 0.1f) {
//                 isLiveRegion = true;
//                 totalLiveRegions++;
//             }
//         }
//     }

//     void reward() {
//         if (!isLiveRegion) {
//             if (confidenceScore < 7) {
//                 confidenceScore++; // increment, saturating at 7
//             }
//             correctDeadPredictionCount++;
//         }
//     }

//     bool canPredict() const {
//         // equivalent to > 0.7f threshold in old code, but here:
//         // max value is 7, so pick threshold: 0.7*7 ≈ 5
//         return !isLiveRegion && confidenceScore > 3;
//     }
// };
std::unordered_map<uint64_t, std::pair<RegionStats, std::list<uint64_t>::iterator>> regionMap;
std::unordered_map<uint64_t, std::unordered_set<uint64_t>> victimOffsets;
std::list<uint64_t> lruList;
 struct{
  uint32_t totalReadRequestsForBypassing;
  uint32_t totalWriteRequestsForBypassing;
  uint32_t readBypassedRequest;
   uint32_t optimalreadBypassedRequest;
  uint32_t writeBypassedRequest;
 uint32_t hotReadWrites[7]; // 0 cold read 1 cold write 2 hot read 3 hot write
 uint32_t byPassClassifier[10];//
 uint32_t optimalVsWSCorrectness[2];
 uint32_t rTQRequests;
 uint32_t rTQHits;
 uint64_t labler[2];
 uint64_t deadpages;
 uint64_t totalPredictions[2];
 uint64_t optDeadPages;
 uint64_t trueDeadPages;
 uint64_t truePredictionByPredictor;
 uint32_t regionErases;
 uint64_t optReadDead;
 uint64_t trueReadPredictionDead;
 uint64_t optWriteDead;
 uint64_t trueWritePredictionDead;
 uint32_t TP;
 uint32_t FP;
 uint32_t FN;
 uint32_t TN;
}bypassStat;
  // Stats
  struct {
    uint64_t request[2];
    uint64_t cache[2];
   
  } stat;
struct{
  uint64_t pageWriteHitsInMainCache;
  uint64_t pageReadHitsInMainCache;
  uint64_t mainCachePageReadRequest;
  uint64_t mainCachePageWriteRequest;
  uint64_t mainCachereadsWithoutFlush;
  uint64_t mainCacheWritesWithoutFlush;
  uint64_t prefetcherActivationCounter;
  uint64_t dirtyUpdateRequests;
  uint64_t lastEvictedTick;
  uint64_t pageEvictedByGcAgainAccessed;
  uint64_t pageEvictedByHostAgainAccessed;
  uint64_t pageHitInCacheAfterLoadedFromBlock;
  uint64_t timeClashInDirtyUpdate;
  uint64_t cacheBypassCounter;
  uint32_t ifArray[6];//used as tj
  uint32_t bypasses;
  uint32_t requestCounter;
  uint32_t mlhits;
  float mlAccuracy;
  int readBypass;
  int writeBypass;
  uint32_t bypassValues[7];
  int fileIndex;
  uint32_t mltrainerCaller;
  uint32_t labelCount[2];
  uint64_t lastLpn;
  uint32_t lastLabel;
  uint32_t bypassedBylastLabel;
  uint32_t AccessQueueReuse[5];
  uint32_t Accesstransitions[5];
  uint32_t cleanpagesEvicted;
  uint32_t dirtyPagesEvicted;
  uint32_t  DeadEvicted;
  uint32_t  reuseDistanceWay[5];
 uint32_t totalReusedPAgesEvicted;
 uint32_t totalReusedPAgesEvictednotFound;
 uint32_t firstChanceEvicted;
 uint32_t secChanceEvicted;
 uint32_t lastStatement;
 uint32_t totalPagesRequested;
  uint32_t totalpromoted;


} caching;
struct{
  uint64_t ghostCachepageWriteHits;
  uint64_t ghostCachepageReadHits;
  uint64_t ghostCachePageReadRequest;
  uint64_t ghostCachePageWriteRequest;
  uint64_t pagesMovedFromGhostCacheReads;
  uint64_t pagesMovedFromGhostCacheWrites;
  uint64_t ghostCacheWritesWithoutFlush;
  uint64_t ghostCacheTotalEvictions;
  uint64_t ghostCacheDirtyEvictions;
  //uint64_t ghostprefetcherActivationCounter;
} ghostCache;
 public:
  GenericCache(ConfigReader &, FTL::FTL *, DRAM::AbstractDRAM *);
  ~GenericCache();

  bool read(Request &, uint64_t &) override;
  bool write(Request &, uint64_t &) override;
  bool writeBlockToCache(Request &, uint64_t &)override;// used for writing the evicted block to the cache
bool updateDirty(uint64_t,uint64_t &) override;// updating the mapping of each
bool updateDirty2(uint64_t,uint64_t &) override;// updating the mapping of each
  void flush(LPNRange &, uint64_t &) override;
  void trim(LPNRange &, uint64_t &) override;
  void format(LPNRange &, uint64_t &) override;
void modifedEviction(uint64_t &,uint64_t ) override;
  void getStatList(std::vector<Stats> &, std::string) override;
  void getStatValues(std::vector<double> &) override;
  void resetStatValues() override;
  void EvictedLinesToFTl(uint64_t &) override;
  bool readForCachedGc(Request &, uint64_t &) override;
 bool writeForCachedGC(Request &, uint64_t &) override;
 bool writeVictimPagesToCache(Request &, uint64_t &) override;
  void genericCacheStats() override;
  void simulateWriteFromNandToDram(uint64_t &) override;
  void simulateWritingToCacheDram(uint64_t,uint64_t &) override;
  
  
};

}  // namespace ICL

}  // namespace SimpleSSD

#endif
