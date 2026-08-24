#include "ftl/page_mapping.hh"
#include "icl/icl.hh"   // not simplessd/icl/icl.hh

#include <bitset>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <limits>
#include <random>
#include <vector>

#include "ftl/config.hh"
#include "icl/abstract_cache.hh"
#include "icl/generic_cache.hh"
#include "icl/global_point.hh"
#include "util/algorithm.hh"
#include "util/bitset.hh"
#include "util/def.hh"
// Include for formatting output

// #include "headers/global.hh"


// Temporary definitions so compiler knows these types
struct RegionStats {
    uint64_t writeCount = 0;
    uint64_t invalidCount = 0;
    uint64_t lastWriteTick = 0;
    double mean_dt = 0.0;
    double var_dt = 0.0;


    // optional: moving average of inter-arrival times
    double avgInterArrival = 0;
    int sampleCount = 0;
};

struct OnlineLR {
    double w1 = 0, w2 = 0, w3 = 0, bias = 0;
    double lr = 0.01;

    double predict(double x1, double x2, double x3) const {
        double z = bias + w1*x1 + w2*x2 + w3*x3;
        return 1.0 / (1.0 + std::exp(-z));
    }

    void update(double x1, double x2, double x3, int label) {
        double pred = predict(x1, x2, x3);
        double err = label - pred;
        bias += lr * err;
        w1 += lr * err * x1;
        w2 += lr * err * x2;
        w3 += lr * err * x3;
    }
};
struct RegionModel {
    double w0 = 0.0, w1 = 0.0, w2 = 0.0, w3 = 0.0 , w4 = 0.0 , w5 = 0.0; // bias + features
    double lr = 0.05;
};
namespace {
    // OnlineLR and RegionStats must be declared/defined:
    // Ensure the headers that declare OnlineLR and RegionStats are included.
    OnlineLR onlineLR;
    std::unordered_map<uint64_t, RegionStats> regionStats;
    
    std::unordered_map<uint64_t, RegionModel> regionModel; //contains per regionModel

    // tunables
    double predictThreshold = 0.6;       // probability threshold to mark hot
    //bool enableOnlineTraining = true;
    //double decayFactor = 0.9999;         // optional exponential decay applied on stats per N ops
}


namespace SimpleSSD {

namespace FTL {



PageMapping::PageMapping(ConfigReader &c, Parameter &p, PAL::PAL *l,
                         DRAM::AbstractDRAM *d)
    : AbstractFTL(p, l, d),
      pPAL(l),
      conf(c),
      lastFreeBlock(param.pageCountToMaxPerf),
 // Initialize cold IOMap
      lastFreeBlockIOMap(param.ioUnitInPage),
      lastHotBlockIOMap(param.ioUnitInPage),   // Initialize hot IOMap
      lastColdBlockIOMap(param.ioUnitInPage), 
      bReclaimMore(false),
      pageMoveStats(param.pagesInBlock) {
  blocks.reserve(param.totalPhysicalBlocks);  // number of blocks
  table.reserve(param.totalLogicalBlocks *
                param.pagesInBlock);  // overall table for mapping number of
                                      // pages in the SSD.

  for (uint32_t i = 0; i < param.totalPhysicalBlocks; i++) {
    freeBlocks.emplace_back(
        Block(i, param.pagesInBlock,
              param.ioUnitInPage));  // free block list with the defualt values
  }

  nFreeBlocks = param.totalPhysicalBlocks;
  /////////////////
  

  status.totalLogicalPages = param.totalLogicalBlocks * param.pagesInBlock;
  static const EVICT_POLICY policy =
      (EVICT_POLICY)conf.readInt(CONFIG_FTL, FTL_GC_EVICT_POLICY);
  if (policy == CACHED_GC) {
    if (blockToBlockMovement && !moveSelectedPagesToCache && !useGhostCache) {
      printf("VictimBlockSelctionPolicy: EDGC\n");
      printf("In this run i have kept modifed the victim block selection "
             "policy checking if all the blocks are processed at the victim "
             "block slection\n");
    }
    else if ((blockToBlockMovement && moveSelectedPagesToCache &&
              !useGhostCache)) {
      printf("VictimBlockSelctionPolicy: SPM\n");
    }
    else if ((!blockToBlockMovement && !moveSelectedPagesToCache &&
              useGhostCache)) {
      printf("VictimBlockSelctionPolicy: GGC\n");
    }
    else {
      printf("VictimBlockSelctionPolicy: CAGC\n");
    }
    cachedGC = true;
    victimSelectionPolicy = 4;
  }
  else if (policy == HOTBLOCK) {
    printf("VictimBlockSelctionPolicy: HotData\n");
    victimSelectionPolicy = 5;
  }
  else {
    printf("VictimBlockSelctionPolicy: GreedyGC_%lld\n",
           reuseDistanceClassification);
    cachedGC = false;
    victimSelectionPolicy = 0;
    ;
  }

  if (policyUsedForHotCold == 0) {
    printf("HotColdSaperation: NoSaperatoin\n");
  }
  else if (policyUsedForHotCold == 1) {
    printf("HotColdSaperation: StaticSaparation\n");
  }
  else if (policyUsedForHotCold == 2) {
    printf("HotColdSaperation: StaticML\n");
  }
  else if (policyUsedForHotCold == 3) {
    printf("HotColdSaperation: DynamicML\n");
  }
  else {
    printf("HotColdSaperation: Optimal\n");
  }
  printf("TrainingDataSize %lu\n", queueSize);
  // All
  // Allocate free blocks
  // printf("####Pages is in block##### %lu\n",param.pagesInBlock);
  memset(&stat, 0, sizeof(stat));
  memset(&ftlStats, 0, sizeof(ftlStats));

   if (useHotColdSaperation) {
  //   for (uint32_t i = 0; i < param.pageCountToMaxPerf; i++) {
  //     uint32_t newFreeBlock = getFreeBlock(i);

  //     // Alternate assignment: even indices to hot, odd indices to cold
  //     if (i % 2 == 0) {
  //       hotFreeBlocks.push_back(newFreeBlock);
  //       blockAllocationStats(true);
  //       hotColdBlockId(newFreeBlock, true);
  //     }
  //     else {
  //       coldFreeBlocks.push_back(newFreeBlock);
  //       blockAllocationStats(false);
  //       // printf(" Value of block id %u Number %u\n",newFreeBlock,i);
  //       // ftlStats.blockIsHotCold[5]  = hotFreeBlocks.size();
  //       hotColdBlockId(newFreeBlock, false);
  //     }
  //   }
  //   for (uint32_t i = 0; i < param.pageCountToMaxPerf;
  //        i++) {  // this is for warmup
  //     lastFreeBlock.at(i) = getFreeBlock(i);
  //   }
   }
  else {
    for (uint32_t i = 0; i < param.pageCountToMaxPerf;
         i++) {  // get free blocks equal to the maxPref
      lastFreeBlock.at(i) = getFreeBlock(i);
    }
  }

  lastFreeBlockIndex = 0;
  // pCache->write(Request &, uint64_t &);

  bRandomTweak = conf.readBoolean(CONFIG_FTL, FTL_USE_RANDOM_IO_TWEAK);
  bitsetSize = bRandomTweak ? param.ioUnitInPage : 1;
  pFTL->getInfo();
  // pCache = new GenericCache(conf, pFTL, pDRAM);
}

PageMapping::~PageMapping() {
  if(oracle_collection){
  // printf("DEBUG: PageMapping destructor called\n");
  // printf("DEBUG: oracleRun=%d, hotPages=%zu\n", oracleRun, oracleHotPages.size());

  printf("DEBUG: externalFileName=%s\n", externalFileName.c_str());

    //
  if ( !oracleHotPages.empty()) {
    // Extract basename from externalFileName
    std::string baseName = externalFileName.substr(externalFileName.find_last_of("/\\") + 1);
    size_t dot = baseName.find_last_of(".");
    if (dot != std::string::npos) {
        baseName = baseName.substr(0, dot); // strip extension
    }

    std::string oracleOutputFile = "/home/aditya/WaqarsCopy/updated_oracle_traces/" + baseName + "_oracle.txt";

    std::ofstream oracleFile(oracleOutputFile);
    for (auto &entry : oracleHotPages) {
        oracleFile << entry.first << " " << entry.second << "\n";
    }
    oracleFile.close();

    printf("Oracle file saved at %s\n", oracleOutputFile.c_str());
   }
  }
}


bool PageMapping::initialize() {

  printf("Before initialization: externalFileName = '%s'\n", externalFileName.c_str());
  uint64_t nPagesToWarmup;
  uint64_t nPagesToInvalidate;
  uint64_t nTotalLogicalPages;
  uint64_t maxPagesBeforeGC;
  uint64_t tick;
  uint64_t valid;
  uint64_t invalid;
  FILLING_MODE mode;
  startTime = std::chrono::high_resolution_clock::now();
  Request req(param.ioUnitInPage);

  debugprint(LOG_FTL_PAGE_MAPPING, "Initialization started");

  // // ✅ Load oracle trace early
  // loadOracleForTrace();


  nTotalLogicalPages = param.totalLogicalBlocks * param.pagesInBlock;
  nPagesToWarmup =
      nTotalLogicalPages *
      conf.readFloat(CONFIG_FTL,
                     FTL_FILL_RATIO);  // percet of pages ued for warrmup
  nPagesToInvalidate =
      nTotalLogicalPages * conf.readFloat(CONFIG_FTL, FTL_INVALID_PAGE_RATIO);
  mode = (FILLING_MODE)conf.readUint(CONFIG_FTL, FTL_FILLING_MODE);
  maxPagesBeforeGC =
      param.pagesInBlock *
      (param.totalPhysicalBlocks *
           (1 - conf.readFloat(CONFIG_FTL, FTL_GC_THRESHOLD_RATIO)) -
       param.pageCountToMaxPerf);  // # free blocks to maintain

  if (nPagesToWarmup + nPagesToInvalidate > maxPagesBeforeGC) {
    warn("ftl: Too high filling ratio. Adjusting invalidPageRatio.");
    nPagesToInvalidate = maxPagesBeforeGC - nPagesToWarmup;
    ;
    ;
  }
  if (blockToBlockMovement) {
    printf("UseBlockToBlock: Enabled \n");
  }
  else {
    printf("UseBlockToBlock: Disabled \n");
  }
  if (moveSelectedPagesToCache) {
    printf("UseSelectedPageMovement: Enabled \n");
  }
  else {
    printf("UseSelectedPageMovement: Disabled \n");
  }
  if (useGhostCache) {
    printf("UseGhostCCache: Enabled \n");
  }
  else {
    printf("UseGhostCCache: Disabled \n");
  }
  printf("Fill Ratio %f\n", conf.readFloat(CONFIG_FTL, FTL_FILL_RATIO));
  printf("GCThrushold %f\n",
         conf.readFloat(CONFIG_FTL, FTL_GC_THRESHOLD_RATIO));
  printf("Total LogicalPages: %lu\n", nTotalLogicalPages);
  printf("WarmUp Pages: %lu\n", nPagesToWarmup);
  printf("PagesToInvalidate: %lu\n", nPagesToInvalidate);
  printf("pages avaialbe for writes %lu\n",
         (nTotalLogicalPages - (nPagesToWarmup + nPagesToInvalidate)));
  printf("pages beforeGC %lu\n", (maxPagesBeforeGC));

  debugprint(LOG_FTL_PAGE_MAPPING, "Total logical pages: %" PRIu64,
             nTotalLogicalPages);
  debugprint(LOG_FTL_PAGE_MAPPING,
             "Total logical pages to fill: %" PRIu64 " (%.2f %%)",
             nPagesToWarmup, nPagesToWarmup * 100.f / nTotalLogicalPages);
  debugprint(LOG_FTL_PAGE_MAPPING,
             "Total invalidated pages to create: %" PRIu64 " (%.2f %%)",
             nPagesToInvalidate,
             nPagesToInvalidate * 100.f / nTotalLogicalPages);

  req.ioFlag.set();
  printf("Ration of free blocks available Before Warmup %f nFreeBlocks %u "
         "Pages %lu\n",
         freeBlockRatio(), nFreeBlocks, nFreeBlocks * param.pagesInBlock);
  ;
  // Step 1. Filling
  if (mode == FILLING_MODE_0 ||
      mode == FILLING_MODE_1) {  // for 0 and 1 it is sequentail fill
    // Sequential
    for (uint64_t i = 0; i < nPagesToWarmup; i++) {
      tick = 0;
      req.lpn = i;
      writeInternal(req, tick, false);
    }
  }
  else {
    // Random
    std::random_device rd;
    // std::mt19937_64 gen(rd());
    std::mt19937_64 gen(42);
    std::uniform_int_distribution<uint64_t> dist(0, nTotalLogicalPages - 1);

    for (uint64_t i = 0; i < nPagesToWarmup; i++) {
      tick = 0;
      req.lpn = dist(gen);  // generate the logical addreses
                            // printf("Random number is %lu\n",req.lpn);
      writeInternal(req, tick, false);  // just fill the storage
    }
  }
  // printf("Number of page to invalidate %lu\n",nPagesToInvalidate);
  //  Step 2. Invalidating
  if (mode == FILLING_MODE_0) {
    // Sequential
    for (uint64_t i = 0; i < nPagesToInvalidate; i++) {
      tick = 0;
      req.lpn = i;
      writeInternal(req, tick, false);
    }
  }
  else if (mode == FILLING_MODE_1) {
    // Random
    // We can successfully restrict range of LPN to create exact number of
    // invalid pages because we wrote in sequential mannor in step 1.
    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<uint64_t> dist(0, nPagesToWarmup - 1);

    for (uint64_t i = 0; i < nPagesToInvalidate; i++) {
      tick = 0;
      req.lpn = dist(gen);
      // writeInternal(req, tick, false);
      writeInternal(req, tick, false);
    }
  }
  else {
    // Random
    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<uint64_t> dist(0, nTotalLogicalPages - 1);

    for (uint64_t i = 0; i < nPagesToInvalidate; i++) {
      tick = 0;
      req.lpn = dist(gen);
      writeInternal(req, tick, false);
      // if(i==1000) break;
    }
  }

  // Report
  nlogicalpagesinSSD = nTotalLogicalPages;
  calculateTotalPages(valid, invalid);  //
  // memset(&ftlStats, 0, sizeof(ftlStats));
  memset(&EDGC, 0, sizeof(EDGC));

  /*for (const auto& entry : table) {
                      std::cout << "Key: " << entry.first << "\t";
                      const auto& vec = entry.second;
                      for (const auto& pair : vec) {
                          std::cout << "  Value: " << pair.first << ", " <<
     pair.second << std::endl;
                      }
                  }*/
  printf("Valid Pages %lu Invalid Page %lu\n", valid, invalid);
  debugprint(LOG_FTL_PAGE_MAPPING, "Filling finished. Page status:");
  debugprint(LOG_FTL_PAGE_MAPPING,
             "  Total valid physical pages: %" PRIu64
             " (%.2f %%, target: %" PRIu64 ", error: %" PRId64 ")",
             valid, valid * 100.f / nTotalLogicalPages, nPagesToWarmup,
             (int64_t)(valid - nPagesToWarmup));
  debugprint(LOG_FTL_PAGE_MAPPING,
             "  Total invalid physical pages: %" PRIu64
             " (%.2f %%, target: %" PRIu64 ", error: %" PRId64 ")",
             invalid, invalid * 100.f / nTotalLogicalPages, nPagesToInvalidate,
             (int64_t)(invalid - nPagesToInvalidate));
  debugprint(LOG_FTL_PAGE_MAPPING, "Initialization finished");
  printf("Ration of free blocks available After Warmup %f nFreeBlocks %u Pages "
         "%lu\n",
         freeBlockRatio(), nFreeBlocks, nFreeBlocks * param.pagesInBlock);
  ;
  printf("totalMappingInMap %ld\n", table.size());
  //  std::exit(0);
// After: printf("Ration of free blocks available After Warmup...");
printf("=== POST WARMUP STATS ===\n");
printf("Free block ratio: %.6f\n", freeBlockRatio());
printf("nFreeBlocks: %u\n", nFreeBlocks);
printf("Free blocks in container: %zu\n", freeBlocks.size());
printf("==========================\n");

// if (oracleRun) {
//     populateOraclePools();
// }

  GCLatencyInfo gcInfo;
  gcInfo.addmappingTime = 0;
  gcInfo.dirtyUpdateTime = 0;
  gcInfo.nandWrite = 0;
  gcInfo.nandRead = 0;

  return true;
}
//////////////////////////////
void PageMapping::loadOracleForTrace() {
    // oracleHotPages.clear();
    // oracleIsHot.clear();

    printf("Oracle: starting loadOracleForTrace()\n");

    if (!oracleRun) {
        printf("Oracle: oracleRun is disabled, skipping load.\n");
        return;
    }

    printf("Oracle: externalFileName = '%s'\n", externalFileName.c_str());

    if (externalFileName.empty()) {
        printf("Oracle: externalFileName empty — cannot load oracle\n");
        return;
    }

    // Extract basename
    std::string base = externalFileName.substr(externalFileName.find_last_of("/\\") + 1);
    size_t dot = base.find_last_of('.');
    if (dot != std::string::npos) base = base.substr(0, dot);

    std::string oracleFilePath = oracleInputDir + "/" + base + "_oracle.txt";

    printf("Oracle: oracleInputDir = '%s'\n", oracleInputDir.c_str());
    printf("Oracle: constructed oracle file path = '%s'\n", oracleFilePath.c_str());

    std::ifstream fin(oracleFilePath);
    if (!fin.is_open()) {
        printf("Oracle: cannot open file at '%s'\n", oracleFilePath.c_str());
        return;
    }

    uint64_t lpn;
    uint64_t cnt;
    uint64_t loaded = 0;

    printf("Oracle: reading oracle file...\n");
    oracleWriteCount.clear();


while (fin >> lpn >> cnt) {
    oracleWriteCount[lpn] = static_cast<uint32_t>(cnt);
    loaded++;
}
fin.close();

printf("Oracle: total %lu entries loaded from file\n", loaded);

    // //std::exit(0);
    // fin.close();

    // printf("Oracle: total %lu entries loaded from file\n", loaded);

    // // build boolean label using threshold
    // for (auto &kv : oracleHotPages) {
    //     oracleIsHot[kv.first] = (kv.second >= oracleHotThreshold);
    // }

    // size_t nHot = 0;
    // for (auto &kv : oracleIsHot) if (kv.second) nHot++;

    // printf("Oracle: %zu hot pages loaded (threshold=%u)\n",
    //        nHot, oracleHotThreshold);

    // if (loaded == 0) {
    //     printf("Oracle: WARNING — no entries loaded from oracle file!\n");
    // }
}
bool PageMapping::isBlockAllocated(uint32_t bid) {
    auto it = blocks.find(bid);
    if (it == blocks.end()) return false; // treat missing block as free
    return it->second.getNextWritePageIndex() >= param.pagesInBlock;
}

bool PageMapping::isValidBlock(uint32_t bid) {
    auto it = blocks.find(bid);
    if (it == blocks.end()) return false; // not found → not valid
    return it->second.getNextWritePageIndex() < param.pagesInBlock;
}
void PageMapping::populateOraclePools() {
    oracleHotFreeBlocks.clear();
    oracleColdFreeBlocks.clear();
        // Initialize indices and IOMap states
    lastHotBlockIndex = 0;
    lastColdBlockIndex = 0;
    lastHotBlockIOMap.reset();   // Reset with proper size
    lastColdBlockIOMap.reset();  // Reset with proper size
    // Use total physical blocks, not just pageCountToMaxPerf
    uint32_t totalBlocks = param.pageCountToMaxPerf;
    uint32_t hotPoolSize = totalBlocks / 2;  // 20% for hot pool
    uint32_t coldPoolSize = totalBlocks - hotPoolSize;  // Remaining for cold

    cout << "Starting oracle pool population with total blocks: " << totalBlocks << endl;
    cout << "Target Hot pool size: " << hotPoolSize << endl;
    cout << "Target Cold pool size: " << coldPoolSize << endl;

    uint32_t hotAssigned = 0;
    uint32_t coldAssigned = 0;

    // First allocate blocks for the hot pool
    for (uint32_t i = 0; i < hotPoolSize && nFreeBlocks > 0; i++) {
        uint32_t blockIndex = getFreeBlock(i % param.pageCountToMaxPerf);
            if (blocks.find(blockIndex) == blocks.end()) {
        printf("[WARN] populateOraclePools: getFreeBlock returned non-present block %u\n", blockIndex);
        continue;
    }
        oracleHotFreeBlocks.push_back(blockIndex);
        blockAllocationId[blockIndex] = true;  // Mark as hot
        hotAssigned++;
        // cout << "Assigned block " << blockIndex << " to HOT pool (" 
        //      << hotAssigned << "/" << hotPoolSize << ")" << endl;
    }

    // Then allocate for cold pool
    for (uint32_t i = 0; i < coldPoolSize && nFreeBlocks > 0; i++) {
        uint32_t blockIndex = getFreeBlock((i + hotPoolSize) % param.pageCountToMaxPerf);
        if (blocks.find(blockIndex) == blocks.end()) {
        printf("[WARN] populateOraclePools: getFreeBlock returned non-present block %u\n", blockIndex);
        continue;
    }
        oracleColdFreeBlocks.push_back(blockIndex);
        blockAllocationId[blockIndex] = false;  // Mark as cold
        coldAssigned++;
        // cout << "Assigned block " << blockIndex << " to COLD pool (" 
        //      << coldAssigned << "/" << coldPoolSize << ")" << endl;
    }

    // cout << "Oracle pools populated:" << endl;
    // cout << "Hot blocks assigned: " << oracleHotFreeBlocks.size() 
    //      << " (target: " << hotPoolSize << ")" << endl;
    // cout << "Cold blocks assigned: " << oracleColdFreeBlocks.size() 
    //      << " (target: " << coldPoolSize << ")" << endl;
    // cout << "Free blocks remaining: " << nFreeBlocks << endl;

    oraclePoolsPopulated = true;
    //std::exit(0);
}
// ---------- getOracleHotBlock ----------
uint32_t PageMapping::getOracleHotBlock(Bitset &iomap) {
    if (oracleHotFreeBlocks.empty()) panic("Hot pool is empty");
    if (iomap.size() != lastHotBlockIOMap.size()) panic("IOMap size mismatch");

    // Handle IO map like baseline
    if (!bRandomTweak || (lastHotBlockIOMap & iomap).any()) {
        lastHotBlockIndex = (lastHotBlockIndex + 1) % oracleHotFreeBlocks.size();
        lastHotBlockIOMap = iomap;
    } else {
        lastHotBlockIOMap |= iomap;
    }

    uint32_t blockToUse = oracleHotFreeBlocks[lastHotBlockIndex];
auto blockIt = blocks.find(blockToUse);

// Validate block
if (blockIt == blocks.end() || !blockAllocationId.count(blockToUse) || !blockAllocationId[blockToUse]) {
    printf("[WARN] Hot block %u invalid or erased, replacing with a free block\n", blockToUse);
    
    // Get a new valid block
    blockToUse = getFreeBlock(lastHotBlockIndex % param.pageCountToMaxPerf);

    // Ensure the block actually exists in blocks map
    auto newBlockIt = blocks.find(blockToUse);
    if (newBlockIt == blocks.end()) {
        panic("Replacement hot block %u missing in blocks map", blockToUse);
    }

    oracleHotFreeBlocks[lastHotBlockIndex] = blockToUse;
    blockAllocationId[blockToUse] = true;
    blockIt = newBlockIt;  // update iterator!
}

// Now safe to use
if (blockIt->second.getNextWritePageIndex() == param.pagesInBlock) {
    uint32_t replacement = getFreeBlock(lastHotBlockIndex % param.pageCountToMaxPerf);
    
    auto replacementIt = blocks.find(replacement);
    if (replacementIt == blocks.end()) {
        panic("Replacement hot block %u missing in blocks map", replacement);
    }

    oracleHotFreeBlocks[lastHotBlockIndex] = replacement;
    blockAllocationId[replacement] = true;
    blockIt = replacementIt;
    blockToUse = replacement;
    bReclaimMore = true;
}

return blockToUse;
}

uint32_t PageMapping::getOracleColdBlock(Bitset &iomap) {
    if (oracleColdFreeBlocks.empty()) panic("Cold pool is empty");
    if (iomap.size() != lastColdBlockIOMap.size()) panic("IOMap size mismatch");

    // Handle IO map like baseline
    if (!bRandomTweak || (lastColdBlockIOMap & iomap).any()) {
        lastColdBlockIndex = (lastColdBlockIndex + 1) % oracleColdFreeBlocks.size();
        lastColdBlockIOMap = iomap;
    } else {
        lastColdBlockIOMap |= iomap;
    }

    uint32_t blockToUse = oracleColdFreeBlocks[lastColdBlockIndex];
    auto blockIt = blocks.find(blockToUse);

    // Validate block: must exist and be marked cold
    if (blockIt == blocks.end() || !blockAllocationId.count(blockToUse) || blockAllocationId[blockToUse]) {
        printf("[WARN] Cold block %u invalid or erased, replacing with a free block\n", blockToUse);
        blockToUse = getFreeBlock((lastColdBlockIndex + oracleHotFreeBlocks.size()) % param.pageCountToMaxPerf);

        auto newBlockIt = blocks.find(blockToUse);
        if (newBlockIt == blocks.end()) {
            panic("Replacement cold block %u missing in blocks map", blockToUse);
        }

        oracleColdFreeBlocks[lastColdBlockIndex] = blockToUse;
        blockAllocationId[blockToUse] = false;
        blockIt = newBlockIt;
    }

    // Handle full block
    if (blockIt->second.getNextWritePageIndex() == param.pagesInBlock) {
        uint32_t replacement = getFreeBlock((lastColdBlockIndex + oracleHotFreeBlocks.size()) % param.pageCountToMaxPerf);

        auto replacementIt = blocks.find(replacement);
        if (replacementIt == blocks.end()) {
            panic("Replacement cold block %u missing in blocks map", replacement);
        }

        oracleColdFreeBlocks[lastColdBlockIndex] = replacement;
        blockAllocationId[replacement] = false;
        blockIt = replacementIt;
        blockToUse = replacement;
        bReclaimMore = true;
    }

    return blockToUse;
}



// // ---------- getOracleHotBlock ----------
// uint32_t PageMapping::getOracleHotBlock(Bitset &iomap) {
//     if (oracleHotFreeBlocks.empty()) {
//         panic("No hot blocks available");
//     }

//     if (!bRandomTweak || (lastHotBlockIOMap & iomap).any()) {
//         lastHotBlockIndex++;
//         if (lastHotBlockIndex >= oracleHotFreeBlocks.size()) {
//             lastHotBlockIndex = 0;
//         }
//         lastHotBlockIOMap = iomap;
//     } else {
//         lastHotBlockIOMap |= iomap;
//     }

//     return oracleHotFreeBlocks[lastHotBlockIndex];
// }

// uint32_t PageMapping::getOracleColdBlock(Bitset &iomap) {
//     if (oracleColdFreeBlocks.empty()) {
//         panic("No cold blocks available");
//     }

//     if (!bRandomTweak || (lastColdBlockIOMap & iomap).any()) {
//         lastColdBlockIndex++;
//         if (lastColdBlockIndex >= oracleColdFreeBlocks.size()) {
//             lastColdBlockIndex = 0;
//         }
//         lastColdBlockIOMap = iomap;
//     } else {
//         lastColdBlockIOMap |= iomap;
//     }

//     return oracleColdFreeBlocks[lastColdBlockIndex];
// }



void PageMapping::read(Request &req, uint64_t &tick) {
  uint64_t begin = tick;
  if(iclRequests % 1000000 ==0)
    {
      std::cout<<" Completed "<<iclRequests<<"\n";
    }
  // createOptimalMal(req.lpn);
  ftlStats.ftlReadStartTime = begin;
  if (req.ioFlag.count() > 0) {
    readInternal(req, tick);
    ftlStats.TotalFtlReadRequests++;
    debugprint(LOG_FTL_PAGE_MAPPING,
               "READ  | LPN %" PRIu64 " | %" PRIu64 " - %" PRIu64 " (%" PRIu64
               ")",
               req.lpn, begin, tick, tick - begin);
  }
  else {
    warn("FTL got empty request");
  }

  if (victimSelectionPolicy == 5) {
    callBlockResetFunction(tick);
  }

  tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::READ);
  // printf(" AFter REad %lu Cached Page Count
  // %lu\n",req.lpn,getBlockCachedPageCount()); printf("CachedPages
  // %u\n",getAllCachedPagesCount());
  if (tick < ftlStats.ftlLastTick) {
    ftlStats.ftlTimeClashReads++;
    // return;
  }
  if (ftlStats.ftlReadStartTime < ftlStats.ftlLastTick) {
    ftlStats.ftlreadTime += tick - ftlStats.ftlLastTick;
  }
  else {
    ftlStats.ftlreadTime += tick - ftlStats.ftlReadStartTime;
  }

  ftlStats.ftlLastTick = tick;
}
void PageMapping ::undoCached(uint64_t lpn) {
  auto mappingList =
      table.find(lpn);  // mappinglist is the iterator of the table.
  std::unordered_map<uint32_t, Block>::iterator block;

  if (mappingList != table.end()) {  // agr entry mil gayi
    // printf("In write Mapping found for the LPN %lu\n",req.lpn);
    for (uint32_t idx = 0; idx < bitsetSize; idx++) {
      auto &mapping = mappingList->second.at(idx);

      if (mapping.first < param.totalPhysicalBlocks &&  // blockid and
          mapping.second < param.pagesInBlock) {        // page id
        block = blocks.find(mapping.first);
        if (block != blocks.end()) {
          if (block->second.isCached(mapping.second)) {
            CurrentCachedPages--;
            block->second.deCache(
                mapping.second);  // this function is for the page which has was
                                  // not dirty but has been undone
          }

          undoCaching++;
        }
      }
    }
  }
}
uint32_t PageMapping::getAllCachedPagesCount() {
  uint32_t AllCachedPageCount = 0;
  for (auto iter : blocks) {
    AllCachedPageCount += iter.second.getCachedPageCount();
  }
  return AllCachedPageCount;
}

uint32_t PageMapping ::getFlashPageWriteFrequency(uint64_t address) {
  accessQueueForNand.push_back(address);
  FlashWriteAddressFrequencyMap[address]++;

  // If the queue size exceeds the window, remove the oldest entry
  if (accessQueueForNand.size() > queueSize) {
    uint64_t oldestAddress = accessQueueForNand.front();
    accessQueueForNand.pop_front();
    FlashWriteAddressFrequencyMap[oldestAddress]--;

    // If the frequency of the oldest address drops to 0, remove it from the
    // hashmap
    if (FlashWriteAddressFrequencyMap[oldestAddress] == 0) {
      FlashWriteAddressFrequencyMap.erase(oldestAddress);
    }
  }

  return FlashWriteAddressFrequencyMap[address];
}

uint64_t PageMapping ::returnRecencyValueOfPage(uint64_t lpn) {
  // uint64_t recentValue =0;
  // if(CacheAccessMap.find(lpn) != CacheAccessMap.end()) // if the page is
  // already accessed
  // {

  //   auto iter = CacheAccessMap[lpn].elements;
  //   if(!iter.empty()){
  // if (iter.size() > 1) {
  //       recentValue = iter[iter.size() - 2]; // Access the second-to-last
  //       element
  //   }
  //   }
  //   else
  //   {
  //     recentValue = iter.back();
  //   }

  // }
  // else
  // {
  //     recentValue = 0;
  // }
  // return recentValue ;
  uint64_t recentValue = 0;

  if (CacheAccessMap.find(lpn) != CacheAccessMap.end()) {
    auto &elements = CacheAccessMap[lpn].elements;
    // printf(" LPN %lu Size %ld\n",lpn,elements.size());

    // for (const auto& elem : elements) { // Iterate through the elements
    //     std::cout << lpn<<" "<<elem << " ";       // Print each element
    // }
    // std::cout << std::endl;

    if (elements.size() >= 2) {
      // Access the second-to-last element using back() and subtracting the
      // index offset
      recentValue = *(elements.end() - 2);
      // recentValue = elements.back();
    }
    else {
      // If there is only one element, return the last element
      // recentValue = elements.back();
      recentValue = 0;
    }
  }
  else {
    // If the vector is empty
    recentValue = 0;
    // printf(" LPN Notfound %lu Req
    // %lu\n",lpn,ftlStats.pageWriteRequestToNand);
  }

  return recentValue;
}
void PageMapping::createOptimalMal(uint64_t lpn) {
  if (CacheAccessMap.find(lpn) !=
      CacheAccessMap.end())  // if the page is already accessed

  {
    auto iter = CacheAccessMap[lpn].elements;
    if (!iter.empty()) {
      CacheAccessMap[lpn].elements.push_back(
          ftlStats.pageWriteRequestToNand);  // append the distance
      CacheAccessMap[lpn].size = CacheAccessMap[lpn].elements.size();
    }
  }
  else {
    CacheAccessMap[lpn].elements.push_back(
        0);  // this is first time comming entry
    CacheAccessMap[lpn].size = CacheAccessMap[lpn].elements.size();
  }
}
void PageMapping::FilllastWriteSequenceMap(uint64_t lpn) {
  lastWriteSeqNumberMap[lpn] = ftlStats.pageWriteRequestToNand;
}
uint32_t PageMapping::findlastUpdateSequence(uint64_t lpn) {
  auto iter = lastWriteSeqNumberMap.find(lpn);
  if (iter != lastWriteSeqNumberMap.end())  // if the page is already accessed

  {
    return iter->second;
  }
  else {
    return 0;
  }
}
uint32_t PageMapping ::getLabelForNand(uint64_t address) {
  auto iter = optimalMap.find(address);
  if (iter != optimalMap.end()) {
    size_t vectorSize = iter->second.size;
    // std::cout<<optimalMap[address]<<"  "<<optimalMap[address].size<<endl;
    // printf("%lu %lu %ld %ld\n",iter->first,address,optimalMap[address].size,
    // iter->second.size);
    // printf("Adrees %lu VectorSize %ld\n",address,vectorSize);
    if (vectorSize < 2)  // cold  // if it dead page
    {
      return 0;  // if  it is cold it will return a 0
    }
    else {
      return 1;
    }
  }
  else {
    return 1;
  }
}
void PageMapping ::extractFreaturesFromFlashWrites(uint64_t lpn) {
  if (ftlStats.pageWriteRequestToNand == 1) {
    // trainRandomForestModel(rf);
   // trainModel(dt);
  }
  iofeatures flashWriteFeatures;
  flashWriteFeatures.frequency = getFlashPageWriteFrequency(lpn);
  flashWriteFeatures.lpa = lpn;
  uint64_t getRecency = returnRecencyValueOfPage(lpn);
  if (getRecency) {
    flashWriteFeatures.recency = (ftlStats.pageWriteRequestToNand - getRecency);
  }

  else {
    flashWriteFeatures.recency = (getRecency);
  }
  if (flashWriteFeatures.frequency == 1) {
    flashWriteFeatures.recency = 0;
  }

  const double alpha = 0.7;  // Weight for frequency
  const double beta = 0.3;   // Weight for recency

  // Calculate the temperature factor (T) based on the given formula
  double temperatureFactor = alpha * flashWriteFeatures.frequency +
                             beta * (1.0 / (1.0 + flashWriteFeatures.recency));

  // double alpha = 0.7; // Weight for frequency
  // double beta = 0.3;  // Weight for recency

  // double frequencyNormalized =
  // static_cast<double>(flashWriteFeatures.frequency) /
  //                              (flashWriteFeatures.frequency + 1); //
  //                              Normalized frequency
  // double recencyNormalized = 1.0 / (flashWriteFeatures.recency + 1); //
  // Normalized recency

  // double temperatureFactor = (alpha * frequencyNormalized) + (beta *
  // recencyNormalized); Store or use the calculated temperature factor as
  // needed
  flashWriteFeatures.periodValue = temperatureFactor;

  if ((policyUsedForHotCold == 1) || (policyUsedForHotCold == 2)) {
    flashWriteFeatures.label = (flashWriteFeatures.frequency > 1) ? 1 : 0;  //
  }
  else {
    flashWriteFeatures.label = getLabelForNand(lpn);  // thi is for dynamicML
  }
  // f
  //
  // labeledRequestQueue.push(flashWriteFeatures);

  PageWriteDatasetMap[lpn] = flashWriteFeatures;
  // printf("LPN %lu FlashWrite %lu Frequency %u recencey %u RVR %lu\n",lpn,
  // ftlStats.pageWriteRequestToNand,
  // flashWriteFeatures.frequency,flashWriteFeatures.recency,getRecency);
  if (PageWriteDatasetMap.size() % queueSize == 0) {
    generateDataSetForHotCold();
    // trainRandomForestModel(rf);
   // trainModel(dt);
    // doLabelingByKmeans();
    // printf("Finished %lu Reqsts mapsize %ld\n",
    // ftlStats.pageWriteRequestToNand,PageWriteDatasetMap.size());
    PageWriteDatasetMap.clear();
    // std::exit(0);
  }

  // return flashWriteFeatures.label;
  // ftlStats.mlLabelHotCold =
  // predictWithDecisionTree(dt,flashWriteFeatures.frequency,flashWriteFeatures.recency);
  // ftlStats.mlLabelHotCold = flashWriteFeatures.label;
  // ftlStats.mlLabelHotCold = getLabelForNand(lpn);
  if (policyUsedForHotCold == 1) {
    // printf("In the policy 1\n");

    ftlStats.mlLabelHotCold = flashWriteFeatures.label;
  }
  else if (policyUsedForHotCold == 2) {
    // printf("In the policy 2\n");
    // ftlStats.mlLabelHotCold = predictWithDecisionTree(
    //     dt, flashWriteFeatures.frequency, flashWriteFeatures.recency);
  }
  else {
    // printf("Polciy 3\n");
    // ftlStats.mlLabelHotCold =
    // predictWithDecisionTree(dt,flashWriteFeatures.frequency,flashWriteFeatures.recency);
    // ftlStats.mlLabelHotCold = predictWithDecisionTree2(
    //     dt, flashWriteFeatures.frequency, flashWriteFeatures.recency,
    //     flashWriteFeatures.periodValue);
    // ftlStats.mlLabelHotCold =
    // predictWithRF2(rf,flashWriteFeatures.frequency,flashWriteFeatures.recency,flashWriteFeatures.periodValue);
  }
}
// size_t PageMapping ::predictWithRandomForest(
//     const mlpack::tree::RandomForest<> &rf, uint32_t frequency,
//     uint32_t recency) {
//   // Prepare the input feature as a column vector (1 data point, 2 features)
//   arma::mat testPoint = {
//       {static_cast<double>(frequency), static_cast<double>(recency)}};
//   // testPoint = testPoint.t(); // Transpose to make it 2x1

//   // To store the predicted label
//   arma::Row<size_t> prediction;

//   // Predict the label using the Random Forest model
//   rf.Classify(testPoint, prediction);

//   // Return the predicted label
//   return prediction[0];
// }
// size_t PageMapping ::predictWithDecisionTree(
//     const mlpack::tree::DecisionTree<> &dt, uint32_t frequency,
//     uint32_t recency) {
//   // Prepare the input feature as a column vector (1 data point, 2 features)
//   arma::mat testPoint = {
//       {static_cast<double>(frequency), static_cast<double>(recency)}};
//   // testPoint = testPoint.t(); // Transpose to make it 2x1

//   // To store the predicted label
//   arma::Row<size_t> prediction;

//   // Predict the label using the Random Forest model
//   dt.Classify(testPoint, prediction);

//   // Return the predicted label
//   return prediction[0];
// }
// size_t PageMapping::predictWithDecisionTree2(
//     const mlpack::tree::DecisionTree<> &dt, uint32_t frequency,
//     uint32_t recency, double temperatureFactor) {
//   // Prepare the input feature as a column vector (1 data point, 3 features)
//   arma::mat testPoint = {{static_cast<double>(frequency),
//                           static_cast<double>(recency), temperatureFactor}};

//   // To store the predicted label
//   arma::Row<size_t> prediction;
//   // auto start = std::chrono::high_resolution_clock::now();

//   // Predict the label using the Random Forest model

//   dt.Classify(testPoint, prediction);
//   // End timing
//   // auto end = std::chrono::high_resolution_clock::now();

//   // Calculate elapsed time in milliseconds
//   // auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end -
//   // start).count();

//   // Print or log the time taken for the prediction
//   // std::cout << "Time taken for prediction: " << duration << " milliseconds"
//   // << std::endl; Predict the label using the Decision Tree model

//   // Return the predicted label
//   return prediction[0];
// }
// size_t PageMapping::predictWithRF2(const mlpack::tree::RandomForest<> &rf,
//                                    uint32_t frequency, uint32_t recency,
//                                    double temperatureFactor) {
//   // Prepare the input feature as a column vector (1 data point, 3 features)
//   arma::mat testPoint = {{static_cast<double>(frequency),
//                           static_cast<double>(recency), temperatureFactor}};

//   // To store the predicted label
//   arma::Row<size_t> prediction;

//   // Predict the label using the Decision Tree model
//   // rf.Classify(testPoint, prediction);
//   // Start timing

//   rf.Classify(testPoint, prediction);
//   // Return the predicted label

//   // auto start = std::chrono::high_resolution_clock::now();

//   //     // End timing
//   //     auto end = std::chrono::high_resolution_clock::now();

//   //     // Calculate elapsed time in milliseconds
//   //     auto duration =
//   //     std::chrono::duration_cast<std::chrono::nanoseconds>(end -
//   //     start).count();

//   //     // Print or log the time taken for the prediction
//   //     std::cout << "Time taken for prediction: " << duration << "
//   //     nanosecoonds" << std::endl;
//   // Predict the label using the Decision Tree model

//   return prediction[0];
// }

// bool PageMapping ::trainRandomForestModel(mlpack::tree::RandomForest<> &rf) {
//   // Load data from file
//   arma::mat data;
//   if (!mlpack::data::Load("/home/waqar/MLCache/hm_0.txt", data, false,
//                           true)) {  // `false` because no header row
//     std::cerr << "Error: Could not load data." << std::endl;
//     return false;
//   }

//   // Separate features and labels
//   arma::mat features = data.rows(
//       1, data.n_rows - 2);  // All rows except the last one for features
//   arma::Row<size_t> labels = arma::conv_to<arma::Row<size_t>>::from(
//       data.row(data.n_rows - 1));  // Last row as labels

//   // Define number of classes and number of trees in the forest
//   const size_t numClasses = 2;
//   const size_t numTrees = 3;

//   // auto start = std::chrono::high_resolution_clock::now();

//   rf.Train(features, labels, numClasses, numTrees);
//   //     // End timing
//   //     auto end = std::chrono::high_resolution_clock::now();

//   //     // Calculate elapsed time in milliseconds
//   //     auto duration =
//   //     std::chrono::duration_cast<std::chrono::nanoseconds>(end -
//   //     start).count();

//   //     // Print or log the time taken for the prediction
//   //     std::cout << "Time taken for prediction: " << duration << "
//   //     nanosecoonds" << std::endl;

//   //     std::cout << "Random Forest model trained successfully." << std::endl;
//   return true;
// }

// bool PageMapping ::trainModel(mlpack::tree::DecisionTree<> &dt) {
//   // Load data from file
//   std::string filename = externalFileName;
//   size_t lastSlash = filename.find_last_of("/\\");
//   if (lastSlash != std::string::npos) {
//     filename = filename.substr(lastSlash + 1);  // Extract filename
//   }
//   std::string fullFilePath = "/home/waqar/MLCache/";
//   //  std::string IntermediateFile =
//   //  "/home/waqar/MLCache/HM_intermediateFiles/";
//   fullFilePath += filename;
//   arma::mat data;
//   if (!mlpack::data::Load(fullFilePath, data, false,
//                           true)) {  // `false` because no header row
//     std::cerr << "Error: Could not load data." << std::endl;
//     return false;
//   }

//   // Check the size of the data loaded
//   // std::cout << "Data size: " << data.n_rows << " rows, " << data.n_cols << "
//   // columns." << std::endl;

//   // Separate features and labels
//   arma::mat features = data.rows(
//       1, data.n_rows - 2);  // All rows except the last one for features
//   arma::Row<size_t> labels = arma::conv_to<arma::Row<size_t>>::from(
//       data.row(data.n_rows - 1));  // Last row as labels

//   // Define the number of classes (adjust based on your dataset)
//   const size_t numClasses = 2;  // Adjust based on your dataset

//   // Train a Decision Tree model
//   dt.Train(features, labels, numClasses);

//   // std::cout << "Model trained successfully." << std::endl;
//   return true;
// }

// bool PageMapping ::doLabelingByKmeans() {
//   // std::string filename = "/home/waqar/MLCache/hm_0.txt";
//   // arma::mat data;
//   //     if (!mlpack::data::Load(filename, data, false, true)) {  // `false`
//   //     because no header row
//   //         std::cerr << "Error: Could not load data." << std::endl;
//   //         return false;
//   //     }

//   //     // Check the size of the data loaded
//   //     std::cout << "Data size: " << data.n_rows << " rows, " << data.n_cols
//   //     << " columns." << std::endl; const size_t numClusters = 2;
//   // arma::mat features = data.cols(1, 2);
//   //     // To store cluster assignments
//   //     arma::Row<size_t> assignments;

//   //     // Initialize K-Means instance
//   //     mlpack::kmeans::KMeans<> kmeans;

//   //     // Perform K-Means clustering
//   //     kmeans.Cluster(data, numClusters, assignments);

//   //     // Print results
//   //     for (size_t i = 0; i < assignments.n_elem; ++i) {
//   //         std::cout << "Point " << i << " assigned to cluster " <<
//   //         assignments[i] << std::endl;
//   //     }

//   //     // Optionally, save the results to a file
//   //     assignments.save("/home/waqar/MLCache/assignments.csv",
//   //     arma::csv_ascii);

//   //     return 0;
//   // Load dataset
//   arma::mat data;
//   if (!mlpack::data::Load("/home/waqar/MLCache/hm_0.txt", data)) {
//     std::cerr << "Error loading data file!" << std::endl;
//     return -1;
//   }

//   // Remove the first column (index) and only keep the last two columns
//   arma::mat features =
//       data.rows(1, 2);  // Select the last two rows (features only)
//   cout << "Feature Rows  " << features.n_rows << " Columnns " << features.n_cols
//        << std::endl;

//   // Transpose the matrix if data points are rows instead of columns
//   // features = features.t(); // Transpose to make columns data points

//   // Number of clusters
//   const size_t numClusters = 2;

//   // To store cluster assignments
//   arma::Row<size_t> assignments;

//   // Initialize K-Means instance
//   mlpack::kmeans::KMeans<> kmeans;

//   // Perform K-Means clustering
//   kmeans.Cluster(features, numClusters, assignments);
//   std::cout << std::fixed
//             << std::setprecision(0);  // This ensures the output is displayed
//                                       // without scientific notation

//   // Print results
//   for (size_t i = 0; i < assignments.n_elem; ++i) {
//     // Print the index (first column of the dataset) and the corresponding
//     // cluster assignment
//     // std::cout << "Point " << data(0, i) << " assigned to cluster " <<
//     // assignments[i] << std::endl;
//     std::cout << data(0, i) << "," << data(1, i) << "," << data(2, i) << ","
//               << assignments[i] << std::endl;
//   }

//   // Optionally, save the results to a file
//   assignments.save("/home/waqar/MLCache/assignments.csv", arma::csv_ascii);

//   return 0;
// }
void PageMapping ::generateDataSetForHotCold() {
  // Step 1: Call the Python script to generate the C code
  // Open a file for writing
  std::string filename = externalFileName;
  size_t lastSlash = filename.find_last_of("/\\");
  if (lastSlash != std::string::npos) {
    filename = filename.substr(lastSlash + 1);  // Extract filename
  }
  std::string fullFilePath = "/home/waqar/MLCache/";
  //  std::string IntermediateFile =
  //  "/home/waqar/MLCache/HM_intermediateFiles/";
  fullFilePath += filename;
  // IntermediateFile += std::to_string(caching.fileIndex++) + "_" + filename;;

  // std::cout<<"\n Handling the IO"<<endl;
  std::ofstream outFile(fullFilePath);
  // std::ofstream intermeidateFilePointer(IntermediateFile);

  if (!outFile) {
    std::cerr << "Error opening file for writing" << std::endl;
    return;
  }
  //  if (!intermeidateFilePointer) {
  //     std::cerr << "Error opening file for writing intermeidateFilePointer"
  //     << std::endl; return;
  // }

  // Copy the global queue to a temporary queue to preserve the original
  // printf("QueueSize %ld \n",labeledRequestQueue.size() );
  // std::queue<iofeatures> tempQueue = labeledRequestQueue;

  // // Iterate through the temporary queue
  // while (!tempQueue.empty()) {
  //     iofeatures features = tempQueue.front();
  //     tempQueue.pop();

  //     // Write the fields to the fileq
  //     outFile << features.lpa <<","
  //             << features.frequency << ","
  //             << features.recency << std::endl;
  //             // << features.periodValue << ","
  //             // << features.distance << ","
  //             // << features.accessCount << ","
  //             // << features.AccessSize << ","
  //             // << features.label << std::endl;
  //     // intermeidateFilePointer << features.lpa <<","
  //     //         << features.frequency << ","
  //     //         << features.recency << ","
  //     //         << features.periodValue << ","
  //     //         << features.distance << ","
  //     //         << features.accessCount << ","
  //     //         << features.AccessSize << ","
  //     //         << features.label << std::endl;
  // }
  for (auto iter : PageWriteDatasetMap) {
    outFile << iter.first << "," << iter.second.frequency << ","
            << iter.second.recency << "," << iter.second.periodValue << ","
            << iter.second.label << std::endl;
  }
  // Close the file
  outFile.close();
  // intermeidateFilePointer.close();
  //  double input[] = {0};
  // score(input, true);
  // double output[2] = {0};
  // printf("File has been written first time\n");
  // std::exit(0);
  // int ret = system("python3
  // /home/waqar/MLCache/SimpleSSD-Standalone/TrainingCache.py"); std::string
  // command = "python3 /home/waqar/MLCache/SimpleSSD-Standalone/mlCacheTree.py
  // " + fullFilePath; int ret = system(command.c_str());

  // Step 2: Recompile the project (or just the changed files)
  // if (ret == 0) {
  //     // std::cout << "Python script executed successfully. Now
  //     recompiling..." << std::endl;
  //     // //ret = system("make");  // Recompile the project using the Makefile
  //     // if (ret == 0) {
  //     //     std::cout << "Recompilation successful!" << std::endl;
  //     // } else {
  //     //     std::cerr << "Recompilation failed!" << std::endl;
  //     // }
  // } else {
  //     std::cerr << "Python script execution failed!" << std::endl;
  // }
}

void PageMapping::write(Request &req, uint64_t &tick) {
  uint64_t begin = tick;
  ftlStats.pageWriteRequestToNand++;
  // createOptimalMal(req.lpn);
  //    if(!useOptimalhotCold || (policyUsedForHotCold != 0)||
  //    (policyUsedForHotCold != 4)  ) // if  it is not optimal polity then
  //    extract features
  //    {
  //          extractFreaturesFromFlashWrites(req.lpn);

  //    }
  //    else // if it is optimal policy then directly get the label
  //    {
  //     ftlStats.mlLabelHotCold = getLabelForNand(req.lpn);
  //    }

  //  uint32_t lastupdateValue = findlastUpdateSequence(req.lpn);
  //  if(lastupdateValue == 0)
  //  {
  //     updateDistanceMap[0]++;
  //  }
  //  else if((ftlStats.pageWriteRequestToNand - lastupdateValue)> 0 &&
  //  (ftlStats.pageWriteRequestToNand - lastupdateValue) < 1000)
  //  {
  //        updateDistanceMap[1000]++;

  //  }
  //  else if((ftlStats.pageWriteRequestToNand - lastupdateValue)> 1000 &&
  //  (ftlStats.pageWriteRequestToNand - lastupdateValue) < 2000)
  //  {
  //        updateDistanceMap[2000]++;

  //  }
  //  else if((ftlStats.pageWriteRequestToNand - lastupdateValue)> 2000 &&
  //  (ftlStats.pageWriteRequestToNand - lastupdateValue) < 5000)
  //  {
  //        updateDistanceMap[5000]++;

  //  }
  //  else
  //  {
  //    updateDistanceMap[10000]++;
  //  }
  // FilllastWriteSequenceMap(req.lpn);

  ftlStats.ftllWriteStartTime = begin;
  if (req.ioFlag.count() > 0) {
    writeInternal(req, tick);
    ftlStats.flashWriteRequests++;
    ftlStats.TotalFtlWriteRequests++;
    debugprint(LOG_FTL_PAGE_MAPPING,
               "WRITE | LPN %" PRIu64 " | %" PRIu64 " - %" PRIu64 " (%" PRIu64
               ")",
               req.lpn, begin, tick, tick - begin);
  }
  else {
    warn("FTL got empty request");
  }

  tick += applyLatency(CPU::FTL__PAGE_MAPPING,
                       CPU::WRITE);  // gc ka time isi ma ho chaiye
                                     // printf("CachedPages
                                     // InWrite%u\n",getAllCachedPagesCount());

  if (eraser) {
    // printf("LastGCTick %lu Now Tick %lu after GC %d\n",lastGCTick ,tick,
    // gcCounter);
    myBusyArray[2]++;
  }
  if (tick < ftlStats.ftlLastTick) {
    ftlStats.ftlTimeClash++;
    // return;
  }
  if (ftlStats.ftllWriteStartTime < ftlStats.ftlLastTick) {
    totalWriteTime += tick - ftlStats.ftlLastTick;
  }
  else {
    ftlStats.ftlWriteTime += tick - ftlStats.ftllWriteStartTime;
  }

  ftlStats.ftlLastTick = tick;
}

void PageMapping::trim(Request &req, uint64_t &tick) {
  uint64_t begin = tick;

  trimInternal(req, tick);

  debugprint(LOG_FTL_PAGE_MAPPING,
             "TRIM  | LPN %" PRIu64 " | %" PRIu64 " - %" PRIu64 " (%" PRIu64
             ")",
             req.lpn, begin, tick, tick - begin);

  tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::TRIM);
}

void PageMapping::format(LPNRange &range, uint64_t &tick) {  //
  PAL::Request req(param.ioUnitInPage);
  std::vector<uint32_t> list;

  req.ioFlag.set();

  for (auto iter = table.begin(); iter != table.end();) {
    if (iter->first >= range.slpn && iter->first < range.slpn + range.nlp) {
      auto &mappingList = iter->second;

      // Do trim
      for (uint32_t idx = 0; idx < bitsetSize; idx++) {
        auto &mapping = mappingList.at(idx);
        auto block = blocks.find(mapping.first);

        if (block == blocks.end()) {
          panic("Block is not in use");
        }

        block->second.invalidate(mapping.second, idx);

        // Collect block indices
        list.push_back(mapping.first);
      }

      iter = table.erase(iter);
    }
    else {
      iter++;
    }
  }

  // Get blocks to erase
  std::sort(list.begin(), list.end());  // victim block
  auto last = std::unique(list.begin(), list.end());
  list.erase(last, list.end());

  // Do GC only in specified blocks
  doGarbageCollection(list, tick);

  tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::FORMAT);
}

Status *PageMapping::getStatus(uint64_t lpnBegin, uint64_t lpnEnd) {
  status.freePhysicalBlocks = nFreeBlocks;

  if (lpnBegin == 0 && lpnEnd >= status.totalLogicalPages) {
    status.mappedLogicalPages = table.size();
  }
  else {
    status.mappedLogicalPages = 0;

    for (uint64_t lpn = lpnBegin; lpn < lpnEnd; lpn++) {
      if (table.count(lpn) > 0) {
        status.mappedLogicalPages++;
      }
    }
  }

  return &status;
}

float PageMapping::freeBlockRatio() {
  return (float)nFreeBlocks / param.totalPhysicalBlocks;
}

void PageMapping::resetBlockAccesCount() {
  // Check if 5 minutes have passed
  for (auto &block : blocks) {
    block.second.setBlockAccessCountZero();
  }

  // Update the start time to the current time
}
// uint32_t PageMapping::convertBlockIdx(uint32_t blockIdx) {
//   return blockIdx % param.pageCountToMaxPerf;
// }

uint32_t PageMapping::getFreeBlock(uint32_t idx) {    //main function
  uint32_t blockIndex = 0; 

  if (idx >= param.pageCountToMaxPerf) {
    panic("Index out of range");
  }
  // printf("n Free blocks %u\n",nFreeBlocks);
  if (nFreeBlocks > 0) {
    // Search block which is blockIdx % param.pageCountToMaxPerf == idx
    auto iter = freeBlocks.begin();

    for (; iter != freeBlocks.end(); iter++) {
      blockIndex = iter->getBlockIndex();

      if (blockIndex % param.pageCountToMaxPerf == idx) {
        break;
      }
    }
    // printf("ReqBlockId %u gerblockid %u BlockSize %ld LastFreeBlocks %ld
    // NfreeBlocks
    // %ld\n",idx,blockIndex,blocks.size(),lastFreeBlock.size(),freeBlocks.size());
    // Sanity check
    if (iter == freeBlocks.end()) {
      // Just use first one
      iter = freeBlocks.begin();
      blockIndex = iter->getBlockIndex();
    }

    // Insert found block to block list
    if (blocks.find(blockIndex) != blocks.end()) {
      panic("Corrupted");
    }

    blocks.emplace(blockIndex, std::move(*iter));// new blocks id is put in the blocks

    freeBlocks.erase(iter);
    nFreeBlocks--;
  }
  else {
    printf("GC count is %d IO Count : %ld ftlWrites %u ColdReq %u HotReq %u "
           "hotBlocks %u Cold Blocks %u \n",
           gcCounter, iclRequests, ftlStats.flashWriteRequests,
           ftlStats.blockUsage[0], ftlStats.blockUsage[1],
           ftlStats.blockIsHotCold[5], ftlStats.blockIsHotCold[4]);
    printf("%u %u %u %u %u %u\n", ftlStats.ConsecutiveOrSequentail[0],
           ftlStats.ConsecutiveOrSequentail[1],
           ftlStats.ConsecutiveOrSequentail[2],
           ftlStats.ConsecutiveOrSequentail[3],
           ftlStats.ConsecutiveOrSequentail[4],
           ftlStats.ConsecutiveOrSequentail[5]);
    printFtlStats();
    panic("No free block left");
  }

  return blockIndex;
}

uint32_t PageMapping::getLastFreeBlock(              //main function
    Bitset &iomap) {  // this is the information about the new fee block..
  if (!bRandomTweak || (lastFreeBlockIOMap & iomap).any()) {
    // Update lastFreeBlockIndex
    lastFreeBlockIndex++;

    if (lastFreeBlockIndex == param.pageCountToMaxPerf) {
      lastFreeBlockIndex = 0;
    }

    lastFreeBlockIOMap = iomap;
  }
  else {
    lastFreeBlockIOMap |= iomap;
  }

  auto it = std::find(erased_block_id.begin(), erased_block_id.end(),
                      lastFreeBlock.at(lastFreeBlockIndex));
  // if (it != erased_block_id.end()) {  // if this block is already erased!
  //   uint32_t erased_block = lastFreeBlock.at(lastFreeBlockIndex);
  //   lastFreeBlock.at(lastFreeBlockIndex) =
  //       getFreeBlock(lastFreeBlockIndex);  // get a new block//
  //   erased_block_id.erase(std::remove(erased_block_id.begin(),
  //                                     erased_block_id.end(), erased_block),
  //                         erased_block_id.end());
  // }
  if (it != erased_block_id.end() && (blocks.find(lastFreeBlock.at(lastFreeBlockIndex)) == blocks.end())) {// if this block is already erased!
    //printf("******BlockPresentInList %u GC %lu Writes %lu IOCount %ld\n",lastFreeBlock.at(lastFreeBlockIndex),gcCounter,ftlStats.TotalFtlWriteRequests,myIoCount);

    // uint32_t erased_block=lastFreeBlock.at(lastFreeBlockIndex);
     lastFreeBlock.at(lastFreeBlockIndex) = getFreeBlock(lastFreeBlockIndex);// get a new block//
    // erased_block_id.erase(std::remove(erased_block_id.begin(), erased_block_id.end(), erased_block), erased_block_id.end());
      } 

  auto freeBlock = blocks.find(lastFreeBlock.at(lastFreeBlockIndex));

  // Sanity check
  if (freeBlock == blocks.end()) {
    panic("Corrupted");
  }

  if (freeBlock->second.getNextWritePageIndex() == param.pagesInBlock) {
    lastFreeBlock.at(lastFreeBlockIndex) = getFreeBlock(lastFreeBlockIndex);

    bReclaimMore = true;
  }

  return lastFreeBlock.at(
      lastFreeBlockIndex);  // returns the block id of the last free block.
}
// uint32_t PageMapping::getHotColdBlockConsecutive(Bitset &iomap, bool isHot,
//                                                  uint64_t pageAddress) {
//   // Select the appropriate pool and index based on whether the block is hot or
//   // cold
//   std::vector<uint32_t> &lastFreeBlockPool =
//       isHot ? hotFreeBlocks : coldFreeBlocks;
//   uint32_t &lastFreeBlockIndex =
//       isHot ? lastFreeHotBlockIndex : lastFreeColdBlockIndex;

//   // Static variable to track the last written page address and block
//   static uint32_t lastPageAddress = UINT32_MAX;
//   static uint32_t lastAssignedBlock = UINT32_MAX;
//   ftlStats.ConsecutiveOrSequentail[0]++;
//   // Check if the current page address is consecutive to the last one
//   if (lastPageAddress != UINT32_MAX &&
//       (((pageAddress == (lastPageAddress + 1)) ||
//         (pageAddress == (lastPageAddress - 1))))) {
//     // Consecutive case: Use the same block as the last assigned block
//     auto freeBlock = blocks.find(lastAssignedBlock);
//     ftlStats.ConsecutiveOrSequentail[1]++;
//     // Check if the block exists and handle erased or full blocks
//     if (freeBlock != blocks.end()) {
//       if (freeBlock->second.getNextWritePageIndex() < param.pagesInBlock) {
//         // Block has space; use it for the current page
//         lastPageAddress = pageAddress;  // Update the last page address
//         ftlStats.ConsecutiveOrSequentail[2]++;
//         return lastAssignedBlock;  // Return the same block
//       }
//       else {
//         // Block is full; allocate a new block
//         lastAssignedBlock = getFreeBlock(lastFreeBlockIndex);
//         lastPageAddress = pageAddress;
//         ftlStats.ConsecutiveOrSequentail[3]++;
//         return lastAssignedBlock;
//       }
//     }
//     else {
//       // Block is erased or invalid; allocate a new block
//       lastAssignedBlock = getFreeBlock(lastFreeBlockIndex);
//       lastPageAddress = pageAddress;
//       ftlStats.ConsecutiveOrSequentail[4]++;
//       return lastAssignedBlock;
//     }
//   }
//   ftlStats.ConsecutiveOrSequentail[5]++;
//   // Non-consecutive or no space in the last block
//   if (!bRandomTweak || (lastFreeBlockIOMap & iomap).any()) {
//     // Update lastFreeBlockIndex for the appropriate pool
//     lastFreeBlockIndex++;

//     if (lastFreeBlockIndex == param.pageCountToMaxPerf / 2) {
//       lastFreeBlockIndex = 0;  // Reset to start of pool if limit is reached
//     }

//     lastFreeBlockIOMap = iomap;
//   }
//   else {
//     lastFreeBlockIOMap |= iomap;
//   }

//   // Check if the pool has available blocks
//   if (lastFreeBlockPool.empty()) {
//     std::cerr << "No free blocks available in the " << (isHot ? "hot" : "cold")
//               << " pool.\n";
//     return UINT32_MAX;  // Return an invalid block ID if pool is empty
//   }

//   uint32_t selectedBlockID = lastFreeBlockPool[lastFreeBlockIndex];

//   // Handle erased blocks
//   auto it = std::find(erased_block_id.begin(), erased_block_id.end(),
//                       selectedBlockID);
//   if (it != erased_block_id.end()) {  // If this block is already erased
//     uint32_t erasedBlock = selectedBlockID;
//     lastFreeBlockPool.at(lastFreeBlockIndex) =
//         getFreeBlock(lastFreeBlockIndex);  // Get a new block
//     erased_block_id.erase(std::remove(erased_block_id.begin(),
//                                       erased_block_id.end(), erasedBlock),
//                           erased_block_id.end());
//   }

//   auto freeBlock = blocks.find(lastFreeBlockPool[lastFreeBlockIndex]);

//   // Sanity check to verify if block exists
//   if (freeBlock == blocks.end()) {
//     std::cerr << "Corrupted block detected.\n";
//     std::cout << "Block Allocated " << lastFreeBlockIndex << " Flag " << isHot
//               << " SelectedBlock " << selectedBlockID << " FTLRequests "
//               << ftlStats.flashWriteRequests << " ValidPages "
//               << freeBlock->second.getValidPageCount() << " Next Write "
//               << freeBlock->second.getNextWritePageIndex() << " Eraser "
//               << gcCounter << std::endl;

//     return UINT32_MAX;
//   }

//   // Check if the block is full and find a new free block if needed
//   if (freeBlock->second.getNextWritePageIndex() == param.pagesInBlock) {
//     lastFreeBlockPool[lastFreeBlockIndex] = getFreeBlock(lastFreeBlockIndex);
//     blockAllocationStats(isHot);

//     if (isHot) {
//       ftlStats.blockIsHotCold[5]++;
//     }
//     else {
//       ftlStats.blockIsHotCold[4]++;
//     }

//     hotColdBlockId(lastFreeBlockPool[lastFreeBlockIndex],
//                    isHot);  // Allocate this block to the appropriate pool

//     bReclaimMore = true;
//   }

//   // Update the last assigned block and page address
//   lastAssignedBlock = lastFreeBlockPool.at(lastFreeBlockIndex);
//   lastPageAddress = pageAddress;

//   return lastAssignedBlock;
// }

// uint32_t PageMapping::getHotColdBlock(Bitset &iomap, bool isHot) {
//   // Select the appropriate pool and index based on whether the block is hot or
//   // cold
//   std::vector<uint32_t> &lastFreeBlockPool =
//       isHot ? hotFreeBlocks : coldFreeBlocks;
//   uint32_t &lastFreeBlockIndex =
//       isHot ? lastFreeHotBlockIndex : lastFreeColdBlockIndex;

//   // Check and update the index for the last free block
//   if (!bRandomTweak || (lastFreeBlockIOMap & iomap).any()) {
//     // Update lastFreeBlockIndex for the appropriate pool
//     lastFreeBlockIndex++;

//     if (lastFreeBlockIndex == param.pageCountToMaxPerf / 2) {
//       lastFreeBlockIndex = 0;  // Reset to start of pool if limit is reached
//     }

//     lastFreeBlockIOMap = iomap;
//   }
//   else {
//     lastFreeBlockIOMap |= iomap;
//   }

//   // Check if the pool has available blocks
//   if (lastFreeBlockPool.empty()) {
//     std::cerr << "No free blocks available in the " << (isHot ? "hot" : "cold")
//               << " pool.\n";
//     return UINT32_MAX;  // Return an invalid block ID if pool is empty
//   }

//   uint32_t selectedBlockID = lastFreeBlockPool[lastFreeBlockIndex];

//   // Erased block handling
//   auto it = std::find(erased_block_id.begin(), erased_block_id.end(),
//                       selectedBlockID);
//   if (it != erased_block_id.end()) {  // if this block is already erased
//     uint32_t erased_block = selectedBlockID;
//     lastFreeBlockPool.at(lastFreeBlockIndex) =
//         getFreeBlock(lastFreeBlockIndex);  // get a new block//;  // Get a new
//                                            // block from the appropriate pool
//     erased_block_id.erase(std::remove(erased_block_id.begin(),
//                                       erased_block_id.end(), erased_block),
//                           erased_block_id.end());
//   }

//   auto freeBlock = blocks.find(lastFreeBlockPool[lastFreeBlockIndex]);

//   // Sanity check to verify if block exists
//   if (freeBlock == blocks.end()) {
//     std::cerr << "Corrupted block detected.\n";
//     std::cout << "blockk Allocated  " << lastFreeBlockIndex << " Flag " << isHot
//               << "  SelectedBlock " << selectedBlockID << "  FTLRequests "
//               << ftlStats.flashWriteRequests << " ValidPages "
//               << freeBlock->second.getValidPageCount() << " NExt Write "
//               << freeBlock->second.getNextWritePageIndex() << " ERaser "
//               << gcCounter << ::endl;

//     return UINT32_MAX;
//   }

//   // Check if the block is full and find a new free block if needed
//   if (freeBlock->second.getNextWritePageIndex() == param.pagesInBlock) {
//     lastFreeBlockPool[lastFreeBlockIndex] = getFreeBlock(lastFreeBlockIndex);
//     blockAllocationStats(isHot);
//     if (isHot) {
//       ftlStats.blockIsHotCold[5]++;
//     }
//     else {
//       ftlStats.blockIsHotCold[4]++;
//     }

//     hotColdBlockId(
//         lastFreeBlockPool[lastFreeBlockIndex],
//         isHot);  // allocate this block to the bool of the same block;

//     bReclaimMore = true;
//   }
//   // printf("blockk Allocated %u Flag \n",lastFreeBlockIndex);

//   return lastFreeBlockPool.at(lastFreeBlockIndex);
// }
void PageMapping ::blockAllocationStats(
    bool isHot)  // this is giving information how many blocks have been
                 // allocated to both hot and cold list
{
  ftlStats.blockIsHotCold[2]++;
  if (isHot) {
    ftlStats.blockIsHotCold[1]++;  // hot block allocated
  }
  else {
    ftlStats.blockIsHotCold[0]++;  // no of cold blocks allocated
  }
}
void PageMapping ::hotColdBlockId(
    uint64_t blockId, bool isHot)  // this will give the information about which
                                   // id of the blok are hot
{
  blockAllocationId[blockId] =
      isHot;  // this map hold the id of the blocks which are either hot or cold
  ftlStats.blockIsHotCold[3]++;
}
bool PageMapping ::isBlockHotorCold(
    uint64_t blockId)  // this will give the information about which id of the
                       // blok are hot
{
  bool blockFlag = false;
  auto blockIter = blockAllocationId.find(blockId);
  if (blockIter != blockAllocationId.end()) {
    blockFlag = blockIter->second;
  }
  return blockFlag;
}
uint32_t PageMapping::getUpdatedLastFreeBlock() {
  uint32_t blockIndexofLeastUsedBlockInFreeBlocks =
      findBlockWithLeastValidDirtyPagesFromVector();  // this will return the id
                                                      // of the leastUsedBlock;

  // Sanity check
  // printf("Value Returned from fun
  // %u\n",blockIndexofLeastUsedBlockInFreeBlocks);

  auto it = std::find(erased_block_id.begin(), erased_block_id.end(),
                      lastFreeBlock.at(blockIndexofLeastUsedBlockInFreeBlocks));
  if (it != erased_block_id.end()) {  // if this block is already erased!
    uint32_t erased_block =
        lastFreeBlock.at(blockIndexofLeastUsedBlockInFreeBlocks);
    lastFreeBlock.at(blockIndexofLeastUsedBlockInFreeBlocks) = getFreeBlock(
        blockIndexofLeastUsedBlockInFreeBlocks);  // get a new block//
    erased_block_id.erase(std::remove(erased_block_id.begin(),
                                      erased_block_id.end(), erased_block),
                          erased_block_id.end());
  }
  auto freeBlock =
      blocks.find(lastFreeBlock.at(blockIndexofLeastUsedBlockInFreeBlocks));

  if (freeBlock == blocks.end()) {
    panic("Corrupted");
  }
  // If current free block is full, get next block
  if (freeBlock->second.getNextWritePageIndex() == param.pagesInBlock) {
    lastFreeBlock.at(blockIndexofLeastUsedBlockInFreeBlocks) =
        getFreeBlock(blockIndexofLeastUsedBlockInFreeBlocks);

    bReclaimMore = true;
  }

  // printf("Returned Block
  // %u\n",lastFreeBlock.at(blockIndexofLeastUsedBlockInFreeBlocks));
  return lastFreeBlock.at(blockIndexofLeastUsedBlockInFreeBlocks);
}

uint32_t PageMapping::findBlockWithLeastValidDirtyPagesFromVector() {
  /*uint32_t returnId = 0;
 // uint32_t leastValidDirtyCount = std::numeric_limits<uint32_t>::max(); //
 Initialize with a high value uint32_t leastValidDirtyCount = 0; for(size_t i =
 0; i < lastFreeBlock.size(); ++i)
  {
    auto block = blocks.find(lastFreeBlock.at(i));
     if (block != blocks.end()) {
          //const Block &blockObj = block->second;

          // Calculate the total of valid pages and dirty pages
          uint32_t validDirtyCount = block->second.getValidPageCount() +
 block->second.getDirtyPageCount() ;

          // Update leastValidDirtyBlock if the current block has fewer valid +
 dirty pages if (validDirtyCount > leastValidDirtyCount) { leastValidDirtyCount
 = validDirtyCount; returnId=i;
          }
      }
  }

  return returnId;// this will be the blockId OF lEAST USED BLOCK..*/
  static uint32_t currentIndex =
      0;  // Keep track of the current index in lastFreeBlock
  static uint32_t currentPageInBlock = 0;

  // If all pages in the current block are written, move to the next block ID in
  // lastFreeBlock
  if (currentPageInBlock >= param.pagesInBlock) {
    currentIndex =
        ((currentIndex + 1) %
         param.pageCountToMaxPerf);  // Move to the next index circularly
    currentPageInBlock = 0;          // Reset page count for the new block
  }

  uint32_t returnId = currentIndex;
  currentPageInBlock++;  // Increment page count for the current block
                         // printf("Id Returned %u\n",returnId);
  return returnId;       // Return the block ID from lastFreeBlock
}

void PageMapping::calculateVictimWeight(
    std::vector<std::pair<uint32_t, float>> &weight, const EVICT_POLICY policy,
    uint64_t tick) {
  float temp;
  // printf("Check if you have entered in the old gc scheme\n");
  weight.reserve(blocks.size());
  // cachedWeight.reserve(blocks.size());

  switch (policy) {
    case POLICY_GREEDY:
    case POLICY_RANDOM:
    case POLICY_DCHOICE:
      for (auto &iter : blocks) {
        if (iter.second.getNextWritePageIndex() != param.pagesInBlock) {
          continue;
        }

        weight.push_back(
            {iter.first,
             iter.second.getValidPageCount()});  // here they have direct
      }
      break;
    case HOTBLOCK:
      for (auto &iter : blocks) {
        if (iter.second.getNextWritePageIndex() != param.pagesInBlock) {
          continue;
        }

        weight.push_back(
            {iter.first,
             iter.second.getBlockAccessCount()});  // here they have direct
      }
      break;
    case POLICY_COST_BENEFIT:
      for (auto &iter : blocks) {
        if (iter.second.getNextWritePageIndex() != param.pagesInBlock) {
          continue;
        }

        temp = (float)(iter.second.getValidPageCountRaw()) / param.pagesInBlock;

        weight.push_back(
            {iter.first,
             temp / ((1 - temp) * (tick - iter.second.getLastAccessedTime()))});
      }

      break;
    default:
      panic("Invalid evict policy");
      ;
  }
}
void PageMapping::calculateVictimCachedWeight(
    std::vector<std::pair<uint32_t, std::pair<uint32_t, uint32_t>>>
        &cachedWeight) {
  cachedWeight.reserve(blocks.size());
  uint32_t maxPagesToMigratate = std::numeric_limits<uint32_t>::max();

  for (auto &iter : blocks) {
    if (iter.second.getNextWritePageIndex() != param.pagesInBlock) {
      entriesProcessed[2]++;
      continue;
    }

    // weight.push_back( {iter.first, iter.second.getValidPageCountRaw()});  //
    // here they have direct
    uint32_t cp = iter.second.getCachedPageCount();
    uint32_t vp = iter.second.getValidPageCount();
    cachedWeight.push_back(
        std::make_pair(iter.first, std::make_pair(cp, (vp))));
    // uint32_t migrationInCachedGc = vp; //(vp - cp);
    uint32_t migrationInCachedGc = vp - cp;  //(vp - cp);
    if (migrationInCachedGc < maxPagesToMigratate) {
      maxPagesToMigratate =
          migrationInCachedGc;  // this will give the block id of the page which
                                // has least number of the valid pages
      EDGC.blockIdOfCachedBlocked = iter.first;
      EDGC.pagesToMigrate = migrationInCachedGc;
    }
  }
}

uint64_t PageMapping::getAccessCountOfLBA(uint64_t lpn) {
  auto iter = globalLBaReuseMap.find(lpn);
  uint64_t temp = 0;
  if (iter != globalLBaReuseMap.end()) {
    temp = iter->second;
  }
  return temp;
}
uint32_t PageMapping::getLPNEvictionFrequency(uint64_t lpn) {
  auto iter = lbaEvictionFrequency.find(lpn);
  uint32_t temp = 0;
  if (iter != lbaEvictionFrequency.end()) {
    temp = iter->second;
  }
  return temp;
}
void PageMapping::findHotAccessBlock(
    std::vector<std::pair<uint32_t, std::pair<uint32_t, uint32_t>>>
        &blockAccessCountVector) {
  blockAccessCountVector.reserve(blocks.size());

  for (auto &iter : blocks) {
    if (iter.second.getNextWritePageIndex() != param.pagesInBlock) {
      continue;
    }

    blockAccessCountVector.push_back(std::make_pair(
        iter.first,
        std::make_pair(
            iter.second.getBlockAccessCount(),
            (iter.second.getCachedPageCount()))));  // here they have direct
  }
}

void PageMapping::callBlockResetFunction(uint64_t &tick) {
  uint64_t elapsedTime = tick - startingTick;
  // printf("ElapsedTime: %lu \n",elapsedTime);

  if (elapsedTime >= 10000000000000) {
    // resetBlockAccesCount();
    startingTick = tick;
  }
}
void PageMapping::selectVictimBlock(
    std::vector<uint32_t> &list,
    uint64_t &tick) {  // this is the list of of items it will take with itself
  static const GC_MODE mode = (GC_MODE)conf.readInt(
      CONFIG_FTL, FTL_GC_MODE);  // some configuration being read
  static const EVICT_POLICY policy =
      (EVICT_POLICY)conf.readInt(CONFIG_FTL, FTL_GC_EVICT_POLICY);
  static uint32_t dChoiceParam =
      conf.readUint(CONFIG_FTL, FTL_GC_D_CHOICE_PARAM);
  uint64_t nBlocks = conf.readUint(
      CONFIG_FTL, FTL_GC_RECLAIM_BLOCK);  // claiming n blocks to free
  std::vector<std::pair<uint32_t, float>> weight;
  std::vector<std::pair<uint32_t, std::pair<uint32_t, uint32_t>>>
      blockAccessCountVector;  // weight of each block
  std::vector<std::pair<uint32_t, std::pair<uint32_t, uint32_t>>>
      cachedWeight;  // ok

  list.clear();

  // Calculate number of blocks to reclaim
  if (mode == GC_MODE_0) {
    // DO NOTHING
  }
  else if (mode == GC_MODE_1) {
    static const float t = conf.readFloat(CONFIG_FTL, FTL_GC_RECLAIM_THRESHOLD);

    nBlocks = param.totalPhysicalBlocks * t - nFreeBlocks;
    // printf("OUt side recliam blocks are ");;
  }
  else {
    panic("Invalid GC mode");
  }

  // reclaim one more if last free block fully used
  if (bReclaimMore) {
    // nBlocks += param.pageCountToMaxPerf;// change is done here

    bReclaimMore = false;
  }

  // Calculate weights of all blocks
  //   // sending the weight vector, policy and the time

  calculateVictimWeight(weight, policy, tick);

  if (policy == POLICY_RANDOM || policy == POLICY_DCHOICE) {
    uint64_t randomRange =
        policy == POLICY_RANDOM ? nBlocks : dChoiceParam * nBlocks;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<uint64_t> dist(0, weight.size() - 1);
    std::vector<std::pair<uint32_t, float>> selected;
    while (selected.size() < randomRange) {
      uint64_t idx = dist(gen);

      if (weight.at(idx).first < std::numeric_limits<uint32_t>::max()) {
        selected.push_back(weight.at(idx));
        weight.at(idx).first = std::numeric_limits<uint32_t>::max();
      }
    }

    weight = std::move(selected);
  }
  // Sort weights
  std::sort(
      weight.begin(), weight.end(),
      [](std::pair<uint32_t, float> a, std::pair<uint32_t, float> b) -> bool {
        return a.second < b.second;
      });

  // Select victims from the blocks with the lowest weight
  nBlocks = MIN(nBlocks, weight.size());

  for (uint64_t i = 0; i < nBlocks; i++) {
    list.push_back(weight.at(i).first);
  }
  tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::SELECT_VICTIM_BLOCK);
}
void PageMapping::getgreedyVictimBlock(
    std::vector<std::pair<uint32_t, float>> &weight) {
  weight.reserve(blocks.size());
  for (auto &iter : blocks) {
    // if ((iter.second.getNextWritePageIndex() != param.pagesInBlock ) &&
    // !(isBlockHotorCold(iter.first))){
    if ((iter.second.getNextWritePageIndex() != param.pagesInBlock)) {
      continue;
    }

    weight.push_back(
        {iter.first,
         iter.second.getValidPageCount()});  // here they have direct
  }
}
uint32_t PageMapping::findVictimBlock(
    std::vector<std::pair<uint32_t, std::pair<uint32_t, uint32_t>>>
        &cachedWeight) {
  uint32_t LN_NTBR =
      cachedWeight[0].second.second -
      cachedWeight[0].second.first;  // valid pages minus those pages not cached
                                     // in i,e need to read pages
  uint32_t Temp_V = cachedWeight[0].second.second;  // valid pages
  uint32_t Temp_B_N = cachedWeight[0].first;
  ;

  for (size_t i = 1; i < cachedWeight.size(); ++i) {
    auto it = std::find(erased_block_id.begin(), erased_block_id.end(),
                        cachedWeight[i].first);
    if (it == erased_block_id.end()) {
      continue;
    }
    uint32_t N_NTBR =
        cachedWeight[i].second.second -
        cachedWeight[i]
            .second.first;  // new need to read pages
                            // printf("needtoreed %u and %u\n",N_NTBR,Temp_B_N);
    if (N_NTBR < LN_NTBR) {
      LN_NTBR = N_NTBR;
      Temp_V = cachedWeight[i].second.second;
      Temp_B_N = cachedWeight[i].first;
    }
    else {
      if (Temp_V < cachedWeight[i].second.second) {
        Temp_V = cachedWeight[i].second.second;
        Temp_B_N = cachedWeight[i].first;
        ;
      }
    }
  }

  return Temp_B_N;  // Returning index of the victim block*/
  /* auto comparePagesToRead = [](const std::pair<uint32_t, std::pair<uint32_t,
   uint32_t>>& a, const std::pair<uint32_t, std::pair<uint32_t, uint32_t>>& b) {
       uint32_t N_NTBR_a = a.second.second - a.second.first;
       uint32_t N_NTBR_b = b.second.second - b.second.first;

       if (N_NTBR_a == N_NTBR_b) {
           uint32_t Temp_V_a = a.second.second;
           uint32_t Temp_V_b = b.second.second;
           return Temp_V_a < Temp_V_b;
       } else {
           return N_NTBR_a < N_NTBR_b;
       }
   };

   // Use the locally defined comparison function to sort cachedWeight
   std::sort(cachedWeight.begin(), cachedWeight.end(), comparePagesToRead);*/
  /*std::sort(cachedWeight.begin(), cachedWeight.end(),
  [](const std::pair<uint32_t, std::pair<uint32_t, uint32_t>>& a,
     const std::pair<uint32_t, std::pair<uint32_t, uint32_t>>& b) {
      uint32_t validPagesA = a.second.second;
      uint32_t cachedPagesA = a.second.first;
      uint32_t validPagesB = b.second.second;
      uint32_t cachedPagesB = b.second.first;

      // Sort by minimum valid pages (ascending)
      if (validPagesA != validPagesB) {

          return validPagesA < validPagesB;
      }

      // In the case of a tie, sort by maximum cached pages (descending)
      return cachedPagesA > cachedPagesB;
  });*/
  // return cachedWeight[0].first;
}
SSDInfo PageMapping::getSSDInternalInfo(uint32_t blockId) {
  SSDInfo internal;

  internal.channels = blockId % ssdInternals[0];
  blockId = blockId / ssdInternals[0];
  internal.Chips = blockId % ssdInternals[1];
  blockId = blockId / ssdInternals[1];
  internal.Dies = blockId % ssdInternals[2];
  blockId = blockId / ssdInternals[2];
  internal.Planes = blockId % ssdInternals[3];
  blockId = blockId / ssdInternals[3];
  return internal;
}
void PageMapping::writeToLeastusedBlock(uint64_t lpn, uint64_t &tick) {
  uint64_t beginAt = tick;
  PAL::Request req(param.ioUnitInPage);
  Bitset bit(param.ioUnitInPage);
  auto freeBlock = blocks.find(getUpdatedLastFreeBlock());
  uint32_t newBlockIdx = freeBlock->first;
  for (uint32_t idx = 0; idx < bitsetSize; idx++) {
    if (bit.test(idx)) {
      // Invalidate

      auto mappingList = table.find(lpn);

      if (mappingList == table.end()) {
        panic("Invalid mapping table entry");
      }

      pDRAM->read(&(*mappingList), 8 * param.ioUnitInPage, tick);

      auto &mapping = mappingList->second.at(idx);

      uint32_t newPageIdx = freeBlock->second.getNextWritePageIndex(idx);

      mapping.first = newBlockIdx;
      mapping.second = newPageIdx;

      freeBlock->second.write(newPageIdx, lpn, idx, beginAt);

      // Issue Write
      req.blockIndex = newBlockIdx;
      req.pageIndex = newPageIdx;

      if (bRandomTweak) {
        req.ioFlag.reset();
        req.ioFlag.set(idx);
      }
      else {
        req.ioFlag.set();
      }

      // writeRequests.push_back(req);// this is the write request to the pal;
      pPAL->write(req, beginAt);
      stat.validPageCopies++;
    }
  }
}
void PageMapping::resetGcInfo() {
  gcinformation.addmappingTime = 0;
  gcinformation.dirtyUpdateTime = 0;
  gcinformation.dramWriteTime = 0;
  gcinformation.nandRead = 0;
  gcinformation.nandWrite = 0;
  selectGCInformation.avgAccessCount = 0;
  selectGCInformation.avgEvictionCount = 0;
  selectGCInformation.pageMoved = 0;
  selectGCInformation.sumAccessCount = 0;
  selectGCInformation.sumEvictionCount = 0;
}
void PageMapping::doGarbageCollection(std::vector<uint32_t> &blocksToReclaim,
                                      uint64_t &tick) {
  PAL::Request req(param.ioUnitInPage);
  // printf("GCCalled %d\n Free Block Rations %f",gcCounter, freeBlockRatio());
  std::vector<PAL::Request> readRequests;
  std::vector<PAL::Request> writeRequests;
  std::vector<PAL::Request> eraseRequests;
  std::vector<ICL::Request> writeRequests1;
  std::vector<uint64_t> lpns;
  std::vector<uint64_t> lpa_list;
  std::vector<uint64_t> lpnListForCache;
  // uint64_t incomingTick = tick;
  Bitset bit(param.ioUnitInPage);
  uint64_t beginAt = tick;  // yeha maine khud se kiya
  uint64_t readFinishedAt = tick;
  uint64_t writeFinishedAt = tick;
  uint64_t eraseFinishedAt = tick;
  uint64_t gcPageAccessCount = 0;
  uint64_t gcPageEvictionCount = 0;
  gcCounter++;
  // gcInProgress = true;
  victimBlockInfo vbi;
  resetGcInfo();
  uint64_t gcStartTime = tick;
  /*if(gcCounter > 1000)
  {
    iclCount = SimlationIORequests;
    return;
  }*/
  if (iclCount > SimlationIORequests)
    return;
  // std::exit(0);

  if (tick < lastGCTick) {
    // printf("Issue with the GC %d and Icl %lu\n ",gcCounter,iclCount);
    // tick = lastGCTick;
    myBusyArray[2]++;
  }
  static const EVICT_POLICY policy =
      (EVICT_POLICY)conf.readInt(CONFIG_FTL, FTL_GC_EVICT_POLICY);

  if (blocksToReclaim.size() == 0) {  // if no block to be reclaimed.
    return;
  }

  if (policy == CACHED_GC)  //@CachedGC
  {
    for (auto &iter : blocksToReclaim) {
      auto block = blocks.find(iter);
      if (block == blocks.end()) {
        panic("Invalid block");
      }

      stat.cachedPageCount += block->second.getCachedPageCount();
      stat.totalValidPagesMovement += block->second.getValidPageCount();
      victimBlockNumber = block->second.getBlockIndex();
      // if(!gcInProgress)
      // printf("\t MainGCCalled %d PagesToMove %u SizeofList
      // %ld\n",gcCounter,block->second.getValidPageCount(),
      // movePagesToCache.size());

      for (uint32_t pageIndex = 0; pageIndex < param.pagesInBlock;
           pageIndex++) {  // for each page in a block
        // Valid?
        if (block->second.getPageInfo(pageIndex, lpns, bit)) {
          if (block->second.isCached(pageIndex) &&
              block->second.isPageValid(
                  pageIndex))  // code checking if the page is in the cache.
          {
            beginAt = tick;
            CachedValidLPN.push_back(
                lpns[0]);  // there will be used for updating the dirty bit of
                           // each lpn.
            RemoveEntryFromTable(
                lpns[0], beginAt);  // for removing the entry from then table
            // RemoveEntryFromTable2(lpns[0]);
            globalCache->updateDirty2(lpns[0], beginAt);
            stat.pagesUpdatedDirty++;
          }
          if (!(block->second.isCached(pageIndex)) &&
              block->second.isPageValid(
                  pageIndex))  /// @@point to note here that if the block is not
                               /// cached
          {
            if (!bRandomTweak) {
              bit.set();
            }

            stat.pagesNotCachedButValid++;
            // Issue Read
            req.blockIndex = block->first;
            req.pageIndex = pageIndex;
            req.ioFlag = bit;
            lpa_list.push_back(lpns[0]);
            if (!blockToBlockMovement && !moveSelectedPagesToCache &&
                !useGhostCache)  // this code will move CAGC all the page to the
                                 // cache and at the same time will remove the
                                 // entries fromt he cache
            {
              movePagesToCache.push_back(lpns[0]);  // cagc
            }
            if (!blockToBlockMovement && !moveSelectedPagesToCache &&
                useGhostCache)  // this code will move CAGC all the page to the
                                // cache and at the same time will remove the
                                // entries fromt he cache
            {
              movePagesToCache.push_back(lpns[0]);  // ghostCash
            }
            readRequests.push_back(
                req);  // this portion is dealing with cached GC only.
                       //**************************This is the portion of
                       //GreedyGC********************

            if (blockToBlockMovement) {
              // if((getAccessCountOfLBA(lpns[0]) <= 2 ) ||
              // (getLPNEvictionFrequency(lpns[0]) <= 2))
              if (moveSelectedPagesToCache) {
                // if((getLPNEvictionFrequency(lpns[0]) <= 2))
                gcPageAccessCount = getAccessCountOfLBA(lpns[0]);
                gcPageEvictionCount = getLPNEvictionFrequency(lpns[0]);
                if ((gcPageEvictionCount <= 1)) {
                  // Update mapping table
                  auto freeBlock = blocks.find(getLastFreeBlock(
                      bit));  // it will return the block which is ready to
                              // accept the IO request.
                  // auto freeBlock = blocks.find(getUpdatedLastFreeBlock());
                  uint32_t newBlockIdx = freeBlock->first;  // new free block id

                  for (uint32_t idx = 0; idx < bitsetSize; idx++) {
                    if (bit.test(idx)) {
                      // Invalidate
                      block->second.invalidate(pageIndex, idx);

                      auto mappingList = table.find(lpns.at(idx));

                      if (mappingList == table.end()) {
                        panic("Invalid mapping table entry");
                      }

                      pDRAM->read(
                          &(*mappingList), 8 * param.ioUnitInPage,
                          tick);  // 1. latency DRAM latency for address mapping
                      ftlStats.gcDramAccessCount++;
                      auto &mapping = mappingList->second.at(idx);

                      uint32_t newPageIdx =
                          freeBlock->second.getNextWritePageIndex(idx);

                      mapping.first = newBlockIdx;
                      mapping.second = newPageIdx;

                      freeBlock->second.write(
                          newPageIdx, lpns.at(idx), idx,
                          beginAt);  // 2. latency to write to NAND
                      stat.victimToFreeMovements++;
                      // Issue Write
                      req.blockIndex = newBlockIdx;
                      req.pageIndex = newPageIdx;

                      if (bRandomTweak) {
                        req.ioFlag.reset();
                        req.ioFlag.set(idx);
                      }
                      else {
                        req.ioFlag.set();
                      }

                      writeRequests.push_back(
                          req);  // this is the write request to the pal;

                      stat.validPageCopies++;
                    }
                  }

                }  /// hot page moved to cache
                else {
                  movePagesToCache.push_back(lpns[0]);
                  selectGCInformation.pageMoved++;
                  selectGCInformation.sumAccessCount += gcPageAccessCount;
                  selectGCInformation.sumEvictionCount += gcPageEvictionCount;
                }
                //  i am not dealing with these code this time.
              }
              else {  // this portion of the code will deal with all the pages
                      // being written to the nand flash without the cache
                      // Update mapping table
                auto freeBlock = blocks.find(getLastFreeBlock(
                    bit));  // it will return the block which is ready to accept
                            // the IO request.
                // auto freeBlock = blocks.find(getUpdatedLastFreeBlock());
                uint32_t newBlockIdx = freeBlock->first;  // new free block id

                for (uint32_t idx = 0; idx < bitsetSize; idx++) {
                  if (bit.test(idx)) {
                    // Invalidate
                    block->second.invalidate(pageIndex, idx);

                    auto mappingList = table.find(lpns.at(idx));

                    if (mappingList == table.end()) {
                      panic("Invalid mapping table entry");
                    }
                    // uint64_t startime =tick;
                    pDRAM->read(&(*mappingList), 8 * param.ioUnitInPage, tick);
                    ftlStats.gcDramAccessCount++;
                    auto &mapping = mappingList->second.at(idx);

                    uint32_t newPageIdx =
                        freeBlock->second.getNextWritePageIndex(idx);

                    mapping.first = newBlockIdx;
                    mapping.second = newPageIdx;

                    freeBlock->second.write(newPageIdx, lpns.at(idx), idx,
                                            beginAt);
                    stat.victimToFreeMovements++;
                    // Issue Write
                    req.blockIndex = newBlockIdx;
                    req.pageIndex = newPageIdx;

                    if (bRandomTweak) {
                      req.ioFlag.reset();
                      req.ioFlag.set(idx);
                    }
                    else {
                      req.ioFlag.set();
                    }

                    writeRequests.push_back(
                        req);  // this is the write request to the pal;

                    stat.validPageCopies++;
                  }
                }
              }
              //********************************EndOfGreedyGCPortion

            }  // end of blockToBlockMovements

            stat.validSuperPageCopies++;
          }  // if the page is cached or not
          // beginAt =tick;

        }  // for the status eof each page
        // beginAt = tick ;

      }  // till here it will be the code for the eviction lines
      // printf("size of lpsn is %ld and myNumber is
      // %d\n",lpa_list.size(),mynumber);
      //  Erase block

      req.blockIndex = block->first;
      req.pageIndex = 0;
      req.ioFlag.set();

      eraseRequests.push_back(req);
    }  // for all the erase blocks

  }  // end of cachedGC policy
  /*This the garbage collection for other victimSelection Policies*/
  else  // Default Greedy GC
  {
    // GC for Greedy
    for (auto &iter : blocksToReclaim) {
      auto block = blocks.find(iter);
      // printf("VBlock: %u GC: %d VPages: %u AcC %u CPages %u IPages %u
      // ICLCount %lu Tick %lu PagesToMove
      // %u\n",block->second.getBlockIndex(),gcCounter,block->second.getValidPageCount(),block->second.getBlockAccessCount(),block->second.getCachedPageCount(),block->second.getDirtyPageCount(),iclCount,tick,(block->second.getValidPageCount()-
      // block->second.getCachedPageCount()));

      if (block == blocks.end()) {
        panic("Invalid block");
      }
      // printf("GCCounter %d PagesToMove %u\n", gcCounter
      // ,block->second.getValidPageCount());
      //  bool blockAccessFlag =
      //  isBlockHotorCold(block->second.getBlockIndex());
      // Copy valid pages to free block
      // int pageIndexer=0;
      stat.cachedPageCount += block->second.getCachedPageCount();
      stat.totalValidPagesMovement += block->second.getValidPageCount();
      for (uint32_t pageIndex = 0; pageIndex < param.pagesInBlock;
           pageIndex++) {  // for each page in the victim block
        // Valid?
        if (block->second.isPageValid(pageIndex)) {
          if (block->second.getPageInfo(pageIndex, lpns, bit)) {
            if (!bRandomTweak) {
              bit.set();
            }
            std::unordered_map<uint32_t, Block>::iterator freeBlock;
            // Retrieve free block
if (oracleRun) {
    bool isHot = false;
    uint64_t lpn = lpns[0]; // representative LPN for this valid page

    uint32_t total = 0, sofar = 0;

    auto itTotal = oracleWriteCount.find(lpn);
    if (itTotal != oracleWriteCount.end())
        total = itTotal->second;

    auto itSeen = observedWriteCount.find(lpn);
    if (itSeen != observedWriteCount.end())
        sofar = itSeen->second;

    // Future-aware classification: hot if not the last write
    if (sofar < total)
        isHot = true;
    else
        isHot = false;

    // Update observed writes (since GC relocation also counts as reprogram)
    observedWriteCount[lpn] = sofar + 1;

    // Select target block accordingly
    if (isHot)
        blockToUse = getOracleHotBlock(bit);
    else
        blockToUse = getOracleColdBlock(bit);

    freeBlock = blocks.find(blockToUse);

    // Safety fallback
    if (freeBlock == blocks.end() ||
        (isHot && (!blockAllocationId.count(blockToUse) || !blockAllocationId[blockToUse])) ||
        (!isHot && (!blockAllocationId.count(blockToUse) || blockAllocationId[blockToUse]))) {
        
        printf("[WARN] GC block %u invalid, falling back to baseline\n", blockToUse);
        blockToUse = getLastFreeBlock(bit);
        freeBlock = blocks.find(blockToUse);
    }
} else {
    freeBlock = blocks.find(getLastFreeBlock(bit));
}


            // uint32_t optimalLabelReturned = getLabelForNand(lpns[0]);
            // if(optimalLabelReturned == 0)
            // {
            //   ftlStats.deadPagesDuringGC++;
            // }
            // auto freeBlock = blocks.find(getUpdatedLastFreeBlock());

            // printf("block Called %u PageIndex
            // %d\n",freeBlock->second.getBlockIndex(),pageIndexer++);

            // Issue Read
            req.blockIndex = block->first;
            req.pageIndex = pageIndex;
            req.ioFlag = bit;

            readRequests.push_back(
                req);  /// this much of the data i have to read

            // Update mapping table
            uint32_t newBlockIdx = freeBlock->first;  // new free block id

            for (uint32_t idx = 0; idx < bitsetSize; idx++) {
              if (bit.test(idx)) {
                // Invalidate
                block->second.invalidate(pageIndex, idx);

                auto mappingList = table.find(lpns.at(idx));

                if (mappingList == table.end()) {
                  panic("Invalid mapping table entry");
                }
                uint64_t t = tick;
                pDRAM->read(&(*mappingList), 8 * param.ioUnitInPage, tick);
                ftlStats.gcDramAccessCount++;
                gcinformation.addmappingTime += (tick - t);

                auto &mapping = mappingList->second.at(idx);

                uint32_t newPageIdx =
                    freeBlock->second.getNextWritePageIndex(idx);

                mapping.first = newBlockIdx;
                mapping.second = newPageIdx;

                freeBlock->second.write(newPageIdx, lpns.at(idx), idx, beginAt);

                // Issue Write
                req.blockIndex = newBlockIdx;
                req.pageIndex = newPageIdx;

                if (bRandomTweak) {
                  req.ioFlag.reset();
                  req.ioFlag.set(idx);
                }
                else {
                  req.ioFlag.set();
                }

                writeRequests.push_back(
                    req);  // this is the write request to the pal;

                stat.validPageCopies++;
              }
            }

            stat.validSuperPageCopies++;
          }
        }  // this is check the condition for valid page only
      }  // iterator for all the pages

      // Erase block
      req.blockIndex = block->first;
      req.pageIndex = 0;
      req.ioFlag.set();

      eraseRequests.push_back(req);
    }
  }

  // Do actual I/O here
  // This handles PAL2 limitation (SIGSEGV, infinite loop, or so-on)  //
  // newTicks

  // printf("InGC %d GCstartTime %lu Tick %lu lastGCTickInGC %lu WriteLength %ld
  // ICLCount
  // %ld\n",gcCounter,gcStartTime,tick,lastGCTick,writeRequests.size(),iclCount);

  if (policy == CACHED_GC) {
    // int k=0;
    // gcStartTime = tick;
    SimpleSSD::ICL::Request CacheWriteReq;
    size_t size = readRequests.size();
    // printf("Gc %ld Read %ld Write %ld  TotalPages %u DRAMAccesses %lu FTL %lu
    // TickArrival
    // %lu\n",eraser,readRequests.size(),writeRequests.size(),ftlStats.gcReadPages,ftlStats.gcDramAccessCount,ftlCount,tick-gcStartTime);
    pageMoveBucket[size]++;  // totalPagesMovedFromBlockToCache
                             // +=size;//bucketWise entering the number of pages
                             // from blockto Cache
    for (auto &iter : readRequests) {
      beginAt = tick;

      selectGCInformation.pageMoved++;
      pPAL->read(iter, beginAt);
      ftlStats.gcReadPages++;
      readFinishedAt = MAX(readFinishedAt, beginAt);
    }
    // beginAt=readFinishedAt;
    gcinformation.nandRead = readFinishedAt - tick;

    if (blockToBlockMovement) {
      for (auto &iter : writeRequests) {
        beginAt = readFinishedAt;
        // totalPagesMovedFromBlockToBlock++;
        pPAL->write(iter, beginAt);
        ftlStats.gcWritesPages++;
        writeFinishedAt = MAX(writeFinishedAt, beginAt);
      }
    }

    for (auto &iter : eraseRequests) {
      beginAt = readFinishedAt;
      // erase_counter++;
      eraser++;
      erased_block_id.push_back(iter.blockIndex);

      eraseInternal(iter, beginAt);
      ftlStats.gcErasePages++;
      eraseFinishedAt = MAX(eraseFinishedAt, beginAt);
    }
    // tick = MAX(writeFinishedAt, eraseFinishedAt);
    // tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::DO_GARBAGE_COLLECTION);
    /*if(tick < lastGCTick)
    {
      myBusyArray[2]++;
      //return;
    }
    if(gcStartTime < lastGCTick)
    {
          ftlStats.gcTime += tick - lastGCTick;
    }
    else{
      ftlStats.gcTime += tick - gcStartTime;
    }
    lastGCTick = tick;*/
    // ftlStats.gcTime += tick - gcStartTime;

    /*for (auto &iter : CachedValidLPN) { //updating dirty Entries in Cache;
    update the latency also beginAt = readFinishedAt; if(blockToBlockMovement &&
    !useGhostCache && !moveSelectedPagesToCache)
          {
               // globalCache->updateDirty2(iter,beginAt);
                 //RemoveEntryFromTable(iter,beginAt);
          }
          else{
                 globalCache->updateDirty(iter,beginAt);
                  RemoveEntryFromTable(iter,beginAt);
          }
          // this function updates the entries in cache as dirty.
          gcinformation.addmappingTime += tick - beginAt;
        // RemoveEntryFromTable(iter,beginAt);
        // writeFinishedAt = MAX(writeFinishedAt, beginAt);
        //tick=writeFinishedAt;
        eraseFinishedAt = MAX(eraseFinishedAt, beginAt);
      }
      if(!blockToBlockMovement && !moveSelectedPagesToCache && !useGhostCache)
    // this code will move CAGC all the page to the cache and at the same time
    will remove the entries fromt he cache
        {

      for (size_t i = 0; i < size; i++) { // there are those requests that will
    be written to the cache when there is
        //auto& iter = readRequests[i];
        uint64_t lpn = lpa_list[i];

          totalPagesMovedFromBlockToCache++;
       // check the access frequency.
        movePagesToCache.push_back(lpn);
         //beginAt = tick;
       // globalCache->simulateWritingToCacheDram(tick,lpn);
        //tick=eraseFinishedAt;
        //beginAt = readFinishedAt;
        //RemoveEntryFromTable(lpn,beginAt);
        }
        }

    }*/

    /*if(blockToBlockMovement && moveSelectedPagesToCache && ! useGhostCache)
  //this code will move the selected pages tot he cache the page to the cache
  and at the same time will remove the entries fromt he cache
      {
        printf("I have entred here also\n");
      for (size_t i = 0; i < lpnListForCache.size(); i++) { // there are those
  requests that will  be written to the cache when there is
      //auto& iter = readRequests[i];
      uint64_t lpn = lpnListForCache[i];
     totalPagesMovedFromBlockToCache++;
     // check the access frequency.
      movePagesToCache.push_back(lpn);
      //tick=eraseFinishedAt;
      beginAt = readFinishedAt;
      RemoveEntryFromTable(lpn,beginAt);
      }
      }

  if(!blockToBlockMovement && !moveSelectedPagesToCache && useGhostCache) //
  this code will move all the page to the cache and at the same time will remove
  the entries fromt he cache
      {

    for (size_t i = 0; i < size; i++) { // there are those requests that will be
  written to the cache when there is
      //auto& iter = readRequests[i];
      uint64_t lpn = lpa_list[i];

        totalPagesMovedFromBlockToCache++;
     // check the access frequency.
     movePagesToCache.push_back(lpn);
      //tick=eraseFinishedAt;
    beginAt = readFinishedAt;
      //globalCache->simulateWritingToCacheDram(tick,lpn);
      RemoveEntryFromTable(lpn,beginAt);
      }

  }
  if(movePagesToCache.size())
  {
    putPagesInCache=true;
    //gcInProgress =true;
  }*/
    // printEvictLines();
  }
  else  // else part of cachedGC
  {
    // remaining work of GreedyAlgorithm
    // gcStartTime =tick;
    for (auto &iter : readRequests) {
      beginAt = tick;

      pPAL->read(iter, beginAt);
      ftlStats.gcReadPages++;
      selectGCInformation.pageMoved++;
      readFinishedAt = MAX(readFinishedAt, beginAt);
    }
    gcinformation.nandRead = readFinishedAt - gcStartTime;
    // std::exit(0);
    size_t size = readRequests.size();
    // printf("Pages toWrite to new block %ld\n",size);
    pageMoveBucket[size]++;
    totalPagesMovedFromBlockToBlock +=
        size;  // here it is totalpages moved from victimBlock to FreeBlocks
    // t=readFinishedAt;

    for (auto &iter : writeRequests) {
      beginAt = readFinishedAt;
      totalPagesMovedFromBlockToBlock++;
      pPAL->write(iter, beginAt);
      ftlStats.gcWritesPages++;
      writeFinishedAt = MAX(writeFinishedAt, beginAt);
    }
    gcinformation.nandWrite = writeFinishedAt - gcStartTime;

    for (auto &iter : eraseRequests) {
      beginAt = readFinishedAt;
      erased_block_id.push_back(iter.blockIndex);
      // eraseMapBucket[(iter.blockIndex % param.pageCountToMaxPerf)]++;

      eraseInternal(iter, beginAt);
      ftlStats.gcErasePages++;
      eraser++;
      // printf("Eraser Value %ld\n",eraser);
      eraseFinishedAt = MAX(eraseFinishedAt, beginAt);
    }
    gcinformation.gcEraseTime += eraseFinishedAt - writeFinishedAt;

    // else part of cacheGc

    gcSelectedPageMap[eraser] = selectGCInformation;
    // gcInvocationBucket[eraser] = gcinformation;

    /*if(tick < lastGCTick)
    {
      myBusyArray[2]++;
      return;
    }
    if(gcStartTime < lastGCTick)
    {
          ftlStats.gcTime += tick - lastGCTick;
    }
    else{
      ftlStats.gcTime += tick - gcStartTime;
    }
    lastGCTick = tick;*/
  }
  // printf("GC ENDED With free Block Ratio %f\n", freeBlockRatio());
  //  gcInProgress =false;
  // tick = MAX(writeFinishedAt, eraseFinishedAt);
  tick = MAX(writeFinishedAt, eraseFinishedAt);
  // printf("PagesMoved %ld IncomingTick %lu OutgoingTick
  // %lu\n",readRequests.size(),incomingTick,tick);
  tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::DO_GARBAGE_COLLECTION);
  lastGCTick = tick;
  // printf("Gc %ld Read %ld Write %ld  TotalPages %u DRAMAccesses %lu FTL %lu
  // TickArrival %lu tick
  // %lu\n",eraser,readRequests.size(),writeRequests.size(),ftlStats.gcReadPages,ftlStats.gcDramAccessCount,ftlCount,tick-gcStartTime,tick);

  ftlStats.gcTime += tick - gcStartTime;
}

void PageMapping::readInternal(Request &req, uint64_t &tick) {
  PAL::Request palRequest(req);
  uint64_t beginAt;
  uint64_t finishedAt = tick;
  totalFtlReads++;
  // uint64_t incomingTick = tick;
  auto mappingList =
      table.find(req.lpn);  // if the mapping is present in the mapping table

  if (mappingList !=
      table.end()) {  // if the mapping is present in the dram cache
    ftlStats.pageMappingFoundForReads++;
    // pageisPresentInSSD=true;
    // printf("%lu is foundinFlash at tick %lu\n",req.lpn,tick);
    // printf("FTLRead %lu and tick %lu\n",req.lpn,tick);

    if (bRandomTweak) {
      pDRAM->read(&(*mappingList), 8 * req.ioFlag.count(), tick);
    }
    else {
      pDRAM->read(&(*mappingList), 8, tick);
    }

    for (uint32_t idx = 0; idx < bitsetSize; idx++) {
      if (req.ioFlag.test(idx) || !bRandomTweak) {
        auto &mapping = mappingList->second.at(idx);

        if (mapping.first < param.totalPhysicalBlocks &&
            mapping.second < param.pagesInBlock) {
          palRequest.blockIndex = mapping.first;
          palRequest.pageIndex = mapping.second;

          if (bRandomTweak) {
            palRequest.ioFlag.reset();
            palRequest.ioFlag.set(idx);
          }
          else {
            palRequest.ioFlag.set();
          }

          auto block = blocks.find(palRequest.blockIndex);

          auto it = std::find(erased_block_id.begin(), erased_block_id.end(),
                              palRequest.blockIndex);
          if (it != erased_block_id.end()) {
            entriesProcessed[3]++;
            return;
          }

          if (block == blocks.end()) {
            panic("Block is not in use");
          }

          beginAt = tick;

          block->second.read(
              palRequest.pageIndex, idx,
              beginAt);  // here is the actual block is getting called..
          pPAL->read(palRequest, beginAt);

          finishedAt = MAX(finishedAt, beginAt);
        }
      }
    }

    tick = finishedAt;
    tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::READ_INTERNAL);

    // printf("Read IncoingTick %lu OutgoingTick %lu\n",incomingTick,tick);
  }
  else {
    // printf("%lu is NotfoundinFlash at tick %lu\n",req.lpn,tick);
    if (req.lpn > nlogicalpagesinSSD) {
      ftlStats.readReqOutOfRange++;
    }
  }

  // printBlockState();
}  ////
void PageMapping::writeInternal(Request &req, uint64_t &tick, bool sendToPAL) {
    PAL::Request palRequest(req);

    // basic progress print
    if (sendToPAL && iclRequests % 1000000 == 0) {
        std::cout << " Completed " << iclRequests << "\n";
    }

    // lazy oracle load (only when we are actually processing real writes)
    if (sendToPAL && oracleRun && !oracleLoaded) {
        if (!externalFileName.empty()) {
            loadOracleForTrace();
            populateOraclePools();
            oracleLoaded = true;
            printf("Oracle: loaded lazily in writeInternal (externalFileName=%s)\n",
                   externalFileName.c_str());
        } else {
            static int oracleWaitPrints = 0;
            if (oracleWaitPrints < 3) {
                printf("Oracle: still waiting for externalFileName in writeInternal\n");
                oracleWaitPrints++;
            }
        }
    }

    // If ML_regionbased is used, ensure pools exist (you used oracleLoaded flag to gate)
    if (sendToPAL && ML_regionbased && !oracleLoaded) {
        populateOraclePools();
        oracleLoaded = true;
    }

    // make curTick available everywhere
    uint64_t curTick = tick;

    // compute region and fetch its stats object (region-based ML)
    uint64_t region = req.lpn >> 8; // region id (your scheme)
    RegionStats &rs = regionStats[region];

    // We'll possibly use a per-region model. Create pointer so it is accessible later.
    RegionModel *rm = nullptr;
    if (perRegionModel) {
        rm = &regionModel[region];   // safe: regionModel[region] creates if missing
    }

    // default values
    bool isHot = false;
    double x1 = 0.0, x2 = 0.0, x3 = 0.0 ,x4 = 0.0, x5 = 0.0;
    double p_hot = 0.0;

    // prepare features (pre-write stats)
    if (ML_regionbased && sendToPAL) {
        uint64_t delta_t = (rs.lastWriteTick == 0) ? UINT64_MAX : (curTick - rs.lastWriteTick);


        double alpha = 0.1; // smoothing factor

       if (rs.lastWriteTick != 0) {
         double diff = (double)delta_t - rs.mean_dt;
         rs.mean_dt = alpha * (double)delta_t + (1 - alpha) * rs.mean_dt;
         rs.var_dt = (1 - alpha) * (rs.var_dt + alpha * diff * diff);
           }
        x1 = 1.0 / ((double)delta_t + 1.0);         // recency
        x2 = log(1.0 + (double)rs.writeCount);      // frequency
        x3 = log(1.0 + (double)rs.invalidCount);    // invalidations
        x4 = 1.0 / (1.0 + rs.mean_dt);      // normalized inter-arrival mean
        x5 = log(1.0 + rs.var_dt);           // normalized burstiness
        if (perRegionModel && rm) {
            double z = rm->w0 + rm->w1 * x1 + rm->w2 * x2 + rm->w3 * x3
                             + rm->w4 * x4 + rm->w5 * x5;
            p_hot = 1.0 / (1.0 + exp(-z));
            isHot = (p_hot >= predictThreshold);
        } else {
            // single global model
            p_hot = onlineLR.predict(x1, x2, x3);
            isHot = (p_hot >= predictThreshold);
        }
    }

    // Oracle override (if enabled and sendToPAL)
    // if (oracleRun && sendToPAL) {
    //     auto itHotCount = oracleHotPages.find(req.lpn);
    //     if (itHotCount != oracleHotPages.end() && itHotCount->second >= oracleHotThreshold) {
    //         isHot = true;
    //     }
    // }
    if (oracleRun && sendToPAL) {
    uint64_t lpn = req.lpn;
    uint32_t total = 0, sofar = 0;

    auto itTotal = oracleWriteCount.find(lpn);
    if (itTotal != oracleWriteCount.end())
        total = itTotal->second;

    auto itSeen = observedWriteCount.find(lpn);
    if (itSeen != observedWriteCount.end())
        sofar = itSeen->second;

    // Oracle: predict HOT only if this is not the last write for this LPN
    if (sofar + 1 < total)
        isHot = true;
    else
        isHot = false;

    // Update observed writes
    observedWriteCount[lpn] = sofar + 1;
}


    // === 1. Invalidate old mapping if exists (but DO NOT mutate region stats used for labeling yet) ===
    // capture whether mapping existed *before* we may create it
    auto itBefore = table.find(req.lpn);
    bool hadExistingMapping = (itBefore != table.end());

    auto mappingList = itBefore;
    if (mappingList != table.end()) {
        // mapping existed previously
        for (uint32_t idx = 0; idx < bitsetSize; idx++) {
            ftlStats.pageMappingFoundForWrites++;
            if (req.ioFlag.test(idx) || !bRandomTweak) {
                auto &mapping = mappingList->second.at(idx);
                if (mapping.first < param.totalPhysicalBlocks &&
                    mapping.second < param.pagesInBlock) {

                    // Invalidate physical page / decache but don't increment region stats yet.
                    auto blockIt = blocks.find(mapping.first);
                    if (blockIt != blocks.end()) {
                        if (blockIt->second.isCached(mapping.second)) {
                            overwrittenPages++;
                            blockIt->second.test_decache(mapping.second);
                        }
                        blockIt->second.invalidate(mapping.second, idx);
                    }
                }
            }
        }
    } else {
        // No old mapping → create entry
        auto ret = table.emplace(
            req.lpn,
            std::vector<std::pair<uint32_t, uint32_t>>(
                bitsetSize, {param.totalPhysicalBlocks, param.pagesInBlock}));
        if (!ret.second) panic("Failed to insert new mapping");
        mappingList = ret.first;
    }

    // === 2. Block selection ===
    std::unordered_map<uint32_t, Block>::iterator block;
    uint32_t blockToUse = param.totalPhysicalBlocks; // invalid sentinel

    if (sendToPAL) {
        if (oracleRun || ML_regionbased) {
            // Ask allocator for block id
            if (isHot) {
                blockToUse = getOracleHotBlock(req.ioFlag);
            } else {
                blockToUse = getOracleColdBlock(req.ioFlag);
            }

            // Validate returned block ID: must be < totalPhysicalBlocks and exist in blocks
            if (blockToUse >= param.totalPhysicalBlocks || blocks.find(blockToUse) == blocks.end()) {
                // fallback: try baseline last free block (safe fallback)
                printf("Oracle WARNING: invalid block %u returned -> falling back to baseline allocator\n", blockToUse);
                blockToUse = getLastFreeBlock(req.ioFlag);
            } else {
                // additional safety: check blockAllocationId vector size before indexing
                if (blockToUse < blockAllocationId.size()) {
                    if (isHot && !blockAllocationId[blockToUse]) {
                        printf("Oracle WARNING: expected hot block flag missing for %u\n", blockToUse);
                    }
                    if (!isHot && blockAllocationId[blockToUse]) {
                        printf("Oracle WARNING: expected cold block flag present for %u\n", blockToUse);
                    }
                }
            }
            block = blocks.find(blockToUse);
        } else {
            // baseline
            block = blocks.find(getLastFreeBlock(req.ioFlag));
            if (oracle_collection) {
               oracleHotPages[req.lpn]++;   // Count how many times this LPN is written
               }

            blockToUse = (block != blocks.end() ? block->first : param.totalPhysicalBlocks);
        }
    } else {
        // warmup
        block = blocks.find(getLastFreeBlock(req.ioFlag));
        blockToUse = (block != blocks.end() ? block->first : param.totalPhysicalBlocks);
    }

    if (block == blocks.end()) {
        // fatal
        panic("No such block");
    }

    // === Prepare label (use pre-write stats!) ===
    int label = 0;
    if (rs.invalidCount >= 8) label = 1;

    // Update model only when ML is enabled and we have computed x1,x2,x3
    if (ML_regionbased && sendToPAL) {
        if (perRegionModel && rm) {
            // simple online logistic regression gradient step (learning rate stored in rm->lr)
            double y_pred = p_hot; // safe: we computed p_hot earlier
            double error = (double)label - y_pred;
            rm->w0 += rm->lr * error;
            rm->w1 += rm->lr * error * x1;
            rm->w2 += rm->lr * error * x2;
            rm->w3 += rm->lr * error * x3;
            rm->w4 += rm->lr * error * x4;
            rm->w5 += rm->lr * error * x5;
        } else {
            onlineLR.update(x1, x2, x3, label);
        }
    }

    // Now it's safe to **mutate** region stats because label & update have been done.
    if (ML_regionbased && sendToPAL && hadExistingMapping) {
        // increment invalidCount as we invalidated old mapping above
        rs.invalidCount += 1; // you can refine this to increment per-bit invalidated
    }

    // === 3. Optional DRAM metadata update ===
    if (sendToPAL) {
        if (bRandomTweak) {
            pDRAM->read(&(*mappingList), 8 * req.ioFlag.count(), tick);
            pDRAM->write(&(*mappingList), 8 * req.ioFlag.count(), tick);
        } else {
            pDRAM->read(&(*mappingList), 8, tick);
            pDRAM->write(&(*mappingList), 8, tick);
        }
    }

    // === 4. Perform writes ===
    uint64_t beginAt;
    uint64_t finishedAt = tick;
    bool readBeforeWrite = (!bRandomTweak && !req.ioFlag.all());

    for (uint32_t idx = 0; idx < bitsetSize; idx++) {
        if (req.ioFlag.test(idx) || !bRandomTweak) {
            uint32_t pageIndex = block->second.getNextWritePageIndex(idx);
            auto &mapping = mappingList->second.at(idx);

            beginAt = tick;
            block->second.write(pageIndex, req.lpn, idx, beginAt);

            // update region stats after writing (for next predictions)
            if (ML_regionbased && sendToPAL) {
                rs.lastWriteTick = curTick;
                rs.writeCount++;
            }

            if (readBeforeWrite && sendToPAL) {
                palRequest.blockIndex = mapping.first;
                palRequest.pageIndex = mapping.second;
                palRequest.ioFlag = req.ioFlag;
                palRequest.ioFlag.flip();
                pPAL->read(palRequest, beginAt);
            }

            // Update mapping
            mapping.first = block->first;
            mapping.second = pageIndex;

            if (sendToPAL) {
                palRequest.blockIndex = block->first;
                palRequest.pageIndex = pageIndex;
                if (bRandomTweak) {
                    palRequest.ioFlag.reset();
                    palRequest.ioFlag.set(idx);
                } else {
                    palRequest.ioFlag.set();
                }
                pPAL->write(palRequest, beginAt);
            }
            finishedAt = MAX(finishedAt, beginAt);
        }
    }

    // === 5. Update tick with CPU latency ===
    if (sendToPAL) {
        tick = finishedAt;
        tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::WRITE_INTERNAL);
    }

    // === 6. GC check (unchanged) ===
    static float gcThreshold = conf.readFloat(CONFIG_FTL, FTL_GC_THRESHOLD_RATIO);
    if ((freeBlockRatio() < gcThreshold) && (!gcInProgress) && (!movePagesToCache.size())) {
        if (!sendToPAL) {
            printf("FreeBlocks %f GCThreshold % f\n", freeBlockRatio(), gcThreshold);
            panic("ftl: GC triggered while in initialization");
        }
        if (gcInProgress) {
            gcCalldedWithGCInProgress++;
        }
        std::vector<uint32_t> list;
        uint64_t beginAt2 = tick;
        selectVictimBlock(list, beginAt2);
        doGarbageCollection(list, beginAt2);
        gcinformation.gcOverallTime = (beginAt2 - tick);
        if (!cachedGC) gcInvocationBucket[gcCounter] = gcinformation;
        stat.gcCount++;
        stat.reclaimedBlocks += list.size();
        ftlStats.FreeBlockRatioValue = freeBlockRatio();
    }
}


// void PageMapping::writeInternal(  // this is the write after the eviction from
//                                   // the cache..
//     Request &req, uint64_t &tick, bool sendToPAL) {
//   //  uint64_t incomingTick = tick;
//   PAL::Request palRequest(req);
//   std::unordered_map<uint32_t, Block>::iterator block;
//   auto mappingList =
//       table.find(req.lpn);  // mappinglist is the iterator of the table.
//   uint64_t beginAt;
//   uint64_t finishedAt = tick;
//   bool readBeforeWrite = false;

//   if (mappingList != table.end()) {  // agr entry mil gayi
//     // printf("FTLWrite %lu and tick %lu\n",req.lpn,tick);

//     for (uint32_t idx = 0; idx < bitsetSize; idx++) {
//       ftlStats.pageMappingFoundForWrites++;
//       if (req.ioFlag.test(idx) || !bRandomTweak) {
//         auto &mapping = mappingList->second.at(idx);

//         if (mapping.first < param.totalPhysicalBlocks &&  // blockid and
//             mapping.second < param.pagesInBlock) {        // page id
//           // printf("Finding mapping %u\n",mapping.first);
//           block = blocks.find(mapping.first);
//           if (block != blocks.end()) {
//             if (block->second.isCached(mapping.second)) {
//               overwrittenPages++;
//               // printf("till here are ok %u and %u and cached pages
//               // %u\n",mapping.first,mapping.second,block->second.getCachedPageCount());

//               block->second.test_decache(mapping.second);
//               // printf("PAge Decached\n");
//             }
//             block->second.invalidate(mapping.second, idx);
//           }
//         }
//       }
//     }
//     // printf("That is ok\n");
//   }

//   else {  // agr mapping nai mili tw new entry banaw table ma

//     auto ret = table.emplace(
//         req.lpn,
//         std::vector<std::pair<uint32_t, uint32_t>>(
//             bitsetSize, {param.totalPhysicalBlocks, param.pagesInBlock}));

//     if (!ret.second) {
//       panic("Failed to insert new mapping");
//     }

//     mappingList = ret.first;
//     // printf("Entry is %lu BlockI id %u and pageId is %u\n",mappingList->first)
//   }
//   // block = blocks.find(getLastFreeBlock(req.ioFlag));

//   if (sendToPAL) {
//     // flashWriteFeatures.recency = ftlStats.pageWriteRequestToNand -
//     if (useHotColdSaperation) {
//       // ftlStats.mlStats[2]++;
//       //         if(((ftlStats.mlLabelHotCold == 1) && (optimalLabel == 0)) ||
//       //         ((ftlStats.mlLabelHotCold == 0 ) &&(optimalLabel == 1)))
//       //         {
//       //             ftlStats.mlStats[1]++; // hot labels  correct
//       //            // printf("matched %u\n",ftlStats.mlStats[1] );
//       //         }
//       //         else
//       //         {
//       //             ftlStats.mlStats[0]++;
//       //             //printf("Notmatched %u\n",ftlStats.mlStats[0] );
//       //         }
//       //   if(useOptimalhotCold)
//       //   {
//       //     if(!ftlStats.mlLabelHotCold) // oft will return 0  if it is cold
//       //     and ml will return 1 when it is hot
//       //     {
//       //       block = blocks.find(getHotColdBlock(req.ioFlag,false)); // cold
//       //       block if(!isBlockHotorCold(block->second.getBlockIndex()))
//       //       {
//       //         ftlStats.blockUsage[4]++;
//       //       }
//       //       block->second.setHotColdFlag(false);
//       //       ftlStats.blockUsage[0]++;
//       //     }
//       //     else
//       //     {
//       //       block = blocks.find(getHotColdBlock(req.ioFlag,true)); // hot
//       //       block if(block->second.getHotColdFlag() == false)
//       //       {
//       //         ftlStats.blockUsage[5]++;
//       //       }
//       //       block->second.setHotColdFlag(true);
//       //       ftlStats.blockUsage[1]++;
//       //     }
//       //   }
//       //   else  // this code corresponds to the static rule based,. Static Ml
//       //   and DynamicML
//       //   {
//       if (globalBypassFlag == true)  // oft will return 1  if it is cold and ml
//                                      // will return 1 when it is hot
//       {
//         block = blocks.find(getHotColdBlock(req.ioFlag, false));  // cold block
//         // block =
//         // blocks.find(getHotColdBlockConsecutive(req.ioFlag,false,req.lpn));
//         if (block->second.getHotColdFlag() == true) {
//           ftlStats.blockUsage[4]++;
//         }
//         block->second.setHotColdFlag(false);
//         ftlStats.blockUsage[0]++;  // cold blocks
//       }
//       else {
//         block = blocks.find(getHotColdBlock(req.ioFlag, true));  // hot block
//         // block =
//         // blocks.find(getHotColdBlockConsecutive(req.ioFlag,true,req.lpn));

//         if (block->second.getHotColdFlag() == false) {
//           ftlStats.blockUsage[5]++;
//         }
//         block->second.setHotColdFlag(true);
//         ftlStats.blockUsage[1]++;
//       }
//       //   }
//     }
//     else {
//       block = blocks.find(getLastFreeBlock(
//           req.ioFlag));  // this is without any hotcold saperation
//     }
//   }
//   else {  // warmup case
//     //   if(useHotColdSaperation)
//     //   {
//     //   if(ftlStats.flashWriteRequests % 2==0)
//     //   {
//     //     block = blocks.find(getHotColdBlock(req.ioFlag,true));
//     //   }
//     //   else
//     //   {
//     //     block = blocks.find(getHotColdBlock(req.ioFlag,false));
//     //   }

//     // }
//     // else
//     // {
//     //   block = blocks.find(getLastFreeBlock(req.ioFlag));
//     // }
//     block = blocks.find(getLastFreeBlock(req.ioFlag));
//   }

//   // block = blocks.find(getUpdatedLastFreeBlock());
//   // printf(" Upper blockId %u ",block->second.getBlockIndex());
//   if (block == blocks.end()) {
//     panic("No such block");
//   }

//   if (sendToPAL) {
//     // printf("BlockId %u cachedPages %u ValidPages %u InvalidPages
//     // %u\n",block->first,block->second.getCachedPageCount(),block->second.getValidPageCount(),block->second.getDirtyPageCount());

//     if (bRandomTweak) {
//       pDRAM->read(&(*mappingList), 8 * req.ioFlag.count(), tick);
//       pDRAM->write(&(*mappingList), 8 * req.ioFlag.count(), tick);
//     }
//     else {
//       pDRAM->read(&(*mappingList), 8, tick);
//       pDRAM->write(&(*mappingList), 8, tick);
//     }
//   }

//   if (!bRandomTweak && !req.ioFlag.all()) {
//     readBeforeWrite = true;
//   }
//   for (uint32_t idx = 0; idx < bitsetSize; idx++) {
//     if (req.ioFlag.test(idx) || !bRandomTweak) {
//       uint32_t pageIndex = block->second.getNextWritePageIndex(
//           idx);  // get the next page to be written
//       auto &mapping = mappingList->second.at(idx);  // update the mapping table

//       beginAt = tick;
//       // printf("block %u Page %u LPN %lu Tick %lu\n",
//       // pageIndex,block->second.getBlockIndex(),req.lpn,tick);
//       block->second.write(pageIndex, req.lpn, idx, beginAt);
//       if (readBeforeWrite && sendToPAL) {
//         palRequest.blockIndex = mapping.first;
//         palRequest.pageIndex = mapping.second;

//         // We don't need to read old data
//         palRequest.ioFlag = req.ioFlag;
//         palRequest.ioFlag.flip();
//         // printf("ToCacheIn %u and %u LPN
//         // %lu\n",palRequest.blockIndex,palRequest.pageIndex,req.lpn);
//         pPAL->read(palRequest, beginAt);
//       }

//       // update mapping to table
//       mapping.first = block->first;  // here the mapping is getting updated.
//       mapping.second = pageIndex;

//       if (sendToPAL) {
//         palRequest.blockIndex = block->first;
//         palRequest.pageIndex = pageIndex;

//         if (bRandomTweak) {
//           palRequest.ioFlag.reset();
//           palRequest.ioFlag.set(idx);
//         }
//         else {
//           palRequest.ioFlag.set();
//         }

//         pPAL->write(palRequest, beginAt);  // write the page to the SSD
//       }

//       finishedAt = MAX(finishedAt, beginAt);
//     }
//   }

//   // Exclude CPU operation when initializing
//   if (sendToPAL) {
//     tick = finishedAt;
//     // printf("Write IncoingTick %lu OutgoingTick %lu\n",incomingTick,tick);

//     tick += applyLatency(CPU::FTL__PAGE_MAPPING,
//                          CPU::WRITE_INTERNAL);  // write internal ka time
//   }

//   // GC if needed
//   // I assumed that init procedure never invokes GC
//   static float gcThreshold = conf.readFloat(CONFIG_FTL, FTL_GC_THRESHOLD_RATIO);

//   if ((freeBlockRatio() < gcThreshold) && (!gcInProgress) &&
//       (!movePagesToCache
//             .size())) {  //&& (!gcInProgress) && !movePagesToCache.size() &&
//                          //movePagesToCache.empty()
//     if (!sendToPAL) {
//       printf("FreeBlocks %f GCThreshold % f\n", freeBlockRatio(), gcThreshold);
//       panic("ftl: GC triggered while in initialization");
//     }
//     if (gcInProgress) {
//       gcCalldedWithGCInProgress++;
//     }
//     std::vector<uint32_t> list;
//     uint64_t beginAt = tick;

//     // do nothing
//     selectVictimBlock(list, beginAt);  // do GC in the background
//     debugprint(LOG_FTL_PAGE_MAPPING,
//                "GC   | On-demand | %u blocks will be reclaimed", list.size());
//     // uint64_t startTime = beginAt;

//     // Call doGarbageCollection
//     uint64_t startGcTime = beginAt;
//    // beginAt = 0;
//     // doGarbageCollection(list, beginAt); // execute the GC in the background
//     doGarbageCollection(list, beginAt);
//     uint64_t endGCTime = beginAt;
//     // ftlStats.gcTime +=(endGCTime-startGcTime);
//     gcinformation.gcOverallTime = (endGCTime - startGcTime);
//     if (!cachedGC) {
//       gcInvocationBucket[gcCounter] = gcinformation;
//     }

//     /*beginAt = tick;
//      auto it = CachedValidLPN.begin();
//         while (it != CachedValidLPN.end()) {
//           globalCache->updateDirty(*it,beginAt);

//             it = CachedValidLPN.erase(it); // Erase current element and get
//      iterator to the next element
//         }*/

//     debugprint(LOG_FTL_PAGE_MAPPING,
//                "GC   | Done | %" PRIu64 " - %" PRIu64 " (%" PRIu64 ")", tick,
//                beginAt, beginAt - tick);

//     stat.gcCount++;
//     stat.reclaimedBlocks += list.size();
//     ftlStats.FreeBlockRatioValue = freeBlockRatio();
//     // printf("End the writeInternals\n");
//   }
//   // printBlockState();
// }
void PageMapping::printBlockState() {
  for (auto &entry : blocks) {
    uint32_t acc = entry.second.getBlockAccessCount();
    if (acc) {
      printf("AccessCount %u\n", acc);
    }
  }
}
uint64_t PageMapping::getBlockCachedPageCount() {
  uint64_t cachedpages = 0;
  for (auto &entry : blocks) {
    cachedpages += entry.second.getCachedPageCount();
  }
  return cachedpages;
}
void PageMapping::writeEvictedLinesToStorage(
    Request &req, uint64_t &tick, std::vector<PAL::Request> &writeRequests) {
  PAL::Request palRequest(req);
  std::unordered_map<uint32_t, Block>::iterator block;
  Bitset bit(param.ioUnitInPage);
  ;
  auto mappingList =
      table.find(req.lpn);  // mappinglist is the iterator of the table.
  // uint64_t beginAt;
  // uint64_t finishedAt = tick;
  // bool readBeforeWrite = false;
  if (mappingList != table.end()) {  // agr entry mil gayi
    // printf("In write Mapping found for the LPN %lu\n",req.lpn);
    for (uint32_t idx = 0; idx < bitsetSize; idx++) {
      pDRAM->read(&(*mappingList), 8 * param.ioUnitInPage, tick);
      if (req.ioFlag.test(idx) || !bRandomTweak) {
        auto &mapping = mappingList->second.at(idx);
        bit.set();  // set the bit as written in the old.
        if (mapping.first < param.totalPhysicalBlocks &&  // blockid and
            mapping.second < param.pagesInBlock) {        // page id
          // printf("Finding mapping %u\n",mapping.first);
          block = blocks.find(mapping.first);
          if (block != blocks.end()) {
            if (block->second.isCached(mapping.second)) {
              overwrittenPages++;
              // printf("till here are ok %u and %u and cached pages
              // %u\n",mapping.first,mapping.second,block->second.getCachedPageCount());

              block->second.test_decache(mapping.second);
              // printf("PAge Decached\n");
            }
            block->second.invalidate(mapping.second, idx);
          }
        }
        auto freeBlock = blocks.find(getLastFreeBlock(bit));
        uint32_t newBlockIdx = freeBlock->first;
        uint32_t newPageIdx = freeBlock->second.getNextWritePageIndex(idx);
        mapping.first = newBlockIdx;
        mapping.second = newPageIdx;
        freeBlock->second.write(newPageIdx, req.lpn, idx, tick);
        palRequest.blockIndex = newBlockIdx;
        palRequest.pageIndex = newPageIdx;

        if (bRandomTweak) {
          req.ioFlag.reset();
          req.ioFlag.set(idx);
        }
        else {
          req.ioFlag.set();
        }

        writeRequests.push_back(palRequest);
      }  // we have invalidated the old page.
    }
    // printf("That is ok\n");
  }  // if matching is not found meaning that the evictiLine is the write fromt
     // he host..
  else {
  }
}
void PageMapping::writeEvictedDataToFlash(uint64_t &tick) {
  printf("Value of tick %lu\n", tick);
}
void PageMapping::printEvictLines() {
  printf("Contents of evictLIne is :-----\n");
  if (evictLines.size() == 0) {
    printf("Buffer Empty\n");
    return;
  }
  for (const auto &line : evictLines) {
    std::cout << "tag: " << line.tag << ", dirty: " << line.dirty
              << ", valid: " << line.valid << ",Last Accessed"
              << line.lastAccessed << std::endl;
    // Replace the above line with the appropriate member variables you want to
    // print
  }
}

void PageMapping::removeEntriesFromEvictionCache() {
  // printf("Called the evictLines removal\n");
  for (const auto &line : linesToRemove) {
    // Find the matching line in 'evictLines' using the custom comparison
    // function
    auto it = std::find_if(
        evictLines.begin(), evictLines.end(),
        [&](const SimpleSSD::ICL::_Line &l) { return isLineEqual(l, line); });

    if (it != evictLines.end()) {
      tempo--;
      evictLines.erase(it);
    }
  }

  linesToRemove.clear();
}
bool PageMapping::isLineEqual(const SimpleSSD::ICL::_Line &line1,
                              const SimpleSSD::ICL::_Line &line2) {
  return line1.tag == line2.tag;
}
void PageMapping::newFTLRequest(uint64_t lca, uint64_t &tick) {
  SimpleSSD::FTL::Request reqInternal(liner);
  // SimpleSSD::FTL::Request reqInternal;
  uint64_t beginAt;
  uint64_t finishedAt = tick;
  printf("Modified Eviction called for %lu\n", lca);
  debugprint(LOG_ICL_GENERIC_CACHE, "----- | Begin eviction");

  beginAt = tick;
  reqInternal.lpn = lca;
  reqInternal.ioFlag.reset();
  reqInternal.ioFlag.set(0);  // modified evictions needed to be performed
  // printf("Eviction is callied only this number of times %u\n",col);
  // printf()
  pFTL->write(reqInternal,
              beginAt);  // this is the write operation to the nand flash

  finishedAt = MAX(finishedAt, beginAt);
  // tick=finishedAt;
}
void PageMapping::trimInternal(Request &req, uint64_t &tick) {
  auto mappingList = table.find(req.lpn);

  if (mappingList != table.end()) {
    if (bRandomTweak) {
      pDRAM->read(&(*mappingList), 8 * req.ioFlag.count(), tick);
    }
    else {
      pDRAM->read(&(*mappingList), 8, tick);
    }

    // Do trim
    for (uint32_t idx = 0; idx < bitsetSize; idx++) {
      auto &mapping = mappingList->second.at(idx);
      auto block = blocks.find(mapping.first);

      if (block == blocks.end()) {
        panic("Block is not in use");
      }

      block->second.invalidate(mapping.second, idx);
    }

    // Remove mapping
    table.erase(mappingList);

    tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::TRIM_INTERNAL);
  }
}

void PageMapping::eraseInternal(PAL::Request &req, uint64_t &tick) {
  static uint64_t threshold =
      conf.readUint(CONFIG_FTL, FTL_BAD_BLOCK_THRESHOLD);
  static const EVICT_POLICY policy =
      (EVICT_POLICY)conf.readInt(CONFIG_FTL, FTL_GC_EVICT_POLICY);
  auto block = blocks.find(req.blockIndex);    //blockIndex
  auto hotcoldBlockIter = blockAllocationId.find(req.blockIndex);
  if (hotcoldBlockIter != blockAllocationId.end()) {
    if (hotcoldBlockIter->second) {
      ftlStats.blockUsage[2]++;  // block reteuned is the hot block
    }
    else {
      ftlStats.blockUsage[3]++;  // block returned is the cold block
    }
  }
  // Sanity checks
  if (block == blocks.end()) {
    panic("No such block");
  }
  if ((policy != CACHED_GC) &&
      (policy != HOTBLOCK))  // this things is changed in the cache..
  {
    if (block->second.getValidPageCount() != 0) {
      panic("There are valid pages in victim block");
    }
  }

  // Erase block
  block->second.erase();

  pPAL->erase(req, tick);

  // Check erase count
  uint32_t erasedCount = block->second.getEraseCount();

  if (erasedCount < threshold) {  // if erase count of a block is less than
    // Reverse search
    auto iter = freeBlocks.end();

    while (true) {
      iter--;

      if (iter->getEraseCount() <= erasedCount) {
        // emplace: insert before pos
        iter++;

        break;
      }

      if (iter == freeBlocks.begin()) {
        break;
      }
    }

    // Insert block to free block list
    freeBlocks.emplace(iter, std::move(block->second));
    //
    nFreeBlocks++;
    // printf("After Erase FreeBlockRatio %f\n",freeBlockRatio());
  }

  blocks.erase(block);// block is removed from blocks
  if(oracleRun){

  }

  tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::ERASE_INTERNAL);
}
void PageMapping::RemoveEntryFromTable(uint64_t key_to_remove, uint64_t &tick) {
  auto it = table.find(key_to_remove);
  debugprint(LOG_ICL_GENERIC_CACHE, "EntryUpdated  | Tick %" PRIu64, tick);
  uint64_t t = tick;
  pDRAM->write(&(*it), 8 * param.ioUnitInPage, tick);  // updating the
  gcinformation.addmappingTime = +tick - t;
  if (it != table.end()) {
    table.erase(it);
  }
}
void PageMapping::RemoveEntryFromTable2(uint64_t key_to_remove) {
  auto it = table.find(key_to_remove);
  // debugprint(LOG_ICL_GENERIC_CACHE, "EntryUpdated  | Tick %" PRIu64, tick);
  // uint64_t t= tick;
  // pDRAM->write(&(*it), 8 * param.ioUnitInPage, tick);// updating the
  // gcinformation.addmappingTime =+ tick - t;
  if (it != table.end()) {
    table.erase(it);
  }
}
float PageMapping::calculateWearLeveling() {
  uint64_t totalEraseCnt = 0;
  uint64_t sumOfSquaredEraseCnt = 0;
  uint64_t numOfBlocks = param.totalLogicalBlocks;
  uint64_t eraseCnt;

  for (auto &iter : blocks) {
    eraseCnt = iter.second.getEraseCount();
    totalEraseCnt += eraseCnt;
    sumOfSquaredEraseCnt += eraseCnt * eraseCnt;
  }

  // freeBlocks is sorted
  // Calculate from backward, stop when eraseCnt is zero
  for (auto riter = freeBlocks.rbegin(); riter != freeBlocks.rend(); riter++) {
    eraseCnt = riter->getEraseCount();

    if (eraseCnt == 0) {
      break;
    }

    totalEraseCnt += eraseCnt;
    sumOfSquaredEraseCnt += eraseCnt * eraseCnt;
  }

  if (sumOfSquaredEraseCnt == 0) {
    return -1;  // no meaning of wear-leveling
  }

  return (float)totalEraseCnt * totalEraseCnt /
         (numOfBlocks * sumOfSquaredEraseCnt);
}

void PageMapping::calculateTotalPages(uint64_t &valid, uint64_t &invalid) {
  valid = 0;
  invalid = 0;

  for (auto &iter : blocks) {
    valid += iter.second.getValidPageCount();
    invalid += iter.second.getDirtyPageCount();
  }
}

void PageMapping::getStatList(std::vector<Stats> &list, std::string prefix) {
  Stats temp;

  temp.name = prefix + "page_mapping.gc.count";
  temp.desc = "Total GC count";
  list.push_back(temp);

  temp.name = prefix + "page_mapping.gc.reclaimed_blocks";
  temp.desc = "Total reclaimed blocks in GC";
  list.push_back(temp);

  temp.name = prefix + "page_mapping.gc.superpage_copies";
  temp.desc = "Total copied valid superpages during GC";
  list.push_back(temp);

  temp.name = prefix + "page_mapping.gc.page_copies";
  temp.desc = "Total copied valid pages during GC";
  list.push_back(temp);

  // For the exact definition, see following paper:
  // Li, Yongkun, Patrick PC Lee, and John Lui.
  // "Stochastic modeling of large-scale solid-state storage systems: analysis,
  // design tradeoffs and optimization." ACM SIGMETRICS (2013)
  temp.name = prefix + "page_mapping.wear_leveling";
  temp.desc = "Wear-leveling factor";
  list.push_back(temp);
}

void PageMapping::printFtlStats() {
  printf("TotalFtlReadRequests: %lu\n", ftlStats.TotalFtlReadRequests);
  printf("FtlOUtofRange %lu\n", ftlStats.readReqOutOfRange);
  printf("TotalFtlWriteRequests: %lu\n", ftlStats.TotalFtlWriteRequests);
  printf("pageMappingFoundForReads: %lu\n", ftlStats.pageMappingFoundForReads);
  printf("pageMappingFoundForWrites: %lu\n",
         ftlStats.pageMappingFoundForWrites);
  printf("FreeBlockRationAtEnd: %f\n", ftlStats.FreeBlockRatioValue);
  printf("BlockToBlockMovement %lu\n", stat.victimToFreeMovements);
  printf("CachedPageCount %lu\n", stat.cachedPageCount);
  printf("PagesValidButNotCached %lu\n", stat.pagesNotCachedButValid);
  printf("PagesUpdatedDirty %lu\n", stat.pagesUpdatedDirty);
  printf("totalValidPageMovement %lu\n", stat.totalValidPagesMovement);
  printf("cachedpagesfoundInAllBlocks %u\n",
         ftlStats.cachedpagesfoundInAllBlocks);
  // printf("TimeSpendOnReads %lu\n",totalReadTime);
  // printf("TimeSpendOnWrites %lu\n",totalWriteTime);
  // printf("FTLReadLantency %lu\n",FtlReadLatency);
  // printf("FtlWriteLatency %lu\n",FtlWriteLatency);
  // printf("DramReadLatency %lu\n",DramReadLatency);
  // printf("DramWriteLatency %lu\n",DramWriteLatency);
  // printf("GCCalledWithGCInProgress %lu\n", gcCalldedWithGCInProgress);
  printf("gcReadPages %u\n", ftlStats.gcReadPages);
  printf("gcWritesPages %lu\n", ftlStats.gcWritesPages);
  printf("gcErasePages %lu\n", ftlStats.gcErasePages);
  printf("timeSpendOnGc %lu\n", ftlStats.gcTime);
  //  printf("ClashTimesInBlockSelectionAlgorith
  //  %u\n",EDGC.ClashTimesInBlockSelectionAlgorith);
  //   printf("gcDramAccessCount %lu\n",ftlStats.gcDramAccessCount);
  //  printf("EraserCount %lu\n",eraser);
  //  printf("FTLCount %lu\n",ftlCount);
  //  printf("ClashWithBlockProcessing %lu ClashesWithREads %lu\n",
  //  entriesProcessed[2],entriesProcessed[3]); printf("-----------------\n");
  // printf("FTlReadClases %lu FTLWriteClashes %lu FTLReadTime %lu FTLWriteTime
  // %lu\n",ftlStats.ftlTimeClashReads,ftlStats.ftlTimeClash,ftlStats.ftlreadTime,ftlStats.ftlWriteTime);
  printf("--------------------------------------------------------FTL "
         "STATS------------------------------------------------------------\n");
  printf(" ColdPages %u HotPages %u HotBlockErased %u  ColdBlockEDrased %u "
         "true %u False %u\n",
         ftlStats.blockUsage[0], ftlStats.blockUsage[1], ftlStats.blockUsage[2],
         ftlStats.blockUsage[3], ftlStats.blockUsage[4],
         ftlStats.blockUsage[5]);
  // printf("ColdBlocksAlloted %u HotBlocksAlloted %u total %u %ld alllocations
  // %u\n\n",
  // ftlStats.blockIsHotCold[0],ftlStats.blockIsHotCold[1],ftlStats.blockIsHotCold[2],blockAllocationId.size(),ftlStats.blockIsHotCold[3]);
  printf("HotBlockAssigned %u ColdBlockAssigned %u \n",
         ftlStats.blockIsHotCold[5], ftlStats.blockIsHotCold[4]);
  printf(" pageMovedFromColdBlock  %u PageMovedFromHotBlocks %u\n",
         ftlStats.GCBlockAllocator[0], ftlStats.GCBlockAllocator[1]);
  printf(" Opthit %u OPtMiss %u Total %u\n", ftlStats.mlStats[1],
         ftlStats.mlStats[0], ftlStats.mlStats[2]);
  printf("OptimalBlockUsage cold  %u OptimalHot %u\n", ftlStats.blockUsage[0],
         ftlStats.blockUsage[1]);
  printf("DeadPagesDuringGC %u\n", ftlStats.deadPagesDuringGC);
  printf("---------------------------------------------------------------------"
         "-----------------------------------------------\n");
}
void PageMapping::getStatValues(std::vector<double> &values) {
  values.push_back(stat.gcCount);
  values.push_back(stat.reclaimedBlocks);
  values.push_back(stat.validSuperPageCopies);
  values.push_back(stat.validPageCopies);
  values.push_back(calculateWearLeveling());
}

void PageMapping::resetStatValues() {
  memset(&stat, 0, sizeof(stat));
  memset(&ftlStats, 0, sizeof(ftlStats));
}

}  // namespace FTL

}  // namespace SimpleSSD
