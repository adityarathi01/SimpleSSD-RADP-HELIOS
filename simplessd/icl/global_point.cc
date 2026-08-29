#include "icl/global_point.hh"
SimpleSSD::ICL::AbstractCache* globalCache = nullptr;
int block_index= -1;
long test_read=0;
long totalFtlReads=0;
long undoCaching=0;
long overwrittenPages=0;
long all_cached_pages=0;
long erase_counter=0;
long eraser=0;
uint32_t liner=0;
std::vector<SimpleSSD::ICL::Line> evictLines;
int tempo=0;
int input_trace=0;
std::vector<SimpleSSD::ICL::Line> linesToRemove;
std::vector<uint32_t>erased_block_id;
std::vector<uint64_t>movePagesToCache;
std::vector<uint64_t>movePagesToBlock;
 uint64_t  myIoCount=0;
 bool terminator=false;
 bool logical_check=false;
 int lpnUpdate=0;
 int gcCounter=0;
 uint64_t ioQueueDepth=0;
 long submittedIOs=0;
 bool evictLinesCalled=false;
 bool switchToEvictions=false;
 int FreePageInErasedBlock=0;
 int glocalEvictor=0;
 long dirtyStatusCounter=0;// this is for checking how many entries have been made dirty
 uint32_t currentBlockId=0;
 bool getin=false;
 bool getin2=true;
 uint64_t iclCount=0;
 bool putPagesInCache=false;
 uint64_t totalPagesMovedFromBlockToCache=0;
 uint64_t totalPagesMovedFromBlockToBlock=0;
 uint64_t totalPagesVictimToFresh=0;
 uint64_t totalDirtyStatusUpdate=0;
 bool cachedGC=false;
  uint64_t totalEvictions=0;
 uint64_t totalDirtyEvictions=0;
 std::unordered_map<uint64_t, uint32_t> gcTimmingBucket; 
 std::unordered_map<uint32_t, uint32_t> pageMoveBucket;
 std::unordered_map<uint64_t, uint32_t> frequencyBucket; 
std::unordered_map<uint64_t, uint32_t> ReadBusyBucket; 
std::unordered_map<uint64_t, uint32_t> WriteBusyBucket; 
std::unordered_map<uint64_t, uint64_t> PageReuseBucket;
std:: unordered_map<uint64_t, uint64_t> LbaAccessFrequency;
std::unordered_map<uint64_t, uint32_t> HotnessMeter; 
std::unordered_map<uint64_t, GCLatencyInfo> gcInvocationBucket;
std::unordered_map<uint64_t, palInfo> eraseMapBucket;
std::unordered_map<uint64_t, uint32_t> ReadMap; 
std::unordered_map<uint64_t, uint32_t> WriteMap; 
std::string externalFileName; ///home/waqar/SimpleSSD-Standalone/BucketStatsForCacheAccess/
uint64_t totalTimesEvictionCalled=0;
std:: string outputPath="/home/waqar/MLCache/optimalOracle/";   // /home/waqar/MLCache/optimalbuckForCacheWork optimalOracle // this was the old library optimalbuckForCacheWorkNew
uint64_t TotalCleanEvicitons1=0;
uint64_t TotalCleanEvicitons2=0;
bool pageisPresentInSSD=false; ///home/waqar/MLCache/hotColdWritesOnlyWithDistance2/ /home/waqar/MLCache/hotColdWritesOnlyWithDistance2/ c /home/waqar/MLCache/lastUpdateDistanceMap/
uint64_t timeDiff=8;
uint64_t startingTick=0;
std::chrono::high_resolution_clock::time_point startTime = std::chrono::high_resolution_clock::now();
int victimSelectionPolicy=0;
uint64_t ghostCacheSize=16777216;//4194304
uint64_t ghostEvictCacheSize=0;
uint64_t movePageFromGhostToCacheReads=0;
uint64_t movePageFromGhostToCacheWrites=0;
bool eraserIO=false;
SSDInfo ssdparameters;
uint32_t ssdInternals[4];
bool multiVictimBlock=false;;
bool SameChipmultiVictimBlock=false;
std::unordered_map<uint64_t, uint64_t> globalLBaReuseMap; ;
bool blockToBlockMovement = true;;
std:: unordered_map<uint32_t,victimBlockInfo> victimBlockSequence;;
std::unordered_map<uint64_t, uint32_t> lbaEvictionFrequency;
std::unordered_map<uint64_t, bool> pageEvictionIndicator;
bool doEvictionByGC=false;// this will help us to keep the track of which lpa has been evicted from the cache bacuae of GC
uint64_t SimlationIORequests = 20000000;
uint64_t CurrentCachedPages=0;
uint64_t nlogicalpagesinSSD=0;
uint64_t totalReadTime =0;
uint64_t totalWriteTime =0;
bool moveSelectedPagesToCache = false;
bool useGhostCache = false;
uint64_t FtlReadLatency = 0;
uint64_t FtlWriteLatency = 0;
uint64_t DramReadLatency = 0;
uint64_t DramWriteLatency = 0;
bool gcInProgress =false;
uint64_t gcCalldedWithGCInProgress=0;
GCLatencyInfo gcinformation;
uint64_t universalTimeVarible=0;
uint64_t hilLatencies[2]={0,0};
uint64_t CachedGcCompleted=0;
uint64_t pageWrittenToRam=0;
SelectedGCInfo selectGCInformation;
std::unordered_map<uint64_t, SelectedGCInfo> gcSelectedPageMap;;
uint64_t maxpageMovedInGC=0;
victimBlockSelector BlockVictim;
std::unordered_map<uint64_t, victimBlockSelector> victimBlockMap;;
uint64_t  readLastBusyValue = 0;
uint64_t  writeLastBusyValue = 0;
uint32_t myBusyArray[3] = { 0 };
uint64_t entriesProcessed[4] = {0}; // entreis processed 0 in none, 1 entreis processed at cache
uint64_t lastGCTick = 0;
uint64_t ftlCount = 0;
std::vector<uint64_t> CachedValidLPN;
uint32_t victimBlockNumber = 0;
std::unordered_map<uint32_t,uint32_t> reuseBlockMap;
std::unordered_map<uint64_t,ValueVectorPair> CacheAccessMap;
bool CacheWarmUP = false;
 //std::unordered_map<uint32_t, uint32_t> localityMap;
 std::unordered_map<uint32_t, std::pair<uint32_t, uint32_t>> localityMap;
 uint64_t localityCounter = 0;
 uint64_t tracePortionIndex = 0;
 uint32_t ioInLocality = 0;
 bool cacheBypassing = true;;
 uint64_t cacheWaySize =0;
 std:: set <uint64_t> uniqueAddress;
 std::unordered_map<uint64_t,ValueVectorPair> optimalMap;
 bool optimalReplacementPolicyUSed =false;
 std::unordered_map<uint64_t, iofeatures> iofeatureMap;
 bool iflabeling = false;;
 std:: string inputPath ="/home/waqar/MLCache/UniqueAddressOptimalMapSetWise/"; // for bypassing
 std::queue<iofeatures> labeledRequestQueue;
 uint64_t queueSize = 500;
std::unordered_map<uint64_t, std::vector<optimalAccess>> labelSeq;//const SimpleSSD::ICL::EVICT_POLICY globalPolicy = (SimpleSSD::ICL::EVICT_POLICY)conf.readInt(CONFIG_FTL, FTL::FTL_GC_EVICT_POLICY);mv 
uint64_t mlModelUsed = 1;
uint32_t inputfeatureSize = 6;
uint32_t optimalLabel = 0;
bool useLogBasedOracle = false;
bool useHotColdSaperation = false;
bool oracle_collection = false;
bool oracleRun = false;
bool ML_regionbased = false;             // knob for oraclerun
bool perRegionModel = false;      // both must be true if want to run per region model
std::string oracleInputDir = "/home/aditya/WaqarsCopy/lpn_reqid_traces";
uint32_t oracleHotThreshold = 2;
std::unordered_map<uint64_t, uint32_t> oracleHotPages;
std::unordered_map<uint64_t, bool> oracleIsHot;
bool oracleLoaded = false;
bool useHistoryBasedPrediction = false;
bool enablePHFTL = false;
bool enableRegionML = false;  // 
bool enableMiDAS = false;    // ✅ NEW: MiDAS global knob
bool enableLogOracle = false;  // ✅ NEW: Global knob for Log-based Oracle
bool enableRADP = false;       // ✅ RADP: Region-Aware Destination Prediction
bool enableRADPGCAware = false; // ✅ RADP: use GC logic
bool enableRADPERST = false;    // ✅ RADP: use evicted summary table
bool enableRADPInfiniteRST = false;     // ✅ RADP: no size limit on RST
bool enableRADPGlobalConsensus = false;

bool enableHELIOS = false;      // ✅ HELIOS: death-time placement + segment-aware GC (self-contained; owns its own RADP engine)
// HELIOS ablation sub-knobs (only meaningful when enableHELIOS). Default ON so
// enabling HELIOS runs the full method; flip individually for ablation studies.
bool enableHeliosDeathTime = true;   // sequential death-time-cohesive block fill (vs RADP round-robin)
bool enableHeliosSegAwareGC = true;  // segment-aware cost-benefit GC (vs global greedy)
bool enableHeliosGCLearn = true;     // passive GC-derived coldness reinforcement

bool enableMotivationTracker = false;
bool enableHeterogeneityTracker = false;
bool enableMigrationEfficiencyTracker = true;

 // ✅ RADP: use workload-level defaults
uint32_t numLogSegments = 12;
int regionShiftBit = 7; // Default to 256 LPN (1 << 8)region size
std:: set <uint64_t> UniqueWrittenRequests;
std::unordered_map<uint64_t, iofeatures> PageWriteDatasetMap; 
bool useOptimalhotCold = false;
int policyUsedForHotCold = 0;  //0 for greedy, 1 for Static hotcold saperation 2 machine learning static hot cold 3 our approach, 4 optimal
//std::unordered_map<uint64_t, optimalAccess> labelSeq;
///home/waqar/MLCache/cacheBypasstest.tx
std::unordered_map<uint64_t, uint32_t> updateDistanceMap; 
std::map<uint64_t, uint32_t> lastWriteSeqNumberMap;; 
uint64_t iclRequests = 0;
uint64_t acceddCountValueEvictedLine = 0;;
bool globalBypassFlag = false;
long long reuseDistanceClassification = 1024;
bool updateEviction = true; // if it is true then we are using we are using accessBasedEviction
std::unordered_map<uint64_t, ReuseFeatureSet> addressDistanceMapForReuse;
uint32_t evictionPolicyNumber = 5;
std::unordered_map<uint64_t,ValueVectorPair> optimalMapForUniqueAccess;
std:: string UniqueAddressinputPath = "/home/waqar/MLCache/optForBypassingAllReadAndWrites/"; ///home/waqar/MLCache/UniqueAddressOptimalMapSetWise/ /home/waqar/MLCache/UniqueAddressBucketNew/
  std::unordered_map<uint64_t,ValueVectorPair> inputOptimalMapForUniqueAddress;
  bool optimalBypassing = false;
  uint32_t RTQDenominator = 2;
  uint32_t historyLenght =2;
  std::unordered_map<uint64_t,accessInfo> ApplicationLevelAccessMap;
bool isTraining = false;
int historyAccessCount = 0;
