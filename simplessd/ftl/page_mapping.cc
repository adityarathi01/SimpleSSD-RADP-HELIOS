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
#include "ftl/motivation_tracker.hh"
// Include for formatting output

// #include "headers/global.hh"
// page_mapping.cc

// Define the static variable declared in header
uint64_t SimpleSSD::FTL::PageMapping::global_req_counter = 0;

// Temporary definitions so compiler knows these types
// Temporary definitions so compiler knows these types
// struct RegionStats {
//     uint64_t writeCount = 0;
//     uint64_t invalidCount = 0;
//     uint64_t lastWriteTick = 0;
//     double mean_dt = 0.0;
//     double var_dt = 0.0;
// 
// 
//     // optional: moving average of inter-arrival times
//     double avgInterArrival = 0;
//     int sampleCount = 0;
// };
//new model
// struct Softmax10 { ... }
// struct Softmax3 { ... }
// struct OnlineLR { ... }
// struct RegionModel { ... }
// namespace { ... }
// struct RegionModel {
//     double w0 = 0.0, w1 = 0.0, w2 = 0.0, w3 = 0.0 , w4 = 0.0 , w5 = 0.0; // bias + features
//     double lr = 0.05;
// };
// namespace {
//     OnlineLR onlineLR;
//     std::unordered_map<uint64_t, RegionStats> regionStats;
//     std::unordered_map<uint64_t, Softmax10> regionModel;
//     std::unordered_map<uint64_t, uint64_t> lpnLastWriteTick;
//   }


namespace SimpleSSD {

namespace FTL {

static inline uint32_t probToSegment(double p, uint32_t numSeg) {
    if (p < 0.0) p = 0.0;
    if (p >= 1.0) p = 0.999999;
    return std::min((uint32_t)(p * numSeg), numSeg - 1);
}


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
      lastWarmBlockIOMap(param.ioUnitInPage),
      bReclaimMore(false),
      bRandomTweak(false),
      bitsetSize(param.ioUnitInPage),
      bPostWarmup(false),
      global_write_counter(0),
      global_read_counter(0),
      regionMLManager(nullptr),
      motivationTracker(nullptr),
      heterogeneityTracker(nullptr),
      migrationEfficiencyTracker(nullptr),
      pageMoveStats(param.pagesInBlock) {
  blocks.reserve(param.totalPhysicalBlocks);  // number of blocks
  table.reserve(param.totalLogicalBlocks *
                param.pagesInBlock);  // overall table for mapping number of
                                      // pages in the SSD.

  for (uint32_t i = 0; i < param.totalPhysicalBlocks; i++) {
    freeBlocks.emplace_back(
        Block(i, param.pagesInBlock,
              param.ioUnitInPage));  // free block list with the default values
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

    // Initialize log-based oracle parameters
    // Read from global knob
    this->numLogSegments = ::numLogSegments; // ✅ UPDATED: Use global knob
    if (this->numLogSegments < 2) this->numLogSegments = 2;                  
    if (this->numLogSegments > 32) this->numLogSegments = 32;               

    logTimeWindowSize = 20000;       
    logSegmentsPopulated = false;    

    printf("[Log Oracle] Configuring for %u segments (Knob: %s)\n", 
           this->numLogSegments, ::enableLogOracle ? "ON" : "OFF");
  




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

  if (::enableRegionML) {
    regionMLManager = new RegionMLManager();
    printf("[RegionML] Manager initialized (Knob: %s)\n", ::enableRegionML ? "ON" : "OFF");
  }

  if (::enableMiDAS) {
    midasManager = new MiDASManager(param.totalLogicalBlocks * param.pagesInBlock, param.pagesInBlock);
    printf("[MiDAS] Manager initialized (Knob: %s)\n", ::enableMiDAS ? "ON" : "OFF");
  }

  if (::enableRADP) {
    radpPredictor = new RADPPredictor();
    printf("[RADP] Predictor initialized (Knob: %s)\n", ::enableRADP ? "ON" : "OFF");
  }

  if (::enableHELIOS) {
    // HELIOS is self-contained: it owns its own RADP lifetime engine. Enable
    // the workload-level cold-start prior for that engine (global read only by
    // the predictor; has no effect on any other mode in a HELIOS run).
    ::enableRADPGlobalConsensus = true;
    heliosManager = new HeliosManager();
    printf("[HELIOS] Manager initialized (Knob: ON) | K=%u regionShiftBit=%d\n",
           ::numLogSegments, ::regionShiftBit);
  }

  bRandomTweak = conf.readBoolean(CONFIG_FTL, FTL_USE_RANDOM_IO_TWEAK);
  bitsetSize = bRandomTweak ? param.ioUnitInPage : 1;
  pFTL->getInfo();
  // pCache = new GenericCache(conf, pFTL, pDRAM);
  
  if (::enableMotivationTracker) {
      motivationTracker = new MotivationTracker();
      printf("[MotivationTracker] Initialized (Knob: ON)\n");
  }

  if (::enableHeterogeneityTracker) {
      heterogeneityTracker = new HeterogeneityTracker();
      printf("[HeterogeneityTracker] Initialized (Knob: ON)\n");
  }

  if (::enableMigrationEfficiencyTracker) {
      migrationEfficiencyTracker = new MigrationEfficiencyTracker();
      printf("[MigrationEfficiency] Initialized (Knob: ON)\n");
  }
}

PageMapping::~PageMapping() {
  if (radpPredictor) {
      radpPredictor->NotifyEndOfTrace(radpLastWriteIdx);
      printf("[RADP_SUMMARY] Total ERST Hits: %lu\n", radpPredictor->ERSTHitCount());
      printf("[RADP_SUMMARY] Total RST Evictions: %lu\n", radpPredictor->EvictionCount());
      delete radpPredictor;
  }

  if (heliosManager) {
      printf("[HELIOS_SUMMARY] HostWrites: %lu | Overwrites: %lu | GCMoves: %lu | ColdReinf: %lu\n",
             heliosManager->hostWrites(), heliosManager->overwrites(),
             heliosManager->gcMoves(), heliosManager->coldReinforcements());
      printf("[HELIOS_SUMMARY] RST Size: %u | RST Evictions: %lu\n",
             heliosManager->rstSize(), heliosManager->rstEvictions());
      delete heliosManager;
      heliosManager = nullptr;
  }
  
  if (::enableMotivationTracker && motivationTracker) {
      motivationTracker->printStats();
      delete motivationTracker;
      motivationTracker = nullptr;
  }

  if (::enableHeterogeneityTracker && heterogeneityTracker) {
      heterogeneityTracker->printResults();
      delete heterogeneityTracker;
      heterogeneityTracker = nullptr;
  }

  if (::enableMigrationEfficiencyTracker && migrationEfficiencyTracker) {
      migrationEfficiencyTracker->printResults();
      delete migrationEfficiencyTracker;
      migrationEfficiencyTracker = nullptr;
  }

  if(oracle_collection){
  // printf("DEBUG: PageMapping destructor called\n");
  // printf("DEBUG: oracleRun=%d, hotPages=%zu\n", oracleRun, oracleHotPages.size());

  printf("DEBUG: externalFileName=%s\n", externalFileName.c_str());

    
  if ( !oracleHotPages.empty()) {
    // Extract basename from externalFileName
    std::string baseName = externalFileName.substr(externalFileName.find_last_of("/\\") + 1);
    size_t dot = baseName.find_last_of(".");
    if (dot != std::string::npos) {
        baseName = baseName.substr(0, dot); // strip extension
    }

    std::string oracleOutputFile = "/home/aditya/WaqarsCopy/updated_oracle_traces_26oct/" + baseName + "_oracle.txt";

    std::ofstream oracleFile(oracleOutputFile);
    for (auto &entry : oracleHotPages) {
        oracleFile << entry.first << " " << entry.second << "\n";
    }
    oracleFile.close();

    printf("Oracle file saved at %s\n", oracleOutputFile.c_str());
   }

  //req interval diff for same lpn 
        // std::string baseName = externalFileName.substr(externalFileName.find_last_of("/\\") + 1);
        // size_t dot = baseName.find_last_of(".");
        // if (dot != std::string::npos)
        //     baseName = baseName.substr(0, dot);

        // std::string outputFile = "/home/aditya/WaqarsCopy/lpn_reqid_traces/" + baseName + "_reqids.txt";
        // std::ofstream fout(outputFile);

        // for (auto &pair : userWriteTimestamps) {
        //     uint64_t lpn = pair.first;
        //     const auto &reqs = pair.second;
        //     fout << lpn;
        //     for (auto req_id : reqs)
        //         fout << " " << req_id;
        //     fout << "\n";
        // }

        // fout.close();
        // printf("ReqID trace saved at %s\n", outputFile.c_str());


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


  GCLatencyInfo gcInfo;
  gcInfo.addmappingTime = 0;
  gcInfo.dirtyUpdateTime = 0;
  gcInfo.nandWrite = 0;
  gcInfo.nandRead = 0;

  // ========== PHFTL Initialization ==========
  if (::enablePHFTL) {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║     PHFTL Initialization Starting     ║\n");
    printf("╚════════════════════════════════════════╝\n\n");
    
    // Calculate SSD capacity
    uint64_t ssd_capacity = param.totalLogicalBlocks * param.pagesInBlock;
    
    // Initialize trainer
    trainer = new PHFTLTrainer(&gru_model, ssd_capacity);
    printf("[PHFTL] Trainer initialized (window size: %lu pages)\n", ssd_capacity / 20);
    
    // Initialize threshold adjuster  
    threshold_adjuster = new ThresholdAdjuster(ssd_capacity);
    printf("[PHFTL] Threshold adjuster initialized\n");
    
    // Allocate superblock pools (50% each)
    uint32_t pool_size = param.pageCountToMaxPerf / 2;
    
    printf("[PHFTL] Allocating superblock pools...\n");
    short_living_block_ids.clear();
    for (uint32_t i = 0; i < pool_size; i++) {
      uint32_t block_id = getFreeBlock(i);
      short_living_blocks.push_back(block_id);
      short_living_block_ids.insert(block_id);
    }
    for (uint32_t i = pool_size; i < param.pageCountToMaxPerf; i++) {
      long_living_blocks.push_back(getFreeBlock(i));
    }
    
    printf("\n[PHFTL] Initialization Complete!\n");
    printf("  ├─ Short-living pool: %zu blocks\n", short_living_blocks.size());
    printf("  ├─ Long-living pool:  %zu blocks\n", long_living_blocks.size());
    printf("  ├─ Training window:   %lu pages (5%% of SSD)\n", ssd_capacity / 20);
    printf("  └─ GRU hidden size:   32 neurons\n");
    printf("\n════════════════════════════════════════\n\n");
  } else {
    printf("[INFO] PHFTL is DISABLED - using baseline FTL\n");
  }

  if (::enableRegionML) {
    printf("[RegionML] Logging predictions to run.log\n");
  }

  return true;
}


////////////////////////////
// struct LPNHistory {
//     std::vector<uint64_t> invalidationTimes;  // Keep last N invalidation deltas
//     double ewmaInvalidationTime;              // Running average
//     double variance;                          // Confidence in prediction
//     uint64_t lastWriteTick;
//     uint32_t writeCount;
//     uint32_t currentSegment;                  // Track which segment we're using
    
//     // Migration tracking
//     bool migrationStable;                     // Has segment stabilized?
//     uint32_t stableCount;                     // How many writes in same segment?
    
//     static const size_t HISTORY_SIZE = 5;     // Keep last 5 invalidations
//     static const uint32_t STABLE_THRESHOLD = 3; // Need 3 consistent writes to stabilize
// };

std::unordered_map<uint64_t, LPNHistory> lpnHistory;
uint32_t PageMapping::getInitialSegment() {
    // Start in middle segments (4 or 5)
    // This is the "neutral" zone between hot and cold
    return 4;  // Middle of 0-9 range
}
// uint32_t PageMapping::predictSegmentWithMigration(...) { ... }
// uint32_t PageMapping::decideSegmentWithMigration(...) { ... }
// uint32_t PageMapping::mapInvalidationTimeToSegment(...) { ... }
// double PageMapping::calculateVariance(...) { ... }
// void PageMapping::updateLPNHistoryWithMigration(...) { ... }
// ... remaining migration helpers commented out ...

//////////////////////////////
void PageMapping::loadOracleForTrace() {
    // oracleHotPages.clear();
    // oracleIsHot.clear();

    printf("Oracle: starting loadOracleForTrace()\n");

    if (!::oracleRun && !::enableLogOracle) {
        printf("Oracle: oracleRun and enableLogOracle are both disabled, skipping load.\n");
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

    std::string oracleFilePath = oracleInputDir + "/" + base + "_reqids.txt";

    printf("Oracle: oracleInputDir = '%s'\n", oracleInputDir.c_str());
    printf("Oracle: constructed oracle file path = '%s'\n", oracleFilePath.c_str());

    std::ifstream fin(oracleFilePath);
    if (!fin.is_open()) {
        printf("Oracle: cannot open file at '%s'\n", oracleFilePath.c_str());
        return;
    }

//     uint64_t lpn;
//     uint64_t cnt;
//     uint64_t loaded = 0;

//     printf("Oracle: reading oracle file...\n");
//     oracleWriteCount.clear();


// while (fin >> lpn >> cnt) {
//     oracleWriteCount[lpn] = static_cast<uint32_t>(cnt);
//     loaded++;
// }
// fin.close();

// printf("Oracle: total %lu entries loaded from file\n", loaded);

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


    //lpn req id traces
    uint64_t loaded = 0;

    printf("Oracle: reading oracle file...\n");
    oracleWriteCount.clear();
    oracleReqSequences.clear();

    // New format: lpn followed by all request IDs
    // Example: lpnxyz 10 155 2000 2100
    std::string line;
    while (std::getline(fin, line)) {
        std::istringstream iss(line);
        uint64_t lpn;
        if (!(iss >> lpn)) continue;  // Skip invalid lines
        
        std::vector<uint64_t> reqIds;
        uint64_t reqId;
        while (iss >> reqId) {
            reqIds.push_back(reqId);
        }
        
        if (!reqIds.empty()) {
            oracleReqSequences[lpn] = reqIds;
            oracleWriteCount[lpn] = static_cast<uint32_t>(reqIds.size());
            loaded++;
        }
    }
    fin.close();

    printf("Oracle: total %lu LPNs with request sequences loaded from file\n", loaded);
}
// Classify LPN as HOT (2), WARM (1), or COLD (0) based on reuse distance
// Hot: reuse distance < 64 requests
// Cold: only one access (last access)
// Warm: everything else
// IMPORTANT: Must be called BEFORE incrementing observedWriteCount for this LPN
uint32_t PageMapping::classifyLPNTemperature(uint64_t lpn) {
    auto it = oracleReqSequences.find(lpn);
    if (it == oracleReqSequences.end()) {
        // LPN not in oracle - treat as cold
        return 0;
    }
    
    const std::vector<uint64_t> &reqIds = it->second;
    
    // If only one access total, it's COLD
    if (reqIds.size() == 1) {
        return 0;  // COLD
    }
    
    // Find current occurrence index (how many times we've seen this LPN so far)
    auto itSeen = observedWriteCount.find(lpn);
    uint32_t currentIndex = 0;  // This is the occurrence number (0-based)
    if (itSeen != observedWriteCount.end()) {
        currentIndex = itSeen->second;  // This tells us which occurrence we're at
    }
    
    // Safety check: if we've somehow seen it more times than oracle says, treat as COLD
    if (currentIndex >= reqIds.size()) {
        printf("[WARN] LPN %lu: currentIndex %u >= reqIds.size %lu\n", 
               lpn, currentIndex, reqIds.size());
        return 0;  // COLD
    }
    
    // If this is the last access for this LPN, it's COLD
    if (currentIndex + 1 >= reqIds.size()) {
        return 0;  // COLD (no future access)
    }
    
    // Calculate reuse distance to next access
    // currentIndex is the current occurrence, currentIndex+1 is the next occurrence
    uint64_t currentReq = reqIds[currentIndex];
    uint64_t nextReq = reqIds[currentIndex + 1];
    uint64_t reuseDistance = (nextReq > currentReq) ? (nextReq - currentReq) : 0;
    
    // Debug: Print classification details occasionally
    static uint64_t debugCount = 0;
    if (debugCount < 10) {
        //
        printf("[Oracle] LPN=%lu, occurrence=%u/%lu, currentReq=%lu, nextReq=%lu, reuseDistance=%lu\n",
               lpn, currentIndex, reqIds.size(), currentReq, nextReq, reuseDistance);
        debugCount++;
    }
    
    // // If reuse distance < 64, it's HOT
    // if (reuseDistance < 256) {
    //     return 2;  // HOT
    // }
    
    // // Otherwise, it's WARM
    // return 1;  // WARM
      if (reuseDistance < 128)
        return 2; // HOT (soon reused)
    else if (reuseDistance < 1024)
        return 1; // WARM (medium reuse)
    else
        return 0; // COLD (long reuse)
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
    oracleWarmFreeBlocks.clear();
    oracleColdFreeBlocks.clear();
        // Initialize indices and IOMap states
    lastHotBlockIndex = 0;
    lastWarmBlockIndex = 0;
    lastColdBlockIndex = 0;
    lastHotBlockIOMap.reset();   // Reset with proper size
    lastColdBlockIOMap.reset();  // Reset with proper size
    lastWarmBlockIOMap.reset();
    // Use total physical blocks, not just pageCountToMaxPerf
    uint32_t totalBlocks = param.pageCountToMaxPerf;
    uint32_t hotPoolSize = totalBlocks / 3;  // 20% for hot pool
    uint32_t warmPoolSize = totalBlocks / 3;
    uint32_t coldPoolSize = totalBlocks - hotPoolSize - warmPoolSize;  // Remaining for cold

    cout << "Starting oracle pool population with total blocks: " << totalBlocks << endl;
    cout << "Target Hot pool size: " << hotPoolSize << endl;
    cout << "Target warm pool size: "<< warmPoolSize << endl;
    cout << "Target Cold pool size: " << coldPoolSize << endl;

    uint32_t hotAssigned = 0;
    uint32_t warmAssigned =0;
    uint32_t coldAssigned = 0;

   // First allocate blocks for the hot pool
    for (uint32_t i = 0; i < hotPoolSize && nFreeBlocks > 0; i++) {
        uint32_t blockIndex = getFreeBlock(i % param.pageCountToMaxPerf);
            if (blocks.find(blockIndex) == blocks.end()) {
        printf("[WARN] populateOraclePools: getFreeBlock returned non-present block %u\n", blockIndex);
        continue;
    }
        oracleHotFreeBlocks.push_back(blockIndex);
        blockAllocationId[blockIndex] = 2;  // Mark as hot (2 = hot)
        hotAssigned++;
    }

    // Then allocate for warm pool
    for (uint32_t i = 0; i < warmPoolSize && nFreeBlocks > 0; i++) {
        uint32_t blockIndex = getFreeBlock((i + hotPoolSize) % param.pageCountToMaxPerf);
        if (blocks.find(blockIndex) == blocks.end()) {
        printf("[WARN] populateOraclePools: getFreeBlock returned non-present block %u\n", blockIndex);
        continue;
    }
        oracleWarmFreeBlocks.push_back(blockIndex);
        blockAllocationId[blockIndex] = 1;  // Mark as warm (1 = warm)
        warmAssigned++;
    }

    // Finally allocate for cold pool
    for (uint32_t i = 0; i < coldPoolSize && nFreeBlocks > 0; i++) {
        uint32_t blockIndex = getFreeBlock((i + hotPoolSize + warmPoolSize) % param.pageCountToMaxPerf);
        if (blocks.find(blockIndex) == blocks.end()) {
        printf("[WARN] populateOraclePools: getFreeBlock returned non-present block %u\n", blockIndex);
        continue;
    }
        oracleColdFreeBlocks.push_back(blockIndex);
        blockAllocationId[blockIndex] = 0;  // Mark as cold (0 = cold)
        coldAssigned++;
    }

    cout << "Oracle pools populated:" << endl;
    cout << "Hot blocks assigned: " << oracleHotFreeBlocks.size() 
         << " (target: " << hotPoolSize << ")" << endl;
    cout << "Warm blocks assigned: " << oracleWarmFreeBlocks.size() 
         << " (target: " << warmPoolSize << ")" << endl;
    cout << "Cold blocks assigned: " << oracleColdFreeBlocks.size() 
         << " (target: " << coldPoolSize << ")" << endl;
    cout << "Free blocks remaining: " << nFreeBlocks << endl;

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
    blockAllocationId[blockToUse] = 2;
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
    blockAllocationId[replacement] = 2;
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
        blockToUse = getFreeBlock((lastColdBlockIndex + oracleHotFreeBlocks.size() + oracleWarmFreeBlocks.size()) % param.pageCountToMaxPerf);

        auto newBlockIt = blocks.find(blockToUse);
        if (newBlockIt == blocks.end()) {
            panic("Replacement cold block %u missing in blocks map", blockToUse);
        }

        oracleColdFreeBlocks[lastColdBlockIndex] = blockToUse;
        blockAllocationId[blockToUse] = 0;
        blockIt = newBlockIt;
    }

    // Handle full block
    if (blockIt->second.getNextWritePageIndex() == param.pagesInBlock) {
        uint32_t replacement = getFreeBlock((lastColdBlockIndex + oracleHotFreeBlocks.size() + oracleWarmFreeBlocks.size()) % param.pageCountToMaxPerf);

        auto replacementIt = blocks.find(replacement);
        if (replacementIt == blocks.end()) {
            panic("Replacement cold block %u missing in blocks map", replacement);
        }

        oracleColdFreeBlocks[lastColdBlockIndex] = replacement;
        blockAllocationId[replacement] = 0;
        blockIt = replacementIt;
        blockToUse = replacement;
        bReclaimMore = true;
    }

    return blockToUse;
}

// ---------- getOracleWarmBlock ----------
uint32_t PageMapping::getOracleWarmBlock(Bitset &iomap) {
    if (oracleWarmFreeBlocks.empty()) panic("Warm pool is empty");
    if (iomap.size() != lastWarmBlockIOMap.size()) panic("IOMap size mismatch");

    // Handle IO map like baseline
    if (!bRandomTweak || (lastWarmBlockIOMap & iomap).any()) {
        lastWarmBlockIndex = (lastWarmBlockIndex + 1) % oracleWarmFreeBlocks.size();
        lastWarmBlockIOMap = iomap;
    } else {
        lastWarmBlockIOMap |= iomap;
    }

    uint32_t blockToUse = oracleWarmFreeBlocks[lastWarmBlockIndex];
    auto blockIt = blocks.find(blockToUse);

    // Validate block: must exist and be marked warm
    if (blockIt == blocks.end() || !blockAllocationId.count(blockToUse) || blockAllocationId[blockToUse] != 1) {
        printf("[WARN] Warm block %u invalid or erased, replacing with a free block\n", blockToUse);
        blockToUse = getFreeBlock((lastWarmBlockIndex + oracleHotFreeBlocks.size()) % param.pageCountToMaxPerf);

        auto newBlockIt = blocks.find(blockToUse);
        if (newBlockIt == blocks.end()) {
            panic("Replacement warm block %u missing in blocks map", blockToUse);
        }

        oracleWarmFreeBlocks[lastWarmBlockIndex] = blockToUse;
        blockAllocationId[blockToUse] = 1;  // 1 = warm
        blockIt = newBlockIt;
    }

    // Handle full block
    if (blockIt->second.getNextWritePageIndex() == param.pagesInBlock) {
        uint32_t replacement = getFreeBlock((lastWarmBlockIndex + oracleHotFreeBlocks.size()) % param.pageCountToMaxPerf);

        auto replacementIt = blocks.find(replacement);
        if (replacementIt == blocks.end()) {
            panic("Replacement warm block %u missing in blocks map", replacement);
        }

        oracleWarmFreeBlocks[lastWarmBlockIndex] = replacement;
        blockAllocationId[replacement] = 1;  // 1 = warm
        blockIt = replacementIt;
        blockToUse = replacement;
        bReclaimMore = true;
    }

    return blockToUse;
}


// //log based oracle functions
// // ========== LOG-BASED ORACLE CLASSIFICATION ==========
// // Alternative to temperature-based: classify by invalidation time windows
// uint32_t PageMapping::classifyForLogOracle(uint64_t lpn) {
//     auto it = oracleReqSequences.find(lpn);
//     if (it == oracleReqSequences.end()) {
//         return 0;  // LPN not in oracle - use first segment
//     }
    
//     const std::vector<uint64_t> &reqIds = it->second;
    
//     // If only one access, put in last segment (long-lived/never dies)
//     if (reqIds.size() == 1) {
//         return numLogSegments - 1;
//     }
    
//     // Find current occurrence index
//     auto itSeen = observedWriteCount.find(lpn);
//     uint32_t currentIndex = 0;
//     if (itSeen != observedWriteCount.end()) {
//         currentIndex = itSeen->second;
//     }
    
//     // Safety check
//     if (currentIndex >= reqIds.size()) {
//         printf("[WARN-Log] LPN %lu: currentIndex %u >= reqIds.size %lu\n", 
//                lpn, currentIndex, reqIds.size());
//         return numLogSegments - 1;  // Last segment
//     }
    
//     // Calculate when this write will be invalidated
//     uint64_t invalidationTime;
//     if (currentIndex + 1 < reqIds.size()) {
//         // Will be invalidated at next write
//         uint64_t currentReqId = reqIds[currentIndex];
//         uint64_t nextReqId = reqIds[currentIndex + 1];
//         invalidationTime = nextReqId - currentReqId;
//     } else {
//         // Last access - never invalidated
//         invalidationTime = UINT64_MAX;
//     }
    
//     // Map to segment number based on invalidation time window
//     uint32_t segmentNumber;
//     if (invalidationTime == UINT64_MAX) {
//         // Never invalidated → last segment
//         segmentNumber = numLogSegments - 1;
//     } else {
//         // Calculate which time window this falls into
//         // Use modulo to distribute across k segments
//         uint32_t windowIndex = invalidationTime / logTimeWindowSize;
//         if(windowIndex >= numLogSegments - 1){
//           segmentNumber = numLogSegments - 1;
//         }
//         else {
//           segmentNumber = windowIndex;
//         }
//     }
    
//     // Debug output (first 10 classifications)
//     static uint64_t debugCount = 0;
//     if (debugCount < 10) {
//         printf("[Log Oracle] LPN=%lu, occurrence=%u/%lu, invalidTime=%lu, window=%lu, segment=%u\n",
//                lpn, currentIndex, reqIds.size(), invalidationTime, logTimeWindowSize, segmentNumber);
//         debugCount++;
//     }
    
//     return segmentNumber;
// }
////////////////////exp reuse distance based
uint32_t PageMapping::classifyForLogOracle(uint64_t lpn) {
    auto it = oracleReqSequences.find(lpn);
    if (it == oracleReqSequences.end()) return 0;

    const auto &reqIds = it->second;
    if (reqIds.empty()) return 0;

    uint32_t currentIndex = observedWriteCount[lpn];
    
    // 1. Check if dead/infinite (last access or beyond)
    if (currentIndex + 1 >= reqIds.size()) {
        return numLogSegments - 1; // Always last segment
    }

    uint64_t currentReq = reqIds[currentIndex];
    uint64_t nextReq    = reqIds[currentIndex + 1];
    uint64_t invalidationTime = (nextReq > currentReq) ? (nextReq - currentReq) : 0;

    // 2. Special case for 2 segments: (Finite vs Infinite)
    if (numLogSegments <= 2) {
        return 0; // Finite
    }

    // 3. Dynamic Exponential Mapping (Base-4)
    // Segments 0 to (numLogSegments - 2) follow exponential thresholds: 4, 16, 64, 256...
    // Segment (numLogSegments - 1) is reserved for Infinite (handled above)
    
    uint32_t segmentNumber = 0;
    uint64_t threshold = 4; // set base for seg Invalidation time
    
    // ✅ RESTORED: Loop up to numLogSegments - 2
    // This ensures finite data is capped at the second-to-last segment (e.g., Seg 8)
    // and the last segment (e.g., Seg 9) is strictly reserved for Dead/Infinite data.
    while (segmentNumber < numLogSegments - 2 && invalidationTime > threshold) {
        threshold *= 4;  //  dynamic config time
        segmentNumber++;
    }

    // debug print (first few only)
    static uint64_t debugCount = 0;
    if (debugCount < 10) {
        printf("[Log Oracle DYNAMIC] LPN=%lu invalidTime=%lu -> segment=%u/%u threshold=%lu\n",
               lpn, invalidationTime, segmentNumber, numLogSegments, threshold);
        debugCount++;
    }

    return segmentNumber;
}
// ========== LOG-BASED ORACLE SEGMENT INITIALIZATION ========== not weighted just simple
// void PageMapping::populateLogSegments() {
//     int oldTagged = 0;
// for (auto &kv : blockAllocationId) {
//     if (kv.second == 1) oldTagged++;
// }
// printf("[DEBUG] Before populateLogSegments: %d blocks have tag=1\n", oldTagged);

//     logSegmentBlocks.clear();
//     lastLogSegmentIndex.clear();
//     lastLogSegmentIOMap.clear();
//      // 🧹 Reset allocation ID map so old (0/1/2) pool tags don't leak in
//     blockAllocationId.clear();
//     uint32_t totalBlocks = param.pageCountToMaxPerf;
//     uint32_t blocksPerSegment = totalBlocks / numLogSegments;
//     uint32_t remainder = totalBlocks % numLogSegments;
    
//     cout << "Starting log segment population with total blocks: " << totalBlocks << endl;
//     cout << "Number of log segments: " << numLogSegments << endl;
//     cout << "Blocks per segment: " << blocksPerSegment << endl;
//     cout << "Time window size: " << logTimeWindowSize << " requests" << endl;
    
//     uint32_t blockId = 0;
//     uint32_t totalAssigned = 0;  // Track successful assignments like 3-pool oracle
    
//     for (uint32_t seg = 0; seg < numLogSegments; seg++) {
//         std::vector<uint32_t> segmentPool;
        
//         // Calculate size of this segment (distribute remainder)
//         uint32_t segmentSize = blocksPerSegment + (seg < remainder ? 1 : 0);
//         uint32_t segmentAssigned = 0;  // Track assignments for this segment
        
//         // Allocate blocks to this segment - ROBUST ALLOCATION like 3-pool oracle
//         for (uint32_t i = 0; i < segmentSize && nFreeBlocks > 0; i++) {
//             // Use same reliable allocation pattern as 3-pool oracle
//             uint32_t bid = getFreeBlock((blockId + i) % param.pageCountToMaxPerf);
            
//             // ROBUST VALIDATION: Same pattern as 3-pool oracle
//             if (blocks.find(bid) == blocks.end()) {
//                 printf("[WARN] populateLogSegments: getFreeBlock returned non-present block %u for segment %u\n", bid, seg);
//                 continue;  // Skip this block and try next (same as 3-pool oracle)
//             }
            
//             segmentPool.push_back(bid);
//             blockAllocationId[bid] = seg;  // Mark which segment this block belongs to (0 to k-1)
//             segmentAssigned++;  // Track successful assignment
//             totalAssigned++;    // Track total successful assignments
//         }
        
//         // Update blockId for next segment allocation
//         blockId += segmentSize;
        
//         logSegmentBlocks.push_back(segmentPool);
//         lastLogSegmentIndex.push_back(0);
//         lastLogSegmentIOMap.push_back(Bitset(param.ioUnitInPage));
        
//         printf("Log Segment %u: assigned %u blocks (target: %u, time window: %lu-%lu requests)\n", 
//                seg, segmentAssigned, segmentSize, seg * logTimeWindowSize, (seg + 1) * logTimeWindowSize);
//     }
    
//     cout << "Log segments populated successfully:" << endl;
//     cout << "Total blocks assigned: " << totalAssigned << " (target: " << totalBlocks << ")" << endl;
//     cout << "Free blocks remaining: " << nFreeBlocks << endl;
//     logSegmentsPopulated = true;
// }
// // ========== LOG-BASED ORACLE SEGMENT INITIALIZATION (ROBUST + WEIGHTED) ==========
void PageMapping::populateLogSegments() {
    // --- Diagnostics: old tagged blocks ---
    int oldTagged = 0;
    for (auto &kv : blockAllocationId) {
        if (kv.second == 1) oldTagged++;
    }
    printf("[DEBUG] Before populateLogSegments: %d blocks have tag=1\n", oldTagged);

    // --- Reset state ---
    logSegmentBlocks.clear();
    lastLogSegmentIndex.clear();
    lastLogSegmentIOMap.clear();
    blockAllocationId.clear(); // reset previous pool tags

    uint32_t totalBlocks = param.pageCountToMaxPerf;
    printf("Starting log segment population with total blocks: %u\n", totalBlocks);
    printf("Number of log segments: %u\n", numLogSegments);
    printf("Time window size: %lu requests\n", logTimeWindowSize);

    // ---------- 🧮 Weighted allocation ----------
    std::vector<double> weights(numLogSegments, 1.0);

    // Bias hot (seg 0) and cold (last) segments
    // if (numLogSegments >= 3) {
    //     weights[0] = 3.0;                              // hot data → more blocks
    //     weights[numLogSegments - 1] = 2.0;             // cold data → reserve more
    // }
    for (uint32_t seg = 0; seg < numLogSegments; seg++) {
     weights[seg] = static_cast<double>(seg + 1);   // ✅ RESTORED: Seg0=1 ... Seg(n-1)=n
    }

    double totalWeight = std::accumulate(weights.begin(), weights.end(), 0.0);
    std::vector<uint32_t> segmentSizes(numLogSegments, 0);

    uint32_t totalAssignedBlocks = 0;
    for (uint32_t seg = 0; seg < numLogSegments; seg++) {
        segmentSizes[seg] = static_cast<uint32_t>((weights[seg] / totalWeight) * totalBlocks);
        totalAssignedBlocks += segmentSizes[seg];
    }

    // Handle rounding remainder
    while (totalAssignedBlocks < totalBlocks) {
        for (uint32_t seg = 0; seg < numLogSegments && totalAssignedBlocks < totalBlocks; seg++) {
            segmentSizes[seg]++;
            totalAssignedBlocks++;
        }
    }

    printf("Weighted block allocation per segment:\n");
    for (uint32_t seg = 0; seg < numLogSegments; seg++) {
        printf("  Segment %u: weight=%.2f -> %u blocks\n", seg, weights[seg], segmentSizes[seg]);
    }

    // ---------- 🧱 Robust block allocation loop ----------
    uint32_t blockId = 0;
    uint32_t globalAssigned = 0;

    for (uint32_t seg = 0; seg < numLogSegments; seg++) {
        std::vector<uint32_t> segmentPool;
        uint32_t segmentSize = segmentSizes[seg];
        uint32_t segmentAssigned = 0;

        for (uint32_t i = 0; i < segmentSize && nFreeBlocks > 0; i++) {
            uint32_t candidate = getFreeBlock((blockId + i) % param.pageCountToMaxPerf);

            // --- Robust validation ---
            if (blocks.find(candidate) == blocks.end()) {
                printf("[WARN] populateLogSegments: invalid block %u for segment %u\n", candidate, seg);
                continue;
            }

            // Assign
            segmentPool.push_back(candidate);
            blockAllocationId[candidate] = seg;
            segmentAssigned++;
            globalAssigned++;
        }

        blockId += segmentSize;
        logSegmentBlocks.push_back(segmentPool);
        lastLogSegmentIndex.push_back(0);
        lastLogSegmentIOMap.push_back(Bitset(param.ioUnitInPage));

        printf("Log Segment %u: assigned %u blocks (target: %u, time window: %lu-%lu requests)\n",
               seg, segmentAssigned, segmentSize,
               seg * logTimeWindowSize, (seg + 1) * logTimeWindowSize);
    }

    // ---------- Summary ----------
    printf("Log segments populated successfully:\n");
    printf("  Total assigned blocks: %u (target: %u)\n", globalAssigned, totalBlocks);
    printf("  Free blocks remaining: %u\n", nFreeBlocks);

    logSegmentsPopulated = true;
}

// ---------- getLogSegmentBlock ----------
uint32_t PageMapping::getLogSegmentBlock(uint32_t segmentNumber, Bitset &iomap) {
    if (segmentNumber >= numLogSegments) {
        printf("[WARN] Invalid segment number %u, using segment 0\n", segmentNumber);
        segmentNumber = 0;
    }
    
    if (logSegmentBlocks[segmentNumber].empty()) {
        panic("Log segment %u is empty", segmentNumber);
    }
    
    if (iomap.size() != lastLogSegmentIOMap[segmentNumber].size()) {
        panic("IOMap size mismatch in log segment %u", segmentNumber);
    }
    
    // Handle IOMap like hot/warm/cold pools
    if (!bRandomTweak || (lastLogSegmentIOMap[segmentNumber] & iomap).any()) {
        lastLogSegmentIndex[segmentNumber] = 
            (lastLogSegmentIndex[segmentNumber] + 1) % logSegmentBlocks[segmentNumber].size();
        lastLogSegmentIOMap[segmentNumber] = iomap;
    } else {
        lastLogSegmentIOMap[segmentNumber] |= iomap;
    }
    
    uint32_t blockToUse = logSegmentBlocks[segmentNumber][lastLogSegmentIndex[segmentNumber]];
    auto blockIt = blocks.find(blockToUse);
    
    // ROBUST VALIDATION: Same pattern as 3-pool oracle
    // Level 1: Check if block is invalid, erased, or has wrong allocation ID
    if (blockIt == blocks.end() || 
        !blockAllocationId.count(blockToUse) || 
        blockAllocationId[blockToUse] != segmentNumber) {
        
        // Get a replacement block (same robust pattern as 3-pool)
        blockToUse = getFreeBlock(lastLogSegmentIndex[segmentNumber] % param.pageCountToMaxPerf);
        
        // Ensure replacement block exists in blocks map
        auto newBlockIt = blocks.find(blockToUse);
        if (newBlockIt == blocks.end()) {
            panic("Replacement log segment block %u missing in blocks map", blockToUse);
        }
        
        // Update segment pool and allocation ID
        logSegmentBlocks[segmentNumber][lastLogSegmentIndex[segmentNumber]] = blockToUse;
        blockAllocationId[blockToUse] = segmentNumber;
        blockIt = newBlockIt;
    }
    
    // ROBUST FULL BLOCK HANDLING: Same pattern as 3-pool oracle  
    // Level 2: Check if block is full and needs replacement
    if (blockIt->second.getNextWritePageIndex() == param.pagesInBlock) {
       // CRITICAL: Get replacement block from the SAME SEGMENT to maintain affinity
        uint32_t replacement = 0;
        bool foundReplacement = false;
        
        // First try: Get a free block that belongs to this segment
        for (uint32_t attempt = 0; attempt < param.pageCountToMaxPerf && !foundReplacement; attempt++) {
            uint32_t candidateBlock = getFreeBlock((lastLogSegmentIndex[segmentNumber] + attempt) % param.pageCountToMaxPerf);
            
            // Check if this block already belongs to our segment or is unassigned
            if (!blockAllocationId.count(candidateBlock) || blockAllocationId[candidateBlock] == segmentNumber) {
                replacement = candidateBlock;
                foundReplacement = true;
                //printf("[DEBUG] Segment %u found affinity replacement block %u\n", segmentNumber, replacement);
            }
        }
        
        // Fallback: If no segment-affinity block found, use any free block
        if (!foundReplacement) {
            replacement = getFreeBlock(lastLogSegmentIndex[segmentNumber] % param.pageCountToMaxPerf);
            printf("[DEBUG] Segment %u using fallback replacement block %u\n", segmentNumber, replacement);
            if (blockAllocationId.count(replacement)) {
                printf("[DEBUG] Fallback block %u had previous allocID %u (will override)\n", 
                       replacement, blockAllocationId[replacement]);
            }
        }
        // Ensure replacement block exists in blocks map
        auto replacementIt = blocks.find(replacement);
        if (replacementIt == blocks.end()) {
            panic("Replacement log segment block %u missing in blocks map", replacement);
        }
        
        // Update segment pool and allocation ID
        logSegmentBlocks[segmentNumber][lastLogSegmentIndex[segmentNumber]] = replacement;
        blockAllocationId[replacement] = segmentNumber;
        blockIt = replacementIt;
        blockToUse = replacement;
        bReclaimMore = true;
    }
    
    return blockToUse;
}

// ---------- getHeliosSegmentBlock (sequential "death-time cohesive" fill) ----------
//
// Unlike getLogSegmentBlock, which round-robins writes across ALL blocks in a
// segment pool (so every block accumulates writes spread across the whole
// trace -> wide death-time spread), HELIOS fills ONE active block to
// completion before rolling to the next. Each sealed block therefore holds a
// contiguous run of writes from a narrow time window; combined with the
// lifetime-class separation from the predictor, co-located pages die in a
// narrow window -> victim blocks invalidate together -> lower WA.
uint32_t PageMapping::getHeliosSegmentBlock(uint32_t segmentNumber, Bitset &iomap) {
    if (segmentNumber >= numLogSegments) {
        printf("[HELIOS][WARN] Invalid segment number %u, using segment 0\n", segmentNumber);
        segmentNumber = 0;
    }
    if (logSegmentBlocks[segmentNumber].empty()) {
        panic("HELIOS log segment %u is empty", segmentNumber);
    }
    if (iomap.size() != lastLogSegmentIOMap[segmentNumber].size()) {
        panic("HELIOS IOMap size mismatch in log segment %u", segmentNumber);
    }

    // Stripe bookkeeping (for parallelism modelling only). HELIOS does NOT use
    // it to advance the pool slot — the active block is only rolled on full.
    if (!bRandomTweak || (lastLogSegmentIOMap[segmentNumber] & iomap).any()) {
        lastLogSegmentIOMap[segmentNumber] = iomap;
    } else {
        lastLogSegmentIOMap[segmentNumber] |= iomap;
    }

    const uint32_t poolSize =
        static_cast<uint32_t>(logSegmentBlocks[segmentNumber].size());
    uint32_t idx = lastLogSegmentIndex[segmentNumber];

    // Walk pool slots starting at the active one. Reuse the current block until
    // it is full; on full, seal and advance to the next slot (epoch boundary).
    for (uint32_t guard = 0; guard <= poolSize; ++guard) {
        uint32_t bid = logSegmentBlocks[segmentNumber][idx];
        auto it = blocks.find(bid);

        const bool valid = (it != blocks.end()) &&
                           blockAllocationId.count(bid) &&
                           blockAllocationId[bid] == segmentNumber;

        if (valid) {
            if (it->second.getNextWritePageIndex() != param.pagesInBlock) {
                // Active, segment-owned, not full -> keep filling here.
                lastLogSegmentIndex[segmentNumber] = idx;
                return bid;
            }
            // Full -> seal this block, roll to the next slot (death-time epoch).
            idx = (idx + 1) % poolSize;
            bReclaimMore = true;
            continue;
        }

        // Slot block is missing/erased/re-tagged -> pull a fresh free block with
        // segment affinity and pin it to this slot.
        uint32_t replacement = 0;
        bool found = false;
        for (uint32_t attempt = 0;
             attempt < param.pageCountToMaxPerf && !found; ++attempt) {
            uint32_t cand = getFreeBlock((idx + attempt) % param.pageCountToMaxPerf);
            if (!blockAllocationId.count(cand) ||
                blockAllocationId[cand] == segmentNumber) {
                replacement = cand;
                found = true;
            }
        }
        if (!found) {
            replacement = getFreeBlock(idx % param.pageCountToMaxPerf);
        }
        auto repIt = blocks.find(replacement);
        if (repIt == blocks.end()) {
            panic("HELIOS replacement block %u missing in blocks map", replacement);
        }
        logSegmentBlocks[segmentNumber][idx] = replacement;
        blockAllocationId[replacement] = segmentNumber;
        lastLogSegmentIndex[segmentNumber] = idx;
        return replacement;
    }

    // Fallback: every slot was full -> allocate a fresh block into the active
    // slot so the write can proceed (GC will reclaim space shortly).
    uint32_t replacement = getFreeBlock(idx % param.pageCountToMaxPerf);
    auto repIt = blocks.find(replacement);
    if (repIt == blocks.end()) {
        panic("HELIOS fallback replacement block %u missing in blocks map", replacement);
    }
    logSegmentBlocks[segmentNumber][idx] = replacement;
    blockAllocationId[replacement] = segmentNumber;
    lastLogSegmentIndex[segmentNumber] = idx;
    bReclaimMore = true;
    return replacement;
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

  // ===== HELIOS: segment-aware cost-benefit victim selection =====
  // Overrides the default global-greedy policy when the HELIOS knob is on.
  // Cheap low-valid hot blocks are reclaimed first; expensive high-valid cold
  // blocks are deferred until free space is tight (see HeliosManager::victimScore).
  if (::enableHELIOS && ::enableHeliosSegAwareGC && heliosManager) {
    std::vector<std::pair<uint32_t, double>> hweight;
    hweight.reserve(blocks.size());
    const double fr = freeBlockRatio();

    for (auto &iter : blocks) {
      // Only fully-written blocks are GC candidates.
      if (iter.second.getNextWritePageIndex() != param.pagesInBlock) {
        continue;
      }
      uint32_t seg = numLogSegments - 1;
      auto ai = blockAllocationId.find(iter.first);
      if (ai != blockAllocationId.end()) {
        seg = ai->second;
      }
      const uint64_t la = iter.second.getLastAccessedTime();
      const double age = (tick > la) ? static_cast<double>(tick - la) : 1.0;
      const double score = heliosManager->victimScore(
          iter.second.getValidPageCountRaw(), param.pagesInBlock, age, seg,
          numLogSegments, fr);
      hweight.push_back({iter.first, score});
    }

    // Higher score = better victim. Sort descending, take nBlocks.
    std::sort(hweight.begin(), hweight.end(),
              [](const std::pair<uint32_t, double> &a,
                 const std::pair<uint32_t, double> &b) -> bool {
                return a.second > b.second;
              });

    nBlocks = MIN(nBlocks, hweight.size());
    for (uint64_t i = 0; i < nBlocks; i++) {
      list.push_back(hweight.at(i).first);
    }
    tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::SELECT_VICTIM_BLOCK);
    return;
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
  

  // ==========================================================
// GC VICTIM FILTERING: STRICT INCREMENTAL SEGMENT BLOCK FINDING
// ==========================================================
// ALGORITHM: Try segments in STRICT ORDER: seg 0 → seg 1 → seg 2 → ...
// - Start from segment 0 (HOTTEST data, most likely to have invalid pages)
// - Check if ANY blocks from segment 0 are in victim candidate list
// - If YES: Take ALL blocks from segment 0, STOP searching
// - If NO:  Move to segment 1, repeat
// - Continue until finding a segment with victims OR hitting gcMaxSegment limit
//
// RATIONALE:
// - Segment 0 (HOT):  Pages invalidated quickly → LOW migration cost
// - Segment 1-2 (HOT): Similar to seg 0
// - Segment 3-6 (WARM): Moderate migration cost
// - Segment 7-9 (COLD): Pages stay valid long → HIGH migration cost
//
// By preferring lower segments, we minimize valid page migrations during GC.
// ==========================================================

// EXPERIMENT CONFIGURATION: Set which segments to allow for GC
// gcMaxSegment = 1 → ONLY segment 0 (most restrictive, lowest WA)
// gcMaxSegment = 2 → Segments 0, 1
// gcMaxSegment = 3 → Segments 0, 1, 2 (current setting)
// gcMaxSegment = 4 → Segments 0, 1, 2, 3
// gcMaxSegment = 5 → Segments 0, 1, 2, 3, 4
// gcMaxSegment = 5 → Segments 0, 1, 2, 3, 4
// ... up to 10 for all segments 0-9 (no restriction)
// gcMaxSegment = 10 for 12 segments means segments 0-10 (excludes Segment 11)
static uint32_t gcMaxSegment = (numLogSegments > 1) ? numLogSegments - 1 : 1; // ✅ UPDATED: Strictly exclude Dead segment (last one)
// printf("[Log Oracle] GC Search Policy: Segments 0 to %u (Segment %u is RESERVED/DEAD)\n", 
//        gcMaxSegment - 1, numLogSegments - 1);

std::vector<uint32_t> filteredVictims;
bool found = false;
uint32_t selectedSegment = UINT32_MAX;

// Track statistics per experiment run
static uint64_t totalGCAttempts = 0;
static uint64_t gcFromEachSeg[32] = {0}; // ✅ UPDATED: Support up to 32 segments
//static uint64_t failedGCAttempts = 0;

totalGCAttempts++;

// ========== STRICT INCREMENTAL SEARCH ==========
// Try segments in STRICT increasing order: 0 → 1 → 2 → ... → (gcMaxSegment-1)
// IMPORTANT: We break as soon as we find ANY blocks in a segment!
if (::enableLogOracle) {
for (uint32_t seg = 0; seg < gcMaxSegment && seg < numLogSegments; seg++) {
    
    // Check ALL victim candidate blocks to see if they belong to current segment
    for (uint32_t blk : blocksToReclaim) {

        auto it = blockAllocationId.find(blk);
        if (it == blockAllocationId.end()) continue;  // Block has no segment tag, skip

        // Does this block belong to the current segment we're checking?
        if (it->second == seg) {
            filteredVictims.push_back(blk);  // Add to filtered list
            found = true;
            selectedSegment = seg;
        }
    }

    // ALLOW GC to collect from all segments found in candidate list
    // This prevents forced reclamation of full hot blocks when cold blocks are available
    if (found) {
        gcFromEachSeg[selectedSegment]++;
        ftlStats.victimSegmentCounts[selectedSegment]++; // ✅ Track victim segments
        break; // ✅ FIXED: Stop searching as soon as we find blocks in a segment (Strict Incremental)
    }
  }

// ========== RESULT HANDLING ==========
// CRITICAL: Check if we found victims within allowed segments
  if (!filteredVictims.empty()) {
    // SUCCESS: Found blocks in allowed segment range
    blocksToReclaim.swap(filteredVictims);  // Replace victim list with filtered results
    
    // Print first few GCs to verify STRICT incremental behavior
    if (gcCounter <= 10) {
        printf("[GC #%d] STRICT: Using segment %u (allowed: 0-%u), victims=%zu\n",
               gcCounter, selectedSegment, gcMaxSegment-1, blocksToReclaim.size());
    }
  }
}
//     // FAILURE: No blocks found in allowed segments 0 to (gcMaxSegment-1)!
//     failedGCAttempts++;
    
//     // Print warning every 100 failures with detailed statistics
//     // if (failedGCAttempts % 100 == 1) {
//     //     printf("\n[WARNING] GC #%d: No blocks available in segments 0-%u!\n",
//     //            gcCounter, gcMaxSegment-1);
//     //     printf("  Failed GC attempts: %lu / %lu (%.1f%%)\n",
//     //            failedGCAttempts, totalGCAttempts,
//     //            100.0 * failedGCAttempts / totalGCAttempts);
//     //     printf("  GC count per segment:");
//     //     for (uint32_t s = 0; s < numLogSegments && s < 32; s++) { // ✅ UPDATED: Dynamic loop
//     //         printf(" seg%u=%lu", s, gcFromEachSeg[s]);
//     //     }
//     //     printf("\n");
//     // }
    
//     // CRITICAL FAILURE: Too many consecutive failures
//     // This means gcMaxSegment is TOO RESTRICTIVE for this workload
//     // if (failedGCAttempts > 1000) {
//     //     printf("\n╔════════════════════════════════════════════════════════════╗\n");
//     //     printf("║  CRITICAL ERROR: GC FAILURE LIMIT EXCEEDED!               ║\n");
//     //     printf("╚════════════════════════════════════════════════════════════╝\n\n");
//     //     printf("STRICT INCREMENTAL SEGMENT GC FAILURE ANALYSIS:\n");
//     //     printf("─────────────────────────────────────────────────────────────\n");
//     //     printf("  Configuration: gcMaxSegment = %u\n", gcMaxSegment);
//     //     printf("  Allowed segments for GC: 0 to %u (STRICT incremental)\n", gcMaxSegment-1);
//     //     printf("  Total GC attempts: %lu\n", totalGCAttempts);
//     //     printf("  Failed attempts: %lu (%.1f%%)\n",
//     //            failedGCAttempts, 100.0 * failedGCAttempts / totalGCAttempts);
//     //     printf("\n  STRICT GC Behavior:\n");
//     //     printf("  - Always tries segment 0 first (hottest)\n");
//     //     printf("  - Only tries segment 1 if segment 0 has NO blocks\n");
//     //     printf("  - Only tries segment 2 if segments 0,1 have NO blocks\n");
//     //     printf("  - Stops at FIRST segment with ANY available blocks\n");
//     //     printf("\n  Actual GC distribution:\n");
//     //     uint64_t totalSuccessfulGC = 0;
//     //     for (uint32_t s = 0; s < numLogSegments && s < 32; s++) {
//     //         totalSuccessfulGC += gcFromEachSeg[s];
//     //     }

//     //     printf("\n  Actual GC distribution (Total Successful: %lu):\n", totalSuccessfulGC);
//     //     if (totalSuccessfulGC > 0) {
//     //         for (uint32_t s = 0; s < numLogSegments && s < 32; s++) {
//     //             if (gcFromEachSeg[s] > 0) {
//     //                 printf("    Segment %u: %lu GCs (%.1f%%)\n", 
//     //                        s, gcFromEachSeg[s], 
//     //                        100.0 * gcFromEachSeg[s] / totalSuccessfulGC);
//     //             }
//     //         }
//     //     }
//     //     printf("\n  DIAGNOSIS:\n");
//     //     printf("  The allowed segments (0-%u) do not have enough free blocks\n", gcMaxSegment-1);
//     //     printf("  to sustain GC operations for this workload.\n");
//     //     printf("\n  RECOMMENDATIONS:\n");
//     //     printf("  1. Increase gcMaxSegment to %u and re-run\n", gcMaxSegment + 1);
//     //     printf("  2. Current sweet spot is likely between %u and %u\n", 
//     //            gcMaxSegment, gcMaxSegment + 2);
//     //     printf("  3. If gcMaxSegment=3 failed, try gcMaxSegment=4 or 5\n");
//     //     printf("\n[SIMULATION TERMINATED - Cannot continue with current config]\n");
//     //     printf("─────────────────────────────────────────────────────────────\n\n");
//     //     fflush(stdout);
//     //     //std::exit(1);
//     // }
    
//     // Fallback: Use original victim list (from any segment)
//     // NOTE: This breaks STRICT incremental behavior but prevents deadlock
//     printf("[GC #%d] FALLBACK: Using victims from any segment (strict mode relaxed)\n", gcCounter);
// }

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
                      if (::enableRADP) {
                          radpPredictor->NotifyGCMove(lpns.at(idx));
                      }
                      if (::enableHELIOS) {
                          heliosManager->onGcMove(lpns.at(idx));
                      }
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
                    if (::enableRADP) {
                        radpPredictor->NotifyGCMove(lpns.at(idx));
                    }
                    if (::enableHELIOS) {
                        heliosManager->onGcMove(lpns.at(idx));
                    }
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

      // ==== ONLY GC for short-lived segments (0,1,2) ====
// uint32_t seg = blockAllocationId.count(iter) ? blockAllocationId[iter] : 0;
// if (seg > 2) {
//     // skip this block; do not migrate its pages
//     continue;
// }
// ==== END =========================================

      // printf("GCCounter %d PagesToMove %u\n", gcCounter
      // ,block->second.getValidPageCount());
      //  bool blockAccessFlag =
      //  isBlockHotorCold(block->second.getBlockIndex());
      // Copy valid pages to free block
      // int pageIndexer=0;
      stat.cachedPageCount += block->second.getCachedPageCount();
      stat.totalValidPagesMovement += block->second.getValidPageCount();
      std::vector<uint64_t> currentVictimLpns;
      for (uint32_t pageIndex = 0; pageIndex < param.pagesInBlock;
           pageIndex++) {  // for each page in the victim block
        // Valid?
        if (block->second.isPageValid(pageIndex)) {
          if (block->second.getPageInfo(pageIndex, lpns, bit)) {
            // Collect LPNs for Heterogeneity SpanRatio experiment
            for (auto l : lpns) {
                currentVictimLpns.push_back(l);
            }
            if (!bRandomTweak) {
              bit.set();
            }
            std::unordered_map<uint32_t, Block>::iterator freeBlock;
            // Retrieve free block
if (::oracleRun) {
    uint64_t lpn = lpns[0]; // representative LPN for this valid page
    
    // GC migration: Classify based on CURRENT occurrence (don't increment)
    // GC is just moving existing data, not a new user write
    uint32_t temperature = classifyLPNTemperature(lpn);
    
    // DO NOT increment observedWriteCount during GC - it's not a new occurrence
    // The occurrence count should only increase on actual user writes
    
    // Track GC migration statistics
    static uint64_t gcHotMoves = 0, gcWarmMoves = 0, gcColdMoves = 0;
    if (temperature == 2) gcHotMoves++;
    else if (temperature == 1) gcWarmMoves++;
    else gcColdMoves++;
    
    static uint64_t lastGcStatsPrint = 0;
    if (gcCounter > 0 && gcCounter % 100 == 0 && (uint64_t)gcCounter != lastGcStatsPrint) {

        uint64_t gcTotal = gcHotMoves + gcWarmMoves + gcColdMoves;
        if (gcTotal > 0) {
            printf("[GC Oracle Stats] GC#%d: Hot=%lu (%.1f%%), Warm=%lu (%.1f%%), Cold=%lu (%.1f%%)\n",
                   gcCounter, gcHotMoves, 100.0*gcHotMoves/gcTotal,
                   gcWarmMoves, 100.0*gcWarmMoves/gcTotal,
                   gcColdMoves, 100.0*gcColdMoves/gcTotal);
        }
        lastGcStatsPrint = gcCounter;
    }

    // Select target block based on temperature
    if (temperature == 2) {  // HOT
        blockToUse = getOracleHotBlock(bit);
    } else if (temperature == 1) {  // WARM
        blockToUse = getOracleWarmBlock(bit);
    } else {  // COLD (0)
        blockToUse = getOracleColdBlock(bit);
    }

    freeBlock = blocks.find(blockToUse);

    // Safety fallback
    if (freeBlock == blocks.end() ||
        !blockAllocationId.count(blockToUse) || 
        blockAllocationId[blockToUse] != temperature) {
        
        printf("[WARN] GC block %u invalid (expected temp=%u), falling back to baseline\n", 
               blockToUse, temperature);
        blockToUse = getLastFreeBlock(bit);
        freeBlock = blocks.find(blockToUse);
    }
} 
      else if (::enableLogOracle) {
        uint64_t lpn = lpns[0]; // representative LPN
        uint32_t segmentNumber = classifyForLogOracle(lpn);
        
        blockToUse = getLogSegmentBlock(segmentNumber, bit);
        freeBlock = blocks.find(blockToUse);
        
        if (freeBlock == blocks.end() ||
            !blockAllocationId.count(blockToUse) || 
            blockAllocationId[blockToUse] != segmentNumber) {
            blockToUse = getLastFreeBlock(bit);
            freeBlock = blocks.find(blockToUse);
        }
        if (segmentNumber < 32) {
            ftlStats.gcSegmentMoves[segmentNumber]++; // ✅ Track GC migration
            
            // Track source -> destination matrix
            uint32_t sourceSeg = 0;
            auto itAlloc = blockAllocationId.find(iter); // block->first (iter is the victim block id)
            if (itAlloc != blockAllocationId.end()) {
                sourceSeg = itAlloc->second;
            }
            if (sourceSeg < 32) {
                ftlStats.migrationMatrix[sourceSeg][segmentNumber]++;
            }
        }
      }
      else if (::enableRegionML) {
        uint64_t lpn = lpns[0];
        uint32_t segment = regionMLManager->predict(lpn, tick, false); // false = not history
        blockToUse = getLogSegmentBlock(segment, bit);
        freeBlock = blocks.find(blockToUse);
        if (freeBlock == blocks.end()) {
            blockToUse = getLastFreeBlock(bit);
            freeBlock = blocks.find(blockToUse);
        }
        if (segment < 32) {
            ftlStats.gcSegmentMoves[segment]++; // ✅ Track GC migration
            
            uint32_t sourceSeg = 0;
            auto itAlloc = blockAllocationId.find(iter);
            if (itAlloc != blockAllocationId.end()) sourceSeg = itAlloc->second;
            if (sourceSeg < 32) ftlStats.migrationMatrix[sourceSeg][segment]++;
        }
      }
      else if (::useHistoryBasedPrediction) {
        uint64_t lpn = lpns[0];
        uint32_t segment = regionMLManager->predict(lpn, tick, true); // true = history
        blockToUse = getLogSegmentBlock(segment, bit);
        freeBlock = blocks.find(blockToUse);
        if (freeBlock == blocks.end()) {
            blockToUse = getLastFreeBlock(bit);
            freeBlock = blocks.find(blockToUse);
        }
        if (segment < 32) {
            ftlStats.gcSegmentMoves[segment]++; // ✅ Track GC migration
            
            uint32_t sourceSeg = 0;
            auto itAlloc = blockAllocationId.find(iter);
            if (itAlloc != blockAllocationId.end()) sourceSeg = itAlloc->second;
            if (sourceSeg < 32) ftlStats.migrationMatrix[sourceSeg][segment]++;
        }
      }
      else if (::enableMiDAS) {
        // MiDAS Chained Migration: survivors from Group i move to Group i+1
        uint32_t currentGroup = 0;
        auto itAlloc = blockAllocationId.find(iter);
        if (itAlloc != blockAllocationId.end()) {
            currentGroup = itAlloc->second;
        }
        
        uint32_t nextGroup = midasManager->getNextMigrationGroup(currentGroup);
        blockToUse = getLogSegmentBlock(nextGroup, bit);
        freeBlock = blocks.find(blockToUse);
        
        if (freeBlock == blocks.end()) {
            blockToUse = getLastFreeBlock(bit);
            freeBlock = blocks.find(blockToUse);
        }
        if (nextGroup < 32) {
            ftlStats.gcSegmentMoves[nextGroup]++; // ✅ Track GC migration
            
            uint32_t sourceSeg = 0;
            auto itAlloc = blockAllocationId.find(iter);
            if (itAlloc != blockAllocationId.end()) sourceSeg = itAlloc->second;
            if (sourceSeg < 32) ftlStats.migrationMatrix[sourceSeg][nextGroup]++;
        }
      }
      else if (::enableRADP) {
        uint64_t lpn = lpns[0];
        // PeekSegment: read-only RST lookup — no insert, no evict, no churn
        uint32_t segment = radpPredictor->PeekSegment(lpn);
        blockToUse = getLogSegmentBlock(segment, bit);
        freeBlock = blocks.find(blockToUse);
        if (freeBlock == blocks.end()) {
            blockToUse = getLastFreeBlock(bit);
            freeBlock = blocks.find(blockToUse);
        }
        // Passive GC learning: only updates existing RST entries
        radpPredictor->NotifyGCMove(lpn);
      }
      else if (::enableHELIOS) {
        uint64_t lpn = lpns[0];
        // Read-only lifetime lookup for the migrated page (no RST churn),
        // then sequential death-time-cohesive placement in that segment.
        uint32_t segment = heliosManager->peekSegment(lpn);
        blockToUse = ::enableHeliosDeathTime
                         ? getHeliosSegmentBlock(segment, bit)
                         : getLogSegmentBlock(segment, bit);
        freeBlock = blocks.find(blockToUse);
        if (freeBlock == blocks.end()) {
            blockToUse = getLastFreeBlock(bit);
            freeBlock = blocks.find(blockToUse);
        }
        if (segment < 32) {
            ftlStats.gcSegmentMoves[segment]++;
            uint32_t sourceSeg = 0;
            auto itAlloc = blockAllocationId.find(iter);
            if (itAlloc != blockAllocationId.end()) sourceSeg = itAlloc->second;
            if (sourceSeg < 32) ftlStats.migrationMatrix[sourceSeg][segment]++;
        }
        // Note: cold reinforcement (onGcMove) is invoked at the actual page
        // relocation sites, matching RADP's NotifyGCMove placement.
      }

    // ------------------------
    //  LOG-BASED ORACLE GC (robust)
    // ------------------------

    // Per-GC temporary allocation state
  //   static thread_local std::vector<uint32_t> activeBlockForSeg;
  //   static thread_local std::vector<uint32_t> pagesInActive;

  //   if (activeBlockForSeg.size() != numLogSegments) {
  //       activeBlockForSeg.assign(numLogSegments, UINT32_MAX);
  //       pagesInActive.assign(numLogSegments, 0);
  //   }

  //   // Per-run GC stats (kept static, like your original)
  //   static std::vector<uint64_t> gcSegmentMoves(numLogSegments, 0);
  //   static uint64_t lastGcLogStatsPrint = 0;

  //   // We'll work per sub-page (idx) to keep mapping updates correct.
  //   for (uint32_t idx = 0; idx < bitsetSize; idx++) {

  //       if (!bit.test(idx)) continue;              // Skip invalid sub-page

  //       uint64_t lpn = lpns.at(idx);               // per-page LPN
  //       uint32_t seg = classifyForLogOracle(lpn);  // classify (no increment)

  //       // Ensure segment index valid
  //       if (seg >= numLogSegments) seg = numLogSegments - 1;

  //       // Get or allocate an active block for this segment
  //       uint32_t chosenBlock = activeBlockForSeg[seg];
  //       Block* freeBlockPtr = nullptr;
  //       uint32_t blockToUse = chosenBlock;

  //       // If no active block, ask getLogSegmentBlock with an IO map containing this lane
  //       if (chosenBlock == UINT32_MAX) {
  //           Bitset laneMap(param.ioUnitInPage);
  //           laneMap.reset();
  //           laneMap.set(idx);
  //           uint32_t candidate = getLogSegmentBlock(seg, laneMap);
  //           // Validate candidate
  //           if (blocks.find(candidate) == blocks.end() ||
  //               !blockAllocationId.count(candidate) ||
  //               blockAllocationId[candidate] != seg) {
  //               // try to find a valid candidate in pool
  //               uint32_t alt = UINT32_MAX;
  //               if (seg < logSegmentBlocks.size()) {
  //                   for (uint32_t i = 0; i < logSegmentBlocks[seg].size(); ++i) {
  //                       uint32_t cand = logSegmentBlocks[seg][i];
  //                       if (blocks.find(cand) != blocks.end()) {
  //                           alt = cand;
  //                           break;
  //                       }
  //                   }
  //               }
  //               if (alt != UINT32_MAX) {
  //                   candidate = alt;
  //               } else {
  //                   // fallback to baseline free block selection
  //                   candidate = getLastFreeBlock(laneMap);
  //                   if (blocks.find(candidate) == blocks.end()) {
  //                       candidate = getFreeBlock(0);
  //                   }
  //               }
  //               // update pool so we don't repeatedly pick a missing id
  //               if (seg < logSegmentBlocks.size()) {
  //                   logSegmentBlocks[seg][ lastLogSegmentIndex[seg] ] = candidate;
  //                   blockAllocationId[candidate] = seg;
  //               }
  //           }
  //           activeBlockForSeg[seg] = candidate;
  //           pagesInActive[seg] = 0;
  //           blockToUse = candidate;
  //           freeBlockPtr = &blocks.at(candidate);
  //       } else {
  //           // We already have an active block
  //           if (blocks.find(blockToUse) == blocks.end()) {
  //               // active block gone — choose a replacement
  //               uint32_t replacement = UINT32_MAX;
  //               if (seg < logSegmentBlocks.size()) {
  //                   for (uint32_t i = 0; i < logSegmentBlocks[seg].size(); ++i) {
  //                       uint32_t cand = logSegmentBlocks[seg][i];
  //                       if (blocks.find(cand) != blocks.end()) { replacement = cand; break; }
  //                   }
  //               }
  //               if (replacement == UINT32_MAX) {
  //                   Bitset laneMap(param.ioUnitInPage);
  //                   laneMap.reset(); laneMap.set(idx);
  //                   replacement = getLastFreeBlock(laneMap);
  //                   if (blocks.find(replacement) == blocks.end()) replacement = getFreeBlock(0);
  //               }
  //               // update active block
  //               activeBlockForSeg[seg] = replacement;
  //               pagesInActive[seg] = 0;
  //               blockToUse = replacement;
  //           }
  //           freeBlockPtr = &blocks.at(blockToUse);
  //       }

  //       // If active block is full for this lane, allocate a new log segment block
  //       uint32_t nextPageIdx = freeBlockPtr->getNextWritePageIndex(idx);
  //       if (nextPageIdx >= param.pagesInBlock) {
  //           Bitset laneMap(param.ioUnitInPage);
  //           laneMap.reset(); laneMap.set(idx);
  //           uint32_t candidate = getLogSegmentBlock(seg, laneMap);

  //           // Validate candidate
  //           if (blocks.find(candidate) == blocks.end() ||
  //               !blockAllocationId.count(candidate) ||
  //               blockAllocationId[candidate] != seg) {
  //               // scan pool for valid candidate
  //               uint32_t alt = UINT32_MAX;
  //               if (seg < logSegmentBlocks.size()) {
  //                   for (uint32_t i = 0; i < logSegmentBlocks[seg].size(); ++i) {
  //                       uint32_t cand = logSegmentBlocks[seg][i];
  //                       if (blocks.find(cand) != blocks.end()) {
  //                           alt = cand; break;
  //                       }
  //                   }
  //               }
  //               if (alt != UINT32_MAX) candidate = alt;
  //               else {
  //                   candidate = getLastFreeBlock(laneMap);
  //                   if (blocks.find(candidate) == blocks.end()) candidate = getFreeBlock(0);
  //               }
  //               // update pool
  //               if (seg < logSegmentBlocks.size()) {
  //                   logSegmentBlocks[seg][ lastLogSegmentIndex[seg] ] = candidate;
  //                   blockAllocationId[candidate] = seg;
  //               }
  //           }
  //           activeBlockForSeg[seg] = candidate;
  //           pagesInActive[seg] = 0;
  //           blockToUse = candidate;
  //           freeBlockPtr = &blocks.at(blockToUse);
  //           nextPageIdx = freeBlockPtr->getNextWritePageIndex(idx);
  //       }

  //       // Final safety check: ensure freeBlockPtr is valid
  //       if (freeBlockPtr == nullptr) {
  //           // catastrophic fallback
  //           Bitset laneMap(param.ioUnitInPage);
  //           laneMap.reset(); laneMap.set(idx);
  //           uint32_t fb = getLastFreeBlock(laneMap);
  //           if (blocks.find(fb) == blocks.end()) fb = getFreeBlock(0);
  //           if (blocks.find(fb) == blocks.end()) panic("GC: no fallback free block available");
  //           blockToUse = fb;
  //           freeBlockPtr = &blocks.at(blockToUse);
  //           activeBlockForSeg[seg] = blockToUse;
  //           pagesInActive[seg] = 0;
  //           printf("[WARN] GC fallback used for seg %u, lpn %lu -> block %u\n", seg, lpn, blockToUse);
  //       }

  //       // Track GC migration statistics according to *actual* block's segment id
  //       uint32_t actualSeg = blockAllocationId.count(blockToUse) ? blockAllocationId[blockToUse] : seg;
  //       if (actualSeg >= numLogSegments) actualSeg = seg;
  //       gcSegmentMoves[actualSeg]++;

  //       // --- perform mapping update + write to freeBlockPtr ---
  //       uint32_t newPageIdx = freeBlockPtr->getNextWritePageIndex(idx);
  //       auto mappingList = table.find(lpn);
  //       if (mappingList == table.end()) panic("mapping missing in GC for lpn %lu", lpn);
  //       auto &mapping = mappingList->second.at(idx);

  //       mapping.first = blockToUse;
  //       mapping.second = newPageIdx;

  //       freeBlockPtr->write(newPageIdx, lpn, idx, beginAt);

  //       // Issue write request
  //       req.blockIndex = blockToUse;
  //       req.pageIndex = newPageIdx;
  //       if (bRandomTweak) { req.ioFlag.reset(); req.ioFlag.set(idx); }
  //       else { req.ioFlag.set(); }
  //       writeRequests.push_back(req);
  //       stat.validPageCopies++;
  //       pagesInActive[seg]++;
  //   } // end per-lane loop

  //   // Periodic GC stat print
  //   if (gcCounter > 0 && gcCounter % 100 == 0 &&
  //       (uint64_t)gcCounter != lastGcLogStatsPrint) {

  //       uint64_t gcTotal = 0;
  //       for (auto c : gcSegmentMoves) gcTotal += c;

  //       if (gcTotal > 0) {
  //           printf("[GC Log Oracle Stats] GC#%d: Total=%lu pages\n",
  //                  gcCounter, gcTotal);

  //           for (uint32_t s = 0; s < numLogSegments; s++) {
  //               printf("  Segment %u: %lu (%.2f%%)\n",
  //                      s, gcSegmentMoves[s],
  //                      100.0 * gcSegmentMoves[s] / gcTotal);
  //           }
  //       }
  //       lastGcLogStatsPrint = gcCounter;
  //   }
  // }
    // End of log-based oracle branch
else if (::enableRegionML) {

    uint32_t victimBlock = block->first;
    bool usedFallback = false;

    // If no segment info → fallback
    if (!blockAllocationId.count(victimBlock)) {
        usedFallback = true;
    }

    uint32_t seg = usedFallback ? 0 : blockAllocationId[victimBlock];

    // ----------------------------------
    // DROP cold data (segments 7–9)
    // ----------------------------------
    if (!usedFallback && seg >= 7) {
        for (uint32_t idx = 0; idx < bitsetSize; idx++) {
            if (bit.test(idx)) {
                block->second.invalidate(pageIndex, idx);
            }
        }
        continue;   // do NOT copy this page
    }

    // ----------------------------------
    // Copy hot/warm data to SAME segment
    // ----------------------------------
    if (!usedFallback) {
        blockToUse = getLogSegmentBlock(seg, bit);
        freeBlock = blocks.find(blockToUse);

        if (freeBlock == blocks.end() ||
            !blockAllocationId.count(blockToUse) ||
            blockAllocationId[blockToUse] != seg) {

            usedFallback = true;
        }
    }

    // ----------------------------------
    // Fallback
    // ----------------------------------
    if (usedFallback) {
        freeBlock = blocks.find(getLastFreeBlock(bit));
    }
}


else {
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

                // Notify RegionML of GC migration
                if (::enableRegionML) {
                    regionMLManager->notifyGCMigration(lpns.at(idx));
                }
                
                if (::enableMotivationTracker && motivationTracker && bPostWarmup) {
                    motivationTracker->observeValidPageMigration(lpns.at(idx));
                }

                if (::enableMigrationEfficiencyTracker && migrationEfficiencyTracker && bPostWarmup) {
                    migrationEfficiencyTracker->observeMigration(lpns.at(idx));
                }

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
      
      if (::enableHeterogeneityTracker && heterogeneityTracker && bPostWarmup) {
          heterogeneityTracker->observeVictimBlockSpan(currentVictimLpns);
      }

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
What happens if we strictly put a condition:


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
  // PHFTL: Increment read counter for feature extraction
  if (::enablePHFTL) {
    global_read_counter += req.ioFlag.count();
  }
  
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
static bool logSegmentsInitialized = false;

void PageMapping::writeInternal(Request &req, uint64_t &tick, bool sendToPAL) {
    // ====== Setup ======
    PAL::Request palRequest(req);
    if (sendToPAL && iclRequests % 1000000 == 0) {
        std::cout << " Completed " << iclRequests << "\n";
    }

    // ====== Enforce mutual exclusivity of modes ======
    if ((oracleRun && ::enableLogOracle) ||
        (oracleRun && ::enableRegionML) ||
        (oracleRun && ::enableRADP) ||
        (::enableLogOracle && ::enableRegionML) ||
        (::enableLogOracle && ::enableRADP) ||
        (::enableRegionML && ::enableRADP) ||
        (::enableHELIOS && (oracleRun || ::enableLogOracle || ::enableRegionML || ::enableRADP || ::enableMiDAS || ::enablePHFTL || useHistoryBasedPrediction)) ||
        (::enablePHFTL && (oracleRun || ::enableLogOracle || ::enableRegionML || ::enableRADP || useHistoryBasedPrediction))) {
        panic("Enable only ONE of: oracleRun, ::enableLogOracle, ::enableRegionML, ::enableRADP, ::enableHELIOS, useHistoryBasedPrediction, ::enablePHFTL.");
    }

    enum class Mode { Baseline, OracleTemp, LogOracle, ML, History, PHFTL, MiDAS, RADP, HELIOS };

    Mode mode = Mode::Baseline;

    if (sendToPAL) {
    if (::enableHELIOS)              mode = Mode::HELIOS; // ✅ HELIOS (checked first; self-contained)
    else if (::enablePHFTL)          mode = Mode::PHFTL;
    else if (::enableMiDAS)          mode = Mode::MiDAS;  // ✅ NEW: MiDAS mode
    else if (useHistoryBasedPrediction) mode = Mode::History;
    else if (::enableLogOracle)      mode = Mode::LogOracle;  // ✅ UPDATED: Use global knob
    else if (::enableRegionML)       mode = Mode::ML;
    else if (::enableRADP)           mode = Mode::RADP; // ✅ RADP Support
}


    // ====== Lazy init per mode ======
    if (sendToPAL) {
        switch (mode) {
            case Mode::OracleTemp:
                if (!oracleLoaded && !externalFileName.empty()) {
                    loadOracleForTrace();
                    populateOraclePools();
                    oracleLoaded = true;
                }
                break;

            case Mode::LogOracle:
                if (!oracleLoaded && !externalFileName.empty()) {
                    loadOracleForTrace();
                    oracleHotFreeBlocks.clear();
                    oracleWarmFreeBlocks.clear();
                    oracleColdFreeBlocks.clear();
                    blockAllocationId.clear();
                    populateLogSegments();
                    oracleLoaded = true;
                }
                break;

            case Mode::ML:
                if (!logSegmentsInitialized) {
                    blockAllocationId.clear();
                    populateLogSegments();     // reuse log segments for ML
                    logSegmentsInitialized = true;
                    printf("ML: 10 log segments initialized\n");
                }
                break;

            case Mode::History:
    if (!logSegmentsInitialized) {
        blockAllocationId.clear();
        populateLogSegments();   // reuse same 10 segments
        logSegmentsInitialized = true;
        printf("History-based: log segments initialized\n");
    }
    break;

            case Mode::MiDAS:
                if (!logSegmentsInitialized) {
                    blockAllocationId.clear();
                    // MiDAS starts with N groups. Default to 6 (1 HOT + 5 Cold)
                    populateLogSegments(); 
                    logSegmentsInitialized = true;
                    printf("MiDAS: %u log segments initialized\n", ::numLogSegments);
                }
                break;


            case Mode::RADP:
                if (!logSegmentsInitialized) {
                    blockAllocationId.clear();
                    populateLogSegments();
                    logSegmentsInitialized = true;
                    printf("RADP: %u log segments initialized\n", ::numLogSegments);
                }
                break;

            case Mode::HELIOS:
                if (!logSegmentsInitialized) {
                    blockAllocationId.clear();
                    populateLogSegments();   // reuse the K weighted log-segment pools
                    logSegmentsInitialized = true;
                    printf("HELIOS: %u log segments initialized\n", ::numLogSegments);
                }
                break;

            default: break;
        }
    }

    // ====== Common locals ======
    uint64_t curTick = tick;
    uint64_t lpn     = req.lpn;
    uint32_t mlSegment = 0;

    if (sendToPAL) {
        bPostWarmup = true;
    }

    if (::enableMotivationTracker && motivationTracker) {
        motivationTracker->performWrite(lpn);
    }

    if (::enableHeterogeneityTracker && heterogeneityTracker) {
        heterogeneityTracker->performWrite(lpn);
    }

    if (::enableMigrationEfficiencyTracker && migrationEfficiencyTracker) {
        migrationEfficiencyTracker->performWrite(lpn);
    }

    if (::enableRegionML && sendToPAL) {
        mlSegment = regionMLManager->predict(lpn, curTick);
        printf("[ML_PREDICT] %lu,%lu,%u\n", lpn, ::myIoCount, mlSegment);
    }
    if (::enableRADP && sendToPAL) {
        mlSegment = radpPredictor->PredictSegment(lpn);
        printf("[RADP_PREDICT] %lu,%lu,%u\n", lpn, ::myIoCount, mlSegment);
    }
    if (::enableHELIOS && sendToPAL) {
        // Single prediction per write (no per-write log spam); reused for both
        // placement and the accuracy check in the HELIOS update below.
        mlSegment = heliosManager->predictSegment(lpn);
    }

    /* Trial ML code commented out
    if (mode == Mode::ML && sendToPAL) {
        ...
    }
    */

    // ====== Oracle classification ======
    uint32_t temperature   = 1;
    uint32_t segmentNumber = 0;
    bool observedIncremented = false;

    if (sendToPAL) {
        if (mode == Mode::OracleTemp) {
            temperature = classifyLPNTemperature(lpn);
            observedWriteCount[lpn]++;
            observedIncremented = true;
        }
        else if (mode == Mode::LogOracle) {
            segmentNumber = classifyForLogOracle(lpn);
            observedWriteCount[lpn]++;
            observedIncremented = true;
        }
    }

    if (sendToPAL && !observedIncremented &&
        (mode == Mode::OracleTemp || mode == Mode::LogOracle)) {
        observedWriteCount[lpn]++;
    }

    // ====== PHFTL Prediction and Training ======
    bool phftl_is_short_living = false;
    if (sendToPAL && mode == Mode::PHFTL) {
        // 1. Extract features
        Bitset ioCheck = req.ioFlag;
        FeatureVector features = extractFeatures(lpn, req);
        
        // 2. Get or create metadata
        PageMetadata *meta = metadata_manager.getMetadata(lpn);
        
        // 3. Predict using GRU model
        float feature_array[7];
        features.toArray(feature_array);
        phftl_is_short_living = gru_model.predict(meta->hidden_state, feature_array);
        
        // 4. Calculate actual lifetime for training
        uint32_t actual_lifetime = calculateLifetime(lpn);
        if (actual_lifetime > 0) {
            // Determine actual label based on current threshold
            uint32_t current_threshold = threshold_adjuster->getCurrentThreshold();
            bool actual_label = (actual_lifetime < current_threshold);
            
            // Add training sample
            trainer->addSample(features, actual_label, meta->hidden_state);
            
            // Add lifetime sample for threshold adjustment
            threshold_adjuster->addLifetimeSample(actual_lifetime);
        }
        
        // 5. Update metadata
        meta->last_write_tick = global_write_counter;
        meta->is_short_living = phftl_is_short_living;
        
        // 6. Update chunk statistics
        metadata_manager.updateChunkStats(lpn, true, global_write_counter);
        
        // 7. Increment global counter (count actual sectors/units)
        uint32_t written_units = ioCheck.count();
        global_write_counter += written_units;
        threshold_adjuster->incrementPageCounter(); // This can stay as 1 per req or adjusted similarly
        
        // 8. Train model if window is complete
        if (trainer->shouldTrain()) {
            printf("\n[PHFTL] ═══════════════════════════════════════\n");
            printf("[PHFTL] Training triggered at write %lu\n", global_write_counter);
            trainer->trainModel();
            printf("[PHFTL] ═══════════════════════════════════════\n\n");
        }
        
        // 9. Adjust threshold if window is complete
        if (threshold_adjuster->isWindowComplete()) {
            threshold_adjuster->adjustThreshold();
        }
    }

    // ====== MiDAS Update ======
    if (sendToPAL && mode == Mode:: MiDAS) {
        midasManager->onUserWrite(lpn, curTick);
    }

    // ====== 1) Invalidate old mapping ======
    auto itBefore = table.find(lpn);
    bool hadExistingMapping = (itBefore != table.end());
    auto mappingList = itBefore;

    if (mappingList != table.end()) {
        for (uint32_t idx = 0; idx < bitsetSize; idx++) {
            if (req.ioFlag.test(idx) || !bRandomTweak) {
                auto &mapping = mappingList->second.at(idx);
                if (mapping.first < param.totalPhysicalBlocks) {
                    auto blockIt = blocks.find(mapping.first);
                    if (blockIt != blocks.end()) {
                        blockIt->second.invalidate(mapping.second, idx);
                    }
                }
            }
        }
    } else {
        auto ret = table.emplace(
            lpn,
            std::vector<std::pair<uint32_t,uint32_t>>(
                bitsetSize,
                {param.totalPhysicalBlocks, param.pagesInBlock}
            )
        );
        mappingList = ret.first;
    }

    // ====== 2) Block selection ======
    uint32_t blockToUse = param.totalPhysicalBlocks;
    std::unordered_map<uint32_t, Block>::iterator block;

    if (sendToPAL) {
        switch (mode) {
            case Mode::PHFTL:
                blockToUse = phftl_is_short_living ? 
                    getShortLivingBlock(req.ioFlag) : 
                    getLongLivingBlock(req.ioFlag);
                break;

            case Mode::OracleTemp:
                blockToUse = (temperature == 2) ? getOracleHotBlock(req.ioFlag)
                           : (temperature == 1) ? getOracleWarmBlock(req.ioFlag)
                                                 : getOracleColdBlock(req.ioFlag);
                break;

            case Mode::LogOracle:
                blockToUse = getLogSegmentBlock(segmentNumber, req.ioFlag);
                if (segmentNumber < 32) ftlStats.segmentWrites[segmentNumber]++; // ✅ Track
                break;

            case Mode::ML:
                blockToUse = getLogSegmentBlock(mlSegment, req.ioFlag);
                if (mlSegment < 32) ftlStats.segmentWrites[mlSegment]++; // ✅ Track
                break;
            case Mode::History: {
                uint32_t targetSegment = 4;
                if (::enableRegionML) {
                    targetSegment = regionMLManager->predict(req.lpn, curTick, true);
                }
                blockToUse = getLogSegmentBlock(targetSegment, req.ioFlag);
                if (targetSegment < 32) ftlStats.segmentWrites[targetSegment]++; // ✅ Track

                auto it = blocks.find(blockToUse);
                if (it == blocks.end()) {
                    blockToUse = getLastFreeBlock(req.ioFlag);
                }
                break;
            }

            case Mode::MiDAS: {
                uint32_t targetGroup = midasManager->getTargetGroup(lpn, curTick);
                // For now, mapping MiDAS groups to existing log segments or free blocks
                // If MiDAS is 'on user write', it determines if it goes to HOT or G1.
                // We'll use getLogSegmentBlock to actually get the physical block.
                blockToUse = getLogSegmentBlock(targetGroup, req.ioFlag);
                if (targetGroup < 32) ftlStats.segmentWrites[targetGroup]++; // ✅ Track
                break;
            }

            case Mode::RADP:
                blockToUse = getLogSegmentBlock(mlSegment, req.ioFlag);
                if (mlSegment < 32) ftlStats.segmentWrites[mlSegment]++;
                break;

            case Mode::HELIOS: {
                // mlSegment already holds the HELIOS lifetime prediction.
                // Death-time-cohesive sequential fill, unless ablated to the
                // RADP-style round-robin getter.
                blockToUse = ::enableHeliosDeathTime
                                 ? getHeliosSegmentBlock(mlSegment, req.ioFlag)
                                 : getLogSegmentBlock(mlSegment, req.ioFlag);
                if (mlSegment < 32) ftlStats.segmentWrites[mlSegment]++;
                break;
            }

            case Mode::Baseline:
                blockToUse = getLastFreeBlock(req.ioFlag);
                break;
        }

        if (blockToUse >= param.totalPhysicalBlocks ||
            blocks.find(blockToUse) == blocks.end()) {
            blockToUse = getLastFreeBlock(req.ioFlag);
        }

        block = blocks.find(blockToUse);
    } else {
        block = blocks.find(getLastFreeBlock(req.ioFlag));
    }

    if (block == blocks.end()) panic("No block available");

    // ====== 3) ML label (10 segments) ======
    // int label;
    // if (rs.invalidCount == 0)
    //     label = 9;                         // very cold
    // else
    //     label = std::min((int)(rs.invalidCount / 4), 9);
    // ====== 3) Create label (pre-write stats only) & update model ======

/* Trial ML labelling commented out
int label;
uint64_t lpnLastWrite = lpnLastWriteTick[lpn];
if (lpnLastWrite == 0) {
    label = 8;
} else {
    auto it = lpnLastWriteTick.find(lpn);
    uint64_t dt = (it == lpnLastWriteTick.end()) 
        ? UINT64_MAX 
        : (curTick - it->second);
    if (dt < 10000) { label = 0; } 
    else if (dt < 100000) { label = 1; } 
    else { label = 2; }
}
*/

    /* Trial ML update commented out
    if (mode == Mode::ML && sendToPAL) {
       ...
    }
    */

    // ====== RegionML Update ======
    if (::enableRegionML && sendToPAL) {
        regionMLManager->update(req.lpn, curTick, hadExistingMapping, (mode == Mode::History));
    }

    // ====== RADP Update ======
    if (::enableRADP && sendToPAL) {
        // Advance the write-only sequence counter. Δ (rewrite distance) must be
        // measured in host *write* events, not total I/O — ::myIoCount increments
        // on reads too (hil.cc), which would inflate Δ on read-heavy traces.
        ++radpWriteSeq;
        if (hadExistingMapping) {
            uint64_t dist = radpWriteSeq - radpLastWriteIdx[lpn];
            uint32_t label = radpPredictor->MapDistanceToSegment(dist);
            uint32_t region = static_cast<uint32_t>(lpn >> ::regionShiftBit);
            radpPredictor->UpdateRegion(region, label);
        }
        radpLastWriteIdx[lpn] = radpWriteSeq;
    }

    // ====== HELIOS Update ======
    if (::enableHELIOS && sendToPAL) {
        // Self-contained: advances write-only Δ counter, scores prediction
        // accuracy, and feeds the model. mlSegment is the placement segment.
        heliosManager->onHostWrite(lpn, hadExistingMapping, mlSegment);
    }


    // ====== 4) Perform writes ======
    uint64_t finishedAt = tick;

    for (uint32_t idx = 0; idx < bitsetSize; idx++) {
        if (req.ioFlag.test(idx) || !bRandomTweak) {
            uint32_t pageIndex = block->second.getNextWritePageIndex(idx);
            auto &mapping = mappingList->second.at(idx);

            // Correct mapping for this unit
            block->second.write(pageIndex, lpn, idx, tick);
            mapping.first  = block->first;
            mapping.second = pageIndex;

            // Configure PAL request for SINGLE unit write
            palRequest.blockIndex = block->first;
            palRequest.pageIndex  = pageIndex;
            
            // Set only the current bit for internal block tracking
            if (::enablePHFTL || !bRandomTweak) {
                palRequest.ioFlag.reset();
                palRequest.ioFlag.set(idx);
            }

            // In legacy mode, we used to write every unit inside the loop.
            // Corrected: We now consolidate this outside the loop to avoid N-fold PAL counts.

            finishedAt = MAX(finishedAt, tick);
        }
    }

    // Consolidated physical write (One PAL Program operation per Page)
    if (sendToPAL) {
        palRequest.ioFlag = req.ioFlag;
        pPAL->write(palRequest, tick);
        finishedAt = MAX(finishedAt, tick);
    }

    // ====== 5) Update ML stats post-write ======
    /* Trial ML update commented out
     if (mode == Mode::ML && sendToPAL) {
        rs.writeCount++;
        if (hadExistingMapping) rs.invalidCount++;
        rs.lastWriteTick = curTick;
        lpnLastWriteTick[lpn] = curTick;
    }
    */

    // ====== 6) CPU latency ======
    if (sendToPAL) {
        tick = finishedAt;
        tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::WRITE_INTERNAL);
    }

    // ====== 7) GC check ======
    static float gcThreshold = conf.readFloat(CONFIG_FTL, FTL_GC_THRESHOLD_RATIO);
    if (sendToPAL &&
        freeBlockRatio() < gcThreshold &&
        !gcInProgress &&
        movePagesToCache.empty()) {

        std::vector<uint32_t> victims;
        uint64_t beginAt = tick;
        
        // Use PHFTL GC policy if enabled, otherwise use default
        if (::enablePHFTL) {
            selectVictimBlockPHFTL(victims, beginAt);
        } else {
            selectVictimBlock(victims, beginAt);
        }
        
        doGarbageCollection(victims, beginAt);
        stat.gcCount++;
    }
}

// void PageMapping::writeInternal(Request &req, uint64_t &tick, bool sendToPAL) {
//     // ====== Setup ======
//     PAL::Request palRequest(req);
//     if (sendToPAL && iclRequests % 1000000 == 0) {
//         std::cout << " Completed " << iclRequests << "\n";
//     }

//     // Enforce mutual exclusivity of modes (compile-time or runtime)
//     if ((oracleRun && useLogBasedOracle) || (oracleRun && ML_regionbased) || (useLogBasedOracle && ML_regionbased)) {
//         panic("Enable only ONE of: oracleRun, useLogBasedOracle, ML_regionbased.");
//     }

//     enum class Mode { Baseline, OracleTemp, LogOracle, ML };
//     Mode mode = Mode::Baseline;
//     if (sendToPAL) {
//         if (useLogBasedOracle) mode = Mode::LogOracle;
//         else if (oracleRun)   mode = Mode::OracleTemp;
//         else if (ML_regionbased) mode = Mode::ML;
//     }

//     // ====== Lazy init (per mode) ======
//     if(sendToPAL)
//    // printf("Mode is running : %d\n", static_cast<int>(mode));

//    if (sendToPAL) {

//         switch (mode) {
//             case Mode::OracleTemp:
//     if (!oracleLoaded && !externalFileName.empty()) {
//         loadOracleForTrace();
//         populateOraclePools();
//         oracleLoaded = true;
//     }
//     break;

// case Mode::LogOracle:
//     if (!oracleLoaded && !externalFileName.empty()) {
//         loadOracleForTrace();
//         oracleHotFreeBlocks.clear();
//         oracleWarmFreeBlocks.clear();
//         oracleColdFreeBlocks.clear();
//         blockAllocationId.clear();
//         populateLogSegments();
//         oracleLoaded = true;
//     }
//     break;

// case Mode::ML:
//     if (!logSegmentsInitialized) {
//         blockAllocationId.clear();
//         populateLogSegments();
//         logSegmentsInitialized = true;
//         printf("ML: log segments initialized\n");
//     }
//     break;

//             default: break;
//         }
//     }

//     // ====== Common locals ======
//     uint64_t curTick = tick;
//     uint64_t lpn = req.lpn;

//     // ML region state
//     uint64_t region = (lpn >> ::regionShiftBit);
//     RegionStats &rs = regionStats[region];
//     RegionModel *rm = (perRegionModel ? &regionModel[region] : nullptr);

//     // ====== Labeling/Features (pre-write) for ML ======
//     //bool isHot = false;
//     uint32_t mlSegment = 0;  // [0..9]

//     double p_hot = 0.0;
//     double x1=0, x2=0, x3=0, x4=0, x5=0;
//     if (mode == Mode::ML && sendToPAL) {
//         // Initialize stats defensively
//         if (rs.mean_dt <= 0) rs.mean_dt = 1.0;
//         if (rs.var_dt  < 0)  rs.var_dt  = 0.1;

//         uint64_t delta_t = (rs.lastWriteTick == 0) ? UINT64_MAX : (curTick - rs.lastWriteTick);
//         // EWMA updates done *using previous values*; do not mutate yet if you want label purely pre-write
//         double alpha = 0.1;
//         if (rs.lastWriteTick != 0) {
//             double diff = (double)delta_t - rs.mean_dt;
//             double new_mean = alpha * (double)delta_t + (1 - alpha) * rs.mean_dt;
//             double new_var  = (1 - alpha) * (rs.var_dt + alpha * diff * diff);
//             // Use new_mean/new_var in features but assign after model update to avoid label leakage
//             x4 = 1.0 / (1.0 + new_mean);
//             x5 = log(1.0 + new_var);
//         } else {
//             x4 = 1.0 / (1.0 + rs.mean_dt);
//             x5 = log(1.0 + rs.var_dt);
//         }

//         x1 = 1.0 / ((double)delta_t + 1.0);
//         x2 = log(1.0 + (double)rs.writeCount);
//         x3 = log(1.0 + (double)rs.invalidCount);

//         // if (perRegionModel && rm) {
//         //     double z = rm->w0 + rm->w1*x1 + rm->w2*x2 + rm->w3*x3 + rm->w4*x4 + rm->w5*x5;
//         //     p_hot = 1.0 / (1.0 + exp(-z));
//         // } else {
//         //     p_hot = onlineLR.predict(x1, x2, x3);
//         // }
//         // isHot = (p_hot >= predictThreshold);
//         p_hot = (perRegionModel && rm)
//           ? 1.0 / (1.0 + exp(-(rm->w0 + rm->w1*x1 + rm->w2*x2 +
//                                rm->w3*x3 + rm->w4*x4 + rm->w5*x5)))
//           : onlineLR.predict(x1, x2, x3);

//          // Convert probability → 10 segments
//          //mlSegment = probToSegment(p_hot, 10);
//          double probs[10];
//          rm->predict(x, probs);

//          mlSegment = 0;
//          double best = probs[0];
//          for (int s = 1; s < 10; s++) {
//          if (probs[s] > best) {
//         best = probs[s];
//         mlSegment = s;
//        }
// }


//     }

//     // ====== Oracle classifications (pre-write) ======
//     uint32_t temperature = 1;    // 0=cold,1=warm,2=hot
//     uint32_t segmentNumber = 0;  // log-based segment id
//     bool observedIncremented = false;

//     if (sendToPAL) {
//         if (mode == Mode::OracleTemp) {
//             temperature = classifyLPNTemperature(lpn); // must read observedWriteCount BEFORE increment
//             // single increment for both oracle stats and future calls
//             observedWriteCount[lpn] = observedWriteCount[lpn] + 1;
//             observedIncremented = true;

//             // optional rolling stats
//             static uint64_t hotW=0, warmW=0, coldW=0, total=0;
//             if      (temperature == 2) hotW++;
//             else if (temperature == 1) warmW++;
//             else                       coldW++;
//             total++;
//             if ((total % 100000) == 0) {
//                 printf("[Oracle Stats] Total=%lu, Hot=%lu (%.1f%%), Warm=%lu (%.1f%%), Cold=%lu (%.1f%%)\n",
//                        total, hotW, 100.0*hotW/total, warmW, 100.0*warmW/total, coldW, 100.0*coldW/total);
//             }
//         } else if (mode == Mode::LogOracle) {
//             segmentNumber = classifyForLogOracle(lpn); // read-before-increment
//             observedWriteCount[lpn] = observedWriteCount[lpn] + 1;
//             observedIncremented = true;

//             // optional segment stats
//             static std::vector<uint64_t> segmentWrites;
//             static bool segInit = false;
//             if (!segInit) { segmentWrites.assign(numLogSegments, 0); segInit = true; }
//             static uint64_t totalLog=0;
//             if (segmentNumber < segmentWrites.size()) segmentWrites[segmentNumber]++;
//             totalLog++;
//             if ((totalLog % 100000) == 0) {
//                 printf("[Log Oracle Stats] Total=%lu writes\n", totalLog);
//                 for (uint32_t s=0; s < numLogSegments && s < segmentWrites.size(); ++s) {
//                     printf("  Segment %u: %lu (%.1f%%)\n", s, segmentWrites[s], 100.0*segmentWrites[s]/totalLog);
//                 }
//             }
//         }
//     }
//     // Safety: ensure we increment once even if mode changed mid-run (shouldn’t happen)
//     if (sendToPAL && !observedIncremented && (mode == Mode::OracleTemp || mode == Mode::LogOracle)) {
//         observedWriteCount[lpn] = observedWriteCount[lpn] + 1;
//     }

//     // ====== 1) Invalidate old mapping (no ML stat mutation yet) ======
//     auto itBefore = table.find(lpn);
//     bool hadExistingMapping = (itBefore != table.end());
//     auto mappingList = itBefore;
//     if (mappingList != table.end()) {
//         for (uint32_t idx = 0; idx < bitsetSize; idx++) {
//             ftlStats.pageMappingFoundForWrites++;
//             if (req.ioFlag.test(idx) || !bRandomTweak) {
//                 auto &mapping = mappingList->second.at(idx);
//                 if (mapping.first < param.totalPhysicalBlocks && mapping.second < param.pagesInBlock) {
//                     auto blockIt = blocks.find(mapping.first);
//                     if (blockIt != blocks.end()) {
//                         if (blockIt->second.isCached(mapping.second)) {
//                             overwrittenPages++;
//                             blockIt->second.test_decache(mapping.second);
//                         }
//                         blockIt->second.invalidate(mapping.second, idx);
//                     }
//                 }
//             }
//         }
//     } else {
//         auto ret = table.emplace(lpn, std::vector<std::pair<uint32_t,uint32_t>>(bitsetSize, {param.totalPhysicalBlocks, param.pagesInBlock}));
//         if (!ret.second) panic("Failed to insert new mapping");
//         mappingList = ret.first;
//     }

//     // ====== 2) Block selection (exclusive per mode) ======
//     std::unordered_map<uint32_t, Block>::iterator block;
//     uint32_t blockToUse = param.totalPhysicalBlocks;

//     if (sendToPAL) {
//         switch (mode) {
//             case Mode::OracleTemp:
//                 if      (temperature == 2) blockToUse = getOracleHotBlock(req.ioFlag);
//                 else if (temperature == 1) blockToUse = getOracleWarmBlock(req.ioFlag);
//                 else                       blockToUse = getOracleColdBlock(req.ioFlag);
//                 break;
//             case Mode::LogOracle:
//                 blockToUse = getLogSegmentBlock(segmentNumber, req.ioFlag);
//                 break;
//             case Mode::ML:
//                 // blockToUse = isHot ? getOracleHotBlock(req.ioFlag) : getOracleColdBlock(req.ioFlag);
//                  blockToUse = getLogSegmentBlock(mlSegment, req.ioFlag);
//                 break;
//             case Mode::Baseline:
//                 blockToUse = getLastFreeBlock(req.ioFlag);
//                 if (oracle_collection) {
//                     oracleHotPages[lpn]++;   // if collecting
//                     global_req_counter++;
//                     uint64_t req_id = global_req_counter;
//                     userWriteTimestamps[lpn].push_back(req_id);
//                 }
//                 break;
//         }

//         // Validate block
//         if (blockToUse >= param.totalPhysicalBlocks || blocks.find(blockToUse) == blocks.end()) {
//             printf("Allocator WARNING: invalid block %u -> fallback to baseline\n", blockToUse);
//             blockToUse = getLastFreeBlock(req.ioFlag);
//   } else if (blockAllocationId.count(blockToUse) &&
//            (mode == Mode::OracleTemp || mode == Mode::LogOracle)) {

//     uint32_t expectedValue =
//         (mode == Mode::LogOracle) ? segmentNumber : temperature;

//     if (blockAllocationId[blockToUse] != expectedValue) {
//         printf("Allocator WARNING: block %u has allocID %u, expected %u\n",
//                blockToUse, blockAllocationId[blockToUse], expectedValue);
//     }
// }

//         block = blocks.find(blockToUse);
//     } else {
//         block = blocks.find(getLastFreeBlock(req.ioFlag)); // warmup
//         blockToUse = (block != blocks.end() ? block->first : param.totalPhysicalBlocks);
//     }

//     if (block == blocks.end()) panic("No such block");

//     // ====== 3) Create label (pre-write stats only) & update model ======
//     //int label = 0;
//     // int label = std::min((int)(rs.invalidCount / 4), 9);

//     // if (rs.invalidCount >= 8) label = 1; // your chosen threshold
//     int label;
// if (rs.invalidCount == 0)
//     label = 9;                  // very cold
// else
//     label = std::min((int)(rs.invalidCount / 4), 9);


//     if (mode == Mode::ML && sendToPAL) {
//         if (perRegionModel && rm) {
//             //double y_pred = p_hot;
//             //double error = (double)label - y_pred;
//             rm->update(x, label);

//             // rm->w0 += rm->lr * error;
//             // rm->w1 += rm->lr * error * x1;
//             // rm->w2 += rm->lr * error * x2;
//             // rm->w3 += rm->lr * error * x3;
//             // rm->w4 += rm->lr * error * x4;
//             // rm->w5 += rm->lr * error * x5;
//         } else {
//             onlineLR.update(x1, x2, x3, label);
//         }
//     }

//     // ====== 4) Perform writes (now mutate region stats for future) ======
//     uint64_t beginAt;
//     uint64_t finishedAt = tick;
//     bool readBeforeWrite = (!bRandomTweak && !req.ioFlag.all());

//     for (uint32_t idx = 0; idx < bitsetSize; idx++) {
//         if (req.ioFlag.test(idx) || !bRandomTweak) {
//             uint32_t pageIndex = block->second.getNextWritePageIndex(idx);
//             auto &mapping = mappingList->second.at(idx);

//             beginAt = tick;
//             block->second.write(pageIndex, lpn, idx, beginAt);

//             // ML stats mutate AFTER label/update to avoid leakage
//             if (mode == Mode::ML && sendToPAL) {
//                 // finalize EWMA using latest delta
//                 uint64_t delta_t = (rs.lastWriteTick == 0) ? UINT64_MAX : (curTick - rs.lastWriteTick);
//                 double alpha = 0.1;
//                 if (rs.lastWriteTick != 0) {
//                     double diff = (double)delta_t - rs.mean_dt;
//                     rs.mean_dt = alpha * (double)delta_t + (1 - alpha) * rs.mean_dt;
//                     rs.var_dt  = (1 - alpha) * (rs.var_dt + alpha * diff * diff);
//                 }
//                 rs.lastWriteTick = curTick;
//                 rs.writeCount++;
//                 if (hadExistingMapping) rs.invalidCount++; // if you want invalids to reflect overwrites
//             }

//             if (readBeforeWrite && sendToPAL) {
//                 palRequest.blockIndex = mapping.first;
//                 palRequest.pageIndex  = mapping.second;
//                 palRequest.ioFlag     = req.ioFlag; palRequest.ioFlag.flip();
//                 pPAL->read(palRequest, beginAt);
//             }

//             // Update mapping
//             mapping.first = block->first;
//             mapping.second = pageIndex;

//             if (sendToPAL) {
//                 palRequest.blockIndex = block->first;
//                 palRequest.pageIndex  = pageIndex;
//                 if (bRandomTweak) { palRequest.ioFlag.reset(); palRequest.ioFlag.set(idx); }
//                 else { palRequest.ioFlag.set(); }
//                 pPAL->write(palRequest, beginAt);
//             }
//             finishedAt = MAX(finishedAt, beginAt);
//         }
//     }

//     // ====== 5) CPU latency ======
//     if (sendToPAL) {
//         tick = finishedAt;
//         tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::WRITE_INTERNAL);
//     }

//     // ====== 6) GC check ======
//     static float gcThreshold = conf.readFloat(CONFIG_FTL, FTL_GC_THRESHOLD_RATIO);
//     if (sendToPAL && (freeBlockRatio() < gcThreshold) && !gcInProgress && movePagesToCache.empty()) {
//         std::vector<uint32_t> list;
//         uint64_t beginAt2 = tick;
//         selectVictimBlock(list, beginAt2);
//         doGarbageCollection(list, beginAt2);
//         gcinformation.gcOverallTime = (beginAt2 - tick);
//         if (!cachedGC) gcInvocationBucket[gcCounter] = gcinformation;
//         stat.gcCount++;
//         stat.reclaimedBlocks += list.size();
//         ftlStats.FreeBlockRatioValue = freeBlockRatio();
//     }
// }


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
  // clean up allocation Id 
  if (blockAllocationId.count(req.blockIndex)){
    blockAllocationId.erase(req.blockIndex);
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

  printf("FINAL SEGMENT MAPPING DISTRIBUTION:\n");
  uint64_t totalSegmentWrites = 0;
  for (uint32_t s = 0; s < numLogSegments && s < 32; s++) {
      totalSegmentWrites += ftlStats.segmentWrites[s];
  }
  if (totalSegmentWrites > 0) {
      for (uint32_t s = 0; s < numLogSegments && s < 32; s++) {
          printf("  Segment %u: %lu writes (%.1f%%)\n", 
                 s, ftlStats.segmentWrites[s], 
                 100.0 * ftlStats.segmentWrites[s] / totalSegmentWrites);
      }
  }

  printf("\nFINAL GC VICTIM DISTRIBUTION (Which segments were GCed):\n");
  uint64_t totalVictimBlocks = 0;
  for (uint32_t s = 0; s < numLogSegments && s < 32; s++) {
      totalVictimBlocks += ftlStats.victimSegmentCounts[s];
  }
  if (totalVictimBlocks > 0) {
      for (uint32_t s = 0; s < numLogSegments && s < 32; s++) {
          if (ftlStats.victimSegmentCounts[s] > 0) {
              printf("  Segment %u: %lu blocks (%.1f%%)\n", 
                     s, ftlStats.victimSegmentCounts[s], 
                     100.0 * ftlStats.victimSegmentCounts[s] / totalVictimBlocks);
          }
      }
  }

  printf("\nFINAL GC MIGRATION DISTRIBUTION (Target segments for moves):\n");
  uint64_t totalGCMoves = 0;
  for (uint32_t s = 0; s < numLogSegments && s < 32; s++) {
      totalGCMoves += ftlStats.gcSegmentMoves[s];
  }
  if (totalGCMoves > 0) {
      for (uint32_t s = 0; s < numLogSegments && s < 32; s++) {
          if (ftlStats.gcSegmentMoves[s] > 0) {
              printf("  Target Segment %u: %lu moves (%.1f%%)\n", 
                     s, ftlStats.gcSegmentMoves[s], 
                     100.0 * ftlStats.gcSegmentMoves[s] / totalGCMoves);
          }
      }
  }

  printf("\nGC MIGRATION MATRIX (Source Seg -> Target Seg):\n");
  printf("Source   | ");
  for (uint32_t j = 0; j < numLogSegments && j < 12; j++) printf("T%02u    ", j);
  printf("\n---------|-");
  for (uint32_t j = 0; j < numLogSegments && j < 12; j++) printf("--------");
  printf("\n");

  for (uint32_t i = 0; i < numLogSegments && i < 32; i++) {
      bool hasMoves = false;
      for (uint32_t j = 0; j < numLogSegments && j < 32; j++) {
          if (ftlStats.migrationMatrix[i][j] > 0) { hasMoves = true; break; }
      }
      if (hasMoves) {
          printf("Seg %02u   | ", i);
          for (uint32_t j = 0; j < numLogSegments && j < 12; j++) {
              printf("%-7lu ", ftlStats.migrationMatrix[i][j]);
          }
          printf("\n");
      }
  }

  printf("---------------------------------------------------------------------"
         "-----------------------------------------------\n");

  if (::enableHELIOS && heliosManager) {
    dumpHeliosStats();
  }
}

// ---------------------------------------------------------------------------
// dumpHeliosStats — end-of-run report that answers the ICCD reviewer asks:
//   - segment prediction accuracy (R3, R4)
//   - per-segment occupancy / write volume (R2a)
//   - per-segment erase counts + wear imbalance (R2c)
//   - honest per-LPN metadata footprint (R4)
//   - RST hit / eviction rates (R4)
// ---------------------------------------------------------------------------
void PageMapping::dumpHeliosStats() {
  const uint32_t K = numLogSegments;

  printf("\n================================ HELIOS STATS "
         "================================\n");

  // ---- Prediction accuracy ------------------------------------------------
  const uint64_t scored = heliosManager->predScored();
  printf("[HELIOS] Prediction accuracy (placement segment vs realized lifetime):\n");
  if (scored > 0) {
    printf("  scored overwrites : %lu\n", scored);
    printf("  exact-segment     : %lu (%.2f%%)\n", heliosManager->predExact(),
           100.0 * heliosManager->predExact() / scored);
    printf("  within +/-1 seg   : %lu (%.2f%%)\n", heliosManager->predWithin1(),
           100.0 * heliosManager->predWithin1() / scored);
    printf("  mean abs seg error: %.3f\n", heliosManager->predMeanAbsErr());
  } else {
    printf("  (no overwrite pairs observed)\n");
  }

  // ---- RST behaviour ------------------------------------------------------
  const uint64_t hits = heliosManager->rstHits();
  const uint64_t misses = heliosManager->rstMisses();
  const uint64_t lookups = hits + misses;
  printf("[HELIOS] RST: size=%u  hits=%lu  misses=%lu  hitRate=%.2f%%  evictions=%lu\n",
         heliosManager->rstSize(), hits, misses,
         lookups ? 100.0 * hits / lookups : 0.0, heliosManager->rstEvictions());

  // ---- Per-segment occupancy + erase counts (single pass over blocks) -----
  std::vector<uint64_t> segBlocks(K, 0), segValid(K, 0), segErases(K, 0);
  uint64_t totalErases = 0, totalBlocks = 0;
  double sumErase = 0.0, sumEraseSq = 0.0;
  uint32_t minErase = 0xFFFFFFFFu, maxErase = 0;

  for (auto &it : blocks) {
    uint32_t seg = K - 1;
    auto ai = blockAllocationId.find(it.first);
    if (ai != blockAllocationId.end() && ai->second < K) seg = ai->second;

    const uint32_t ec = it.second.getEraseCount();
    segBlocks[seg]++;
    segValid[seg] += it.second.getValidPageCount();
    segErases[seg] += ec;

    totalErases += ec;
    totalBlocks++;
    sumErase += ec;
    sumEraseSq += static_cast<double>(ec) * ec;
    if (ec < minErase) minErase = ec;
    if (ec > maxErase) maxErase = ec;
  }

  printf("[HELIOS] Per-segment occupancy (0=hottest .. %u=coldest):\n", K - 1);
  printf("  seg | hostWrites |   gcInMoves |   blocks | validPages |  erases\n");
  uint64_t totWrites = 0;
  for (uint32_t s = 0; s < K && s < 32; s++) totWrites += ftlStats.segmentWrites[s];
  for (uint32_t s = 0; s < K && s < 32; s++) {
    printf("  %3u | %10lu | %11lu | %8lu | %10lu | %7lu\n", s,
           ftlStats.segmentWrites[s], ftlStats.gcSegmentMoves[s], segBlocks[s],
           segValid[s], segErases[s]);
  }
  if (totWrites > 0 && K > 0) {
    printf("  coldest-segment host-write share: %.2f%% (skew-collapse check)\n",
           100.0 * ftlStats.segmentWrites[K - 1] / totWrites);
  }

  // ---- Wear imbalance -----------------------------------------------------
  if (totalBlocks > 0) {
    const double mean = sumErase / totalBlocks;
    const double var = (sumEraseSq / totalBlocks) - (mean * mean);
    const double stdev = var > 0.0 ? std::sqrt(var) : 0.0;
    const double cov = mean > 0.0 ? stdev / mean : 0.0;
    printf("[HELIOS] Wear imbalance: erases min=%u max=%u mean=%.2f stdev=%.2f "
           "CoV=%.4f (max/min=%.2f)\n",
           minErase, maxErase, mean, stdev, cov,
           minErase > 0 ? static_cast<double>(maxErase) / minErase : 0.0);
  }

  // ---- Honest metadata footprint (R4) -------------------------------------
  const uint64_t wi = heliosManager->writeIdxEntries();
  const uint64_t gc = heliosManager->gcCountEntries();
  const uint64_t pm = heliosManager->predMapEntries();
  printf("[HELIOS] Metadata footprint (measured, live entries at end):\n");
  printf("  RST fixed budget         : %u entries (bounded, ~76KB @2048)\n",
         heliosManager->rstSize());
  printf("  per-LPN writeIdx map     : %lu entries (~%.2f MB @8B/entry)\n", wi,
         wi * 8.0 / (1024.0 * 1024.0));
  printf("  per-LPN gcCount map      : %lu entries (~%.2f MB @4B/entry)\n", gc,
         gc * 4.0 / (1024.0 * 1024.0));
  printf("  per-LPN predMap (measure): %lu entries (instrumentation only)\n", pm);

  printf("[HELIOS] Ablation knobs: deathTime=%d segAwareGC=%d gcLearn=%d\n",
         ::enableHeliosDeathTime ? 1 : 0, ::enableHeliosSegAwareGC ? 1 : 0,
         ::enableHeliosGCLearn ? 1 : 0);
  printf("=================================================================="
         "==============\n");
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

// ═══════════════════════════════════════════════════════════
// PHFTL Helper Functions
// ═══════════════════════════════════════════════════════════

FeatureVector PageMapping::extractFeatures(uint64_t lpn, const Request &req) {
  FeatureVector features;
  
  // 1. Previous lifetime (normalized with log)
  PageMetadata *meta = metadata_manager.getMetadata(lpn);
  if (meta->last_write_tick > 0) {
    features.prev_lifetime = global_write_counter - meta->last_write_tick;
  } else {
    features.prev_lifetime = 0;  // First write
  }
  features.prev_lifetime = std::log1p(features.prev_lifetime);
  
  // 2. I/O length (number of pages in request)
  // Copy to non-const Bitset to call count() which is non-const
  Bitset ioCheck = req.ioFlag;
  features.io_len = ioCheck.count();
  
  // 3. Sequential access detection
  static uint64_t last_lpn = 0;
  features.is_seq = (lpn == last_lpn + 1) ? 1.0f : 0.0f;
  last_lpn = lpn;
  
  // 4. Chunk-level statistics
  ChunkStats *chunk = metadata_manager.getChunkStats(lpn);
  features.chunk_write = std::log1p(chunk->write_count);
  features.chunk_read = std::log1p(chunk->read_count);
  
  // 5. Global read/write ratio
  if (global_write_counter > 0) {
    features.rw_ratio = (float)global_read_counter / global_write_counter;
  } else {
    features.rw_ratio = 0.0f;
  }
  
  // 6. Bias term (always 1.0)
  features.bias = 1.0f;
  
  return features;
}

uint32_t PageMapping::calculateLifetime(uint64_t lpn) {
  PageMetadata *meta = metadata_manager.getMetadata(lpn);
  if (meta->last_write_tick == 0) {
    return 0;  // First write
  }
  return global_write_counter - meta->last_write_tick;
}

uint32_t PageMapping::getShortLivingBlock(Bitset &) {
  if (short_living_blocks.empty()) {
    panic("PHFTL: No short-living blocks available");
  }
  
  // Round-robin allocation
  static uint32_t index = 0;
  index = (index + 1) % short_living_blocks.size();
  uint32_t block_id = short_living_blocks[index];
  
  // Check if block is full
  auto it = blocks.find(block_id);
  if (it != blocks.end() && 
      it->second.getNextWritePageIndex() >= param.pagesInBlock) {
    // Block is full, get a new one
    block_id = getFreeBlock(index);
    short_living_blocks[index] = block_id;
    short_living_block_ids.insert(block_id); // Track this as short-living
    bReclaimMore = true;
  }
  
  return block_id;
}

uint32_t PageMapping::getLongLivingBlock(Bitset &) {
  if (long_living_blocks.empty()) {
    panic("PHFTL: No long-living blocks available");
  }
  
  // Round-robin allocation
  static uint32_t index = 0;
  index = (index + 1) % long_living_blocks.size();
  uint32_t block_id = long_living_blocks[index];
  
  // Check if block is full
  auto it = blocks.find(block_id);
  if (it != blocks.end() && 
      it->second.getNextWritePageIndex() >= param.pagesInBlock) {
    // Block is full, get a new one
    uint32_t offset = short_living_blocks.size();
    block_id = getFreeBlock(index + offset);
    long_living_blocks[index] = block_id;
    // Ensure this ID is NOT in the short-living set (in case of ID reuse)
    short_living_block_ids.erase(block_id);
    bReclaimMore = true;
  }
  
  return block_id;
}

void PageMapping::selectVictimBlockPHFTL(std::vector<uint32_t> &list, uint64_t &tick) {
  list.clear();
  std::vector<std::pair<uint32_t, float>> scores;
  
  // Calculate scores for all full blocks
  for (auto &entry : blocks) {
    uint32_t block_id = entry.first;
    Block &block = entry.second;
    
    // Only consider full blocks
    if (block.getNextWritePageIndex() < param.pagesInBlock) {
      continue;
    }
    
    // Check if block is in short-living pool (using the persistent set)
    bool is_short_living = (short_living_block_ids.find(block_id) != short_living_block_ids.end());
    
    float score = calculateGCScore(block_id, is_short_living, tick);
    scores.push_back({block_id, score});
  }
  
  // Sort by score (descending - higher score = better victim)
  std::sort(scores.begin(), scores.end(),
            [](const std::pair<uint32_t, float> &a, const std::pair<uint32_t, float> &b) { return a.second > b.second; });
  
  // Select top N victims
  uint32_t n_victims = conf.readUint(CONFIG_FTL, FTL_GC_RECLAIM_BLOCK);
  n_victims = std::min((size_t)n_victims, scores.size());
  
  for (uint32_t i = 0; i < n_victims; i++) {
    list.push_back(scores[i].first);
    // Remove if it was in the short living set to keep set size reasonable
    short_living_block_ids.erase(scores[i].first);
  }
  
  tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::SELECT_VICTIM_BLOCK);
}

float PageMapping::calculateGCScore(uint32_t block_id, bool is_short_living, uint64_t tick) {
  auto it = blocks.find(block_id);
  if (it == blocks.end()) {
    return 0.0f;
  }
  
  Block &block = it->second;
  // CRITICAL: Normalize against total UNITS (sectors) per block
  uint32_t total_units = param.pagesInBlock * param.ioUnitInPage;
  float V = (float)block.getValidPageCountRaw() / total_units;
  float I = 1.0f - V;
  
  if (!is_short_living) {
    // Standard greedy for long-living blocks
    return I;
  }
  
  // Adjusted Greedy for short-living blocks
  float T = (float)threshold_adjuster->getCurrentThreshold();
  
  // Calculate elapsed time (approximate C using global_write_counter difference if possible)
  // For now, use time-based C but scale it to match page-order of magnitude
  // Assume avg write latency is ~100us = 100,000,000 ps.
  uint64_t C_ticks = tick - block.getLastAccessedTime();
  if (C_ticks == 0) C_ticks = 1;
  
  // Scale C_ticks to "virtual page units" for compatibility with T
  // This is a rough heuristic: C = C_ticks / (avg_page_latency_ticks)
  float C = (float)C_ticks / 10000000.0f; 
  if (C < 1.0f) C = 1.0f;
  
  // Adjusted Greedy formula: score = I / (1 + V * T/C)
  float discount = 1.0f + V * (T / C);
  return I / discount;
}

// ═══════════════════════════════════════════════════════════
// End of PHFTL Helper Functions
// ═══════════════════════════════════════════════════════════


}  // namespace FTL

} // namespace SimpleSSD
