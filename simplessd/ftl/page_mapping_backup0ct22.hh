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

#ifndef __FTL_PAGE_MAPPING__
#define __FTL_PAGE_MAPPING__

#include <cinttypes>
#include <unordered_map>
#include <vector>
#include "icl/generic_cache.hh"
#include "ftl/abstract_ftl.hh"
#include "ftl/common/block.hh"
#include "ftl/ftl.hh"
#include "pal/pal.hh"
#include "icl/global_point.hh"
#include <bitset>

// #include <mlpack/core.hpp>
// #include <mlpack/methods/decision_tree/decision_tree.hpp>
// #include <mlpack/methods/random_forest/random_forest.hpp>
// #include <mlpack/methods/kmeans/kmeans.hpp>
// #include <mlpack/methods/linear_svm/linear_svm.hpp>
// #include <ensmallen.hpp>
// #include <iomanip> 
namespace SimpleSSD {

namespace FTL {
// 
class PageMapping : public AbstractFTL {
 private:
  PAL::PAL *pPAL;

  ConfigReader &conf;
  //ICL::GenericCache* pCache;
  FTL* pFTL;
  std::unordered_map<uint64_t, std::vector<std::pair<uint32_t, uint32_t>>>
      table;
  std::unordered_map<uint32_t, Block> blocks;
  std::list<Block> freeBlocks;
  uint32_t nFreeBlocks;  // For some libraries which std::list::size() is O(n)
  std::vector<uint32_t> lastFreeBlock;
  std::vector<uint32_t> hotFreeBlocks;  // pool of blocks for hot pages
  std::vector<uint32_t> coldFreeBlocks;
 std::unordered_map<uint32_t, bool> blockAllocationId; // this map will tell us which block has been allocated to which stream.
  //std::vector<uint32_t> ersed
  Bitset lastFreeBlockIOMap;
  Bitset lastHotBlockIOMap;
Bitset lastColdBlockIOMap;
  uint32_t lastFreeBlockIndex;
  uint32_t lastFreeHotBlockIndex ; uint32_t lastFreeColdBlockIndex;
  //const std::vector<std::vector<ICL::Line>*>& cacheDataRef;//change is done here
  ///// This part is for nand flash  frequency
  std::unordered_map<uint64_t, int> FlashWriteAddressFrequencyMap;
    std::deque<uint64_t> accessQueueForNand;

  bool bReclaimMore;
  bool bRandomTweak;
  uint32_t bitsetSize;


//  // Random Forest Model
//     mlpack::tree::RandomForest<> rf;

//     // Decision Tree Model
//     mlpack::tree::DecisionTree<> dt;

//     // Linear SVM Model
//     mlpack::svm::LinearSVM<> linearSVM;


  struct {
    uint64_t gcCount;
    uint64_t reclaimedBlocks;
    uint64_t validSuperPageCopies;
    uint64_t validPageCopies;
    uint64_t victimToFreeMovements;
    uint64_t cachedPageCount;
    uint64_t pagesNotCachedButValid;
    uint64_t pagesUpdatedDirty;
    uint64_t totalValidPagesMovement;
    
    
  } stat;

struct returnedSSDParameters{
  uint32_t channel;
  uint32_t chip;
  uint32_t die;
  uint32_t plane;

} ;
  struct{
    uint64_t pageMappingFoundForReads;
    uint64_t TotalFtlReadRequests;
    uint64_t TotalFtlWriteRequests;
    uint64_t pageMappingFoundForWrites;
    float FreeBlockRatioValue;
    uint32_t cachedpagesfoundInAllBlocks;
    uint64_t readReqOutOfRange;
    uint64_t gcTime;
    uint32_t gcReadPages;
    uint64_t gcWritesPages;
    uint64_t gcErasePages;
    uint64_t gcDramAccessCount;
    uint64_t ftlreadTime;
    uint64_t ftlWriteTime;
    uint64_t ftlLastTick;
    uint64_t ftlTimeClash;
    uint64_t ftlTimeClashReads;
    uint64_t ftlReadStartTime;
    uint64_t ftllWriteStartTime;
    uint32_t flashWriteRequests;
    uint32_t blockUsage[6]; // cold 0 hot 1
    uint32_t blockIsHotCold[6];
    //std::u<uint64_t> gcTimeTakingVector;
    uint32_t GCBlockAllocator[2];
    uint64_t pageWriteRequestToNand;
    size_t mlLabelHotCold;
    uint32_t mlStats[3];
    uint32_t deadPagesDuringGC;
    uint32_t ConsecutiveOrSequentail[6]; // 0 total no of requests 1 number of consecutive requests 2 lastblock assigned, 3 newblock requetsin last,  erased 4 other case 5
  
  } ftlStats;
struct PageMoveBucket {
    uint32_t count;

    PageMoveBucket() : count(0) {}
};
    std::vector<PageMoveBucket> pageMoveStats;

struct {
  uint64_t pagesToMigrate;
  uint32_t blockIdOfCachedBlocked;
  uint32_t ClashTimesInBlockSelectionAlgorith;

}EDGC;



  float freeBlockRatio();
  uint64_t getAccessCountOfLBA(uint64_t);
  uint32_t convertBlockIdx(uint32_t);
  uint32_t getFreeBlock(uint32_t);
  uint32_t getLastFreeBlock(Bitset &);
   uint32_t getUpdatedLastFreeBlock();
   //uint32_t getHotColdBlock(Bitset &, bool);
    //uint32_t getHotColdBlockConsecutive(Bitset &, bool, uint64_t);
   uint32_t findBlockWithLeastValidDirtyPagesFromVector();
  void calculateVictimWeight(std::vector<std::pair<uint32_t, float>> &,
                             const EVICT_POLICY, uint64_t);
void calculateVictimCachedWeight(std::vector<std::pair<uint32_t, std::pair<uint32_t, uint32_t>>>&);
void getgreedyVictimBlock(std::vector<std::pair<uint32_t, float>> &);
void findHotAccessBlock(std::vector<std::pair<uint32_t, std::pair<uint32_t, uint32_t>>>&);
void RemoveEntryFromTable(uint64_t,uint64_t &);
void RemoveEntryFromTable2(uint64_t);
void blockAllocationStats(bool isHot);
void hotColdBlockId(uint64_t blockId, bool isHot) ;
void newFTLRequest(uint64_t,uint64_t &) ;
void writeEvictedDataToFlash(uint64_t &);
uint32_t getAllCachedPagesCount();
uint64_t getBlockCachedPageCount();
void writeToLeastusedBlock(uint64_t,uint64_t &);
void printBlockState();
void callBlockResetFunction(uint64_t &);
void createOptimalMal(uint64_t);
void FilllastWriteSequenceMap(uint64_t); // this used to store the lasted update sequence number
uint32_t findlastUpdateSequence(uint64_t); // this is used to return the latuest update seq number
void extractFreaturesFromFlashWrites(uint64_t);
bool isBlockHotorCold(uint64_t blockId);
bool doLabelingByKmeans();
uint64_t returnRecencyValueOfPage(uint64_t lpn);
uint32_t getFlashPageWriteFrequency(uint64_t address);
SSDInfo getSSDInternalInfo(uint32_t);
//victimBlockInfo getVictimBlockInfo(uint32_t);
uint32_t getLPNEvictionFrequency(uint64_t);
// bool trainRandomForestModel(mlpack::tree::RandomForest<>&);
// bool trainModel(mlpack::tree:: DecisionTree<>& dt);
// size_t predictWithRandomForest(const mlpack::tree::RandomForest<>& rf, uint32_t frequency, uint32_t recency);
// size_t predictWithDecisionTree(const mlpack::tree::DecisionTree<>& dt, uint32_t frequency, uint32_t recency);
// size_t predictWithRF2(const mlpack::tree::RandomForest<>& rf, uint32_t frequency, uint32_t recency, 
//                                             double temperatureFactor);
// size_t predictWithDecisionTree2(const mlpack::tree::DecisionTree<>& dt, 
//                                             uint32_t frequency, 
//                                             uint32_t recency, 
//                                             double temperatureFactor);
  void selectVictimBlock(std::vector<uint32_t> &, uint64_t &);
  void doGarbageCollection(std::vector<uint32_t> &, uint64_t &);
  //void doGarbageCollection(std::vector<ICL::Line>&, std::vector<uint32_t>&, uint64_t&);
bool isLineEqual(const SimpleSSD::ICL::_Line& line1, const SimpleSSD::ICL::_Line& line2);
  float calculateWearLeveling();
  void calculateTotalPages(uint64_t &, uint64_t &);
  void printEvictLines();
void removeEntriesFromEvictionCache();
  void readInternal(Request &, uint64_t &);
  void writeInternal(Request &, uint64_t &, bool = true);
  void writeEvictedLinesToStorage(Request &, uint64_t &,std::vector<PAL::Request> &writeRequests);
  void trimInternal(Request &, uint64_t &);
  void eraseInternal(PAL::Request &, uint64_t &);
  void resetBlockAccesCount();
  void generateDataSetForHotCold();
  uint32_t getLabelForNand(uint64_t);
  void resetGcInfo();
  uint32_t findVictimBlock(std::vector<std::pair<uint32_t, std::pair<uint32_t, uint32_t>>>&);
  

  // Oracle-based block pools
// Oracle pool state
bool oraclePoolsPopulated = false;
std::vector<uint32_t> oracleHotFreeBlocks;
std::vector<uint32_t> oracleColdFreeBlocks;
size_t oracleHotIndex = 0;
size_t oracleColdIndex = 0;


uint32_t lastHotBlockIndex = 0;
uint32_t lastColdBlockIndex = 0;
 uint32_t blockToUse;
 

// Mapping for LPN -> assigned block (optional but recommended to keep consistent placements)
std::unordered_map<uint64_t, uint32_t> oracleLpnAssignedBlock;
std::unordered_map<uint64_t, uint32_t> observedWriteCount;


// APIs
void populateOraclePools();
uint32_t getOracleHotBlock(Bitset &iomap);
uint32_t getOracleColdBlock(Bitset &iomap);

std::unordered_map<uint64_t, uint32_t> oracleWriteCount;
std::unordered_map<uint64_t, uint32_t> oracleHotPages;

    bool isBlockAllocated(uint32_t bid);
    bool validateAndInitBlock(uint32_t blockId);
    bool isHot;



//   // small online logistic regression model (4 weights)
// struct OnlineLR {
//   double w0 = 0.0, w1 = 0.0, w2 = 0.0, w3 = 0.0; // bias + 3 features
//   double lr = 0.05; // learning rate
//   double sigmoid(double z) const { return 1.0 / (1.0 + exp(-z)); }
//   double predict_raw(double x1, double x2, double x3) const {
//     return w0 + w1*x1 + w2*x2 + w3*x3;
//   }
//   double predict(double x1, double x2, double x3) const {
//     return sigmoid(predict_raw(x1,x2,x3));
//   }
//   void update(double x1,double x2,double x3,int y) {
//     double z = predict_raw(x1,x2,x3);
//     double p = sigmoid(z);
//     double err = (double)y - p;
//     // SGD update
//     w0 += lr * err * 1.0;
//     w1 += lr * err * x1;
//     w2 += lr * err * x2;
//     w3 += lr * err * x3;
//   }
// };

// // per-region small statistics
// struct RegionStats {
//   uint64_t lastWriteTick = 0;
//   uint32_t writeCount = 0;
//   uint32_t invalidCount = 0;
//   // optional sliding window counters, decay factor, etc.
// };

 public:
  PageMapping(ConfigReader &, Parameter &, PAL::PAL *, DRAM::AbstractDRAM *);
  ~PageMapping();
  

  ///////////////////
  // std::unordered_map<uint64_t, uint64_t> oracleHotPages; // LPN → write count
    
  // std::string oracleOutputPath;

  // page_mapping.hh (inside class)
  void loadOracleForTrace();   //for loading oracle trace into map
  bool isValidBlock(uint32_t bid);


  

  bool initialize() override;

  void read(Request &, uint64_t &) override;
  void write(Request &, uint64_t &) override;
  void trim(Request &, uint64_t &) override;
  void undoCached(uint64_t ) override;
  void printFtlStats() override;
  void format(LPNRange &, uint64_t &) override;

  Status *getStatus(uint64_t, uint64_t) override;

  void getStatList(std::vector<Stats> &, std::string) override;
  void getStatValues(std::vector<double> &) override;
  void resetStatValues() override;




};

}  // namespace FTL

}  // namespace SimpleSSD

#endif
