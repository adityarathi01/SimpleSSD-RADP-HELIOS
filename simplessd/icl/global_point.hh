#ifndef GLOBAL_CACHE_H
#define GLOBAL_CACHE_H

#include <cstdint>
#include <chrono>
#include <unordered_map>
#include "icl/generic_cache.hh"
#include<set>
#include <chrono>
#include <unordered_map>


struct palInfo
{
    uint32_t channelNum;
    uint32_t ChipNum;
    uint32_t DieNum;
    uint32_t PlaneNum;
    uint32_t BlockNum;
    uint32_t ftlBlockIndex;

};
struct SSDInfo
{
    uint32_t channels;
    uint32_t Chips;
    uint32_t Dies;
    uint32_t Planes;
    

};
extern SimpleSSD::ICL::AbstractCache* globalCache;
struct victimBlockInfo{
  uint32_t validPages;
  uint32_t BlockId;
  uint32_t cachedPages;
  victimBlockInfo() : validPages(0),BlockId(0),cachedPages(0){}
};
struct GCLatencyInfo{
  uint64_t nandRead;
  uint64_t nandWrite;
  uint64_t addmappingTime;
  uint64_t dirtyUpdateTime;
  uint64_t dramWriteTime;
  uint64_t gcEraseTime;
  uint64_t gcOverallTime;

    GCLatencyInfo() : nandRead(0), nandWrite(0), addmappingTime(0), dirtyUpdateTime(0), dramWriteTime(0),gcEraseTime(0),gcOverallTime(0) {}

};
struct SelectedGCInfo{
  uint64_t pageMoved;;
  float avgAccessCount;
  float avgEvictionCount;
  uint64_t sumAccessCount;
  uint64_t sumEvictionCount;


    SelectedGCInfo() : pageMoved(0), avgAccessCount(0), avgEvictionCount(0), sumAccessCount(0), sumEvictionCount(0) {}

};
struct victimBlockSelector{
  uint64_t hashmapblockId;;
  uint64_t hashmapMigration;
  uint64_t linearblockId;;
  uint64_t linearMigration;
  uint32_t victimBlockSlected;

    victimBlockSelector() : hashmapblockId(0), hashmapMigration(0), linearblockId(0), linearMigration(0), victimBlockSlected(0) {}

};

struct ValueVectorPair {
    size_t size; // This will hold the size of the vector
    std::vector<long long> elements; // This is the vector to hold elements
};
struct iofeatures
{
  uint32_t frequency;
  double recency;
  double periodValue;
  long long distance;
  uint32_t label;
  uint32_t accessCount;
  uint64_t lpa;
  uint32_t AccessSize;
  bool flagReadWrite;
 long long lastDistance;
   uint64_t lastAccess;
  iofeatures() : frequency(0),recency(0),periodValue(0),distance(0),label(0),accessCount(0),lpa(0),AccessSize(0),flagReadWrite(false),lastDistance(0),lastAccess(0){}
};
struct optimalAccess
{
  uint64_t lpn;
  uint64_t distance;
  uint64_t accessCount;
  float accuracy;
  optimalAccess() : lpn(0),distance(0),accessCount(0),accuracy(0){}
};
struct accessInfo
{
  
  uint64_t accessSize;
  uint64_t accessCount;
  uint64_t firstTimeSize;
  accessInfo() : accessSize(0),accessCount(0){}
};
 struct ReuseFeatureSet {
    long long reuseDistance;  // Reuse distance
    uint64_t frequency;      // Frequency of the address
    uint64_t recency;        // Recency value
    float period;  
    uint64_t size;   
    uint64_t accessCount;    
    uint64_t CurrentRequest; 
    uint64_t CurrentICL; 
    bool ReadWriteFlag; 
    bool label; 
    uint32_t bucket;    // Period value
    // Add other features as needed
     ReuseFeatureSet()
        : reuseDistance(0), frequency(0), recency(0), period(0.0f), 
          size(0), accessCount(0), CurrentRequest(0), CurrentICL(0),
          ReadWriteFlag(false), label(false),bucket(0) {}
};
extern std:: unordered_map<uint32_t,victimBlockInfo> victimBlockSequence;
extern std::unordered_map<uint64_t, ReuseFeatureSet> addressDistanceMapForReuse;
//extern SimpleSSD::ICL::ICL *globalICL;
extern bool multiVictimBlock;
extern bool SameChipmultiVictimBlock;
extern uint32_t ssdInternals[4];
extern bool eraserIO;
extern int block_index;
extern long test_read;
extern long totalFtlReads;
extern long undoCaching;
extern long overwrittenPages;
extern long all_cached_pages;
extern long erase_counter;
extern long eraser;
extern uint32_t liner;
extern int tempo;
extern int input_trace;
extern std::vector<SimpleSSD::ICL::Line> evictLines;
extern std::vector<SimpleSSD::ICL::Line> linesToRemove;
extern std::vector<uint32_t>erased_block_id;
extern std::vector<uint64_t>movePagesToCache;
extern std::vector<uint64_t>movePagesToBlock;
extern uint64_t  myIoCount;
extern bool terminator;
extern bool logical_check;
extern int lpnUpdate;
extern int gcCounter;
extern long submittedIOs;
extern uint64_t ioQueueDepth;
extern long dirtyStatusCounter;
extern bool evictLinesCalled;
extern int FreePageInErasedBlock;;
extern bool switchToEvictions;
extern int glocalEvictor;
extern uint32_t currentBlockId;// this is for containing the Id of the block containig the evicted entries.
extern bool getin;
extern bool getin2;
extern uint64_t iclCount;
extern bool putPagesInCache;
extern uint64_t totalPagesMovedFromBlockToCache;
extern uint64_t totalPagesMovedFromBlockToBlock;
extern uint64_t totalPagesVictimToFresh;
extern uint64_t totalEvictions;
extern uint64_t totalDirtyEvictions;
extern uint64_t totalDirtyStatusUpdate;
extern bool cachedGC;
extern uint64_t timeDiff;
extern std::unordered_map<uint64_t, uint32_t> gcTimmingBucket; 
extern std::unordered_map<uint64_t, uint64_t> globalLBaReuseMap; 
extern std::unordered_map<uint64_t, uint32_t> ReadMap; 
extern std::unordered_map<uint64_t, uint32_t> WriteMap; 
extern std::unordered_map<uint64_t, palInfo> eraseMapBucket; 
extern std::unordered_map<uint64_t, uint32_t> frequencyBucket; 
extern std::unordered_map<uint32_t, uint32_t> pageMoveBucket;;  // Declare globally
extern std::unordered_map<uint64_t, uint32_t> ReadBusyBucket; 
extern std::unordered_map<uint64_t, uint32_t> WriteBusyBucket; 
extern std::unordered_map<uint64_t, uint64_t> PageReuseBucket; 
extern std::unordered_map<uint64_t, uint32_t> HotnessMeter; 
extern std:: unordered_map<uint64_t, uint64_t> LbaAccessFrequency;
extern std::unordered_map<uint64_t, GCLatencyInfo> gcInvocationBucket;
extern std::unordered_map<uint64_t, uint32_t> lbaEvictionFrequency;
extern std::unordered_map<uint64_t, bool> pageEvictionIndicator;// this will indicate if the page is evictedby Gc or by host
extern std::chrono::high_resolution_clock::time_point startTime;
extern uint64_t startingTick;
extern uint64_t ghostCacheSize;
extern uint64_t ghostEvictCacheSize;
extern std::string externalFileName;
extern std:: string outputPath;
extern std:: string inputPath;
extern uint64_t totalTimesEvictionCalled;
extern uint64_t TotalCleanEvicitons1,TotalCleanEvicitons2;
extern bool pageisPresentInSSD;
extern int victimSelectionPolicy;
extern uint64_t movePageFromGhostToCacheReads;
extern uint64_t movePageFromGhostToCacheWrites;
extern bool blockToBlockMovement;
extern bool doEvictionByGC;
extern uint64_t SimlationIORequests;
extern uint64_t CurrentCachedPages;
extern uint64_t nlogicalpagesinSSD;
extern uint64_t totalReadTime;
extern uint64_t totalWriteTime;
extern bool moveSelectedPagesToCache;
extern bool useGhostCache;
extern uint64_t FtlReadLatency;
extern uint64_t FtlWriteLatency;
extern uint64_t DramReadLatency;;
extern uint64_t DramWriteLatency;
extern bool gcInProgress;
extern uint64_t gcCalldedWithGCInProgress;
extern GCLatencyInfo gcinformation;
extern uint64_t universalTimeVarible;
extern uint64_t hilLatencies[2];
extern uint64_t CachedGcCompleted;
extern uint64_t pageWrittenToRam;
extern SelectedGCInfo selectGCInformation;
extern std::unordered_map<uint64_t, SelectedGCInfo> gcSelectedPageMap;;
extern uint64_t maxpageMovedInGC;


extern victimBlockSelector BlockVictim;
extern  std::unordered_map<uint64_t, victimBlockSelector> victimBlockMap;;
extern uint64_t readLastBusyValue;
extern uint64_t  writeLastBusyValue;
extern uint32_t myBusyArray[3];
extern uint64_t lastGCTick;
extern uint64_t ftlCount;
  extern std::vector<uint64_t> CachedValidLPN;
  extern uint64_t entriesProcessed[4];
  extern uint32_t victimBlockNumber;
  extern std::unordered_map<uint32_t,uint32_t> reuseBlockMap;
  extern std::unordered_map<uint64_t,ValueVectorPair> CacheAccessMap;
  extern std::unordered_map<uint64_t,ValueVectorPair> optimalMapForUniqueAccess;
  extern bool CacheWarmUP;
  //extern std::unordered_map<uint32_t,uint32_t> localityMap;
  extern std::unordered_map<uint32_t, std::pair<uint32_t, uint32_t>> localityMap;
  extern uint64_t localityCounter;
  extern uint64_t tracePortionIndex;
  extern uint32_t ioInLocality;
  extern bool cacheBypassing;
  extern uint64_t cacheWaySize;
  extern std:: set<uint64_t> uniqueAddress;
  extern std::unordered_map<uint64_t,ValueVectorPair> optimalMap;
  extern bool optimalReplacementPolicyUSed ;
  extern std::unordered_map<uint64_t, iofeatures> iofeatureMap; 
  extern bool iflabeling;
  extern std::queue<iofeatures> labeledRequestQueue;
  extern uint64_t queueSize;
  extern std::unordered_map<uint64_t, std::vector<optimalAccess>> labelSeq;
  extern uint64_t mlModelUsed;
  extern uint32_t inputfeatureSize;
  extern uint32_t optimalLabel;
  extern bool useHotColdSaperation;
// Oracle mode globals (declared)
  extern bool useLogBasedOracle;
  extern bool oracle_collection;
  extern bool oracleRun;
  extern bool ML_regionbased;
  extern bool perRegionModel;
  extern bool useHistoryBasedPrediction;
  extern bool enableRegionML;
  extern std::string oracleInputDir;
  extern uint32_t oracleHotThreshold;
 extern std::unordered_map<uint64_t, uint32_t> oracleWriteCount;   // total writes per LPN
 extern std::unordered_map<uint64_t, uint32_t> observedWriteCount; // runtime observed writes

  extern bool oracleLoaded;
  
extern bool enablePHFTL;
extern bool enableRegionML;
extern bool enableMotivationTracker;
extern bool enableHeterogeneityTracker;
extern bool enableMigrationEfficiencyTracker;
extern bool enableMiDAS;    // ✅ NEW: MiDAS global knob
extern bool enableLogOracle;  // ✅ NEW: Global knob for Log-based Oracle
extern bool enableRADP;        // ✅ RADP global knob
extern bool enableRADPGCAware; // ✅ RADP: use GC logic
extern bool enableRADPERST;    // ✅ RADP: use evicted summary table
extern bool enableRADPInfiniteRST;      // ✅ RADP: no size limit on RST
extern bool enableRADPGlobalConsensus;  // ✅ RADP: use workload-level defaults
extern bool enableHELIOS;       // ✅ HELIOS global knob (self-contained; death-time placement + segment-aware GC)
extern bool enableHeliosDeathTime;   // HELIOS ablation: sequential death-time fill
extern bool enableHeliosSegAwareGC;  // HELIOS ablation: segment-aware cost-benefit GC
extern bool enableHeliosGCLearn;     // HELIOS ablation: passive GC coldness learning
extern uint32_t numLogSegments; // ✅ NEW: Global knob for number of segments

extern bool enableMotivationTracker; // Motivation tracking knob


  extern std:: set <uint64_t> UniqueWrittenRequests;
    extern std::unordered_map<uint64_t, iofeatures> PageWriteDatasetMap; 
    extern bool useOptimalhotCold;
    extern int policyUsedForHotCold; // 0 for greedy, 1 for Static hotcold saperation 2 machine learning static hot cold 3 our approach, 4 optimal
extern std::unordered_map<uint64_t, uint32_t> updateDistanceMap; 
extern std::map<uint64_t, uint32_t> lastWriteSeqNumberMap;; 
extern uint64_t iclRequests;
extern uint64_t acceddCountValueEvictedLine;;
extern bool globalBypassFlag;
extern long long reuseDistanceClassification;
//extern std::unordered_map<uint64_t, optimalAccess> labelSeq;
//extern const SimpleSSD::FTL::EVICT_POLICY globalPolicy;
extern bool updateEviction;
extern bool readBypassFlag;
extern uint32_t evictionPolicyNumber;
extern std:: string UniqueAddressinputPath;
extern std::unordered_map<uint64_t,ValueVectorPair> inputOptimalMapForUniqueAddress;
extern bool optimalBypassing;
extern uint32_t RTQDenominator;
extern uint32_t historyLenght;
extern std::unordered_map<uint64_t,accessInfo> ApplicationLevelAccessMap;
extern bool isTraining;
extern int historyAccessCount ;
extern int regionShiftBit;

#endif // GLOBAL_CACHE_H

