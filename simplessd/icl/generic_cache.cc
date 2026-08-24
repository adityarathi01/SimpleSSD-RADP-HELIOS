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

//#include "/home/waqar/MLCache/ESL/SimpleSSD-Standalone-BACKUP/simplessd/icl/decisionTree.cc"
#include "icl/generic_cache.hh"
#include "ftl/config.hh"
#include "icl/config.hh"
#include "icl/global_point.hh"
#include <algorithm>
#include <cstddef>
#include <limits>
#include <iostream>
#include "util/algorithm.hh"
#include "generic_cache.hh"
#include "icl/icl.hh"
#include <fstream>
#include <iostream>
#include <unordered_set>
namespace SimpleSSD {

namespace ICL {

GenericCache::GenericCache(ConfigReader &c, FTL::FTL *f, DRAM::AbstractDRAM *d)
    : AbstractCache(c, f, d),
      superPageSize(f->getInfo()->pageSize),
      parallelIO(f->getInfo()->pageCountToMaxPerf),
      lineCountInSuperPage(f->getInfo()->ioUnitInPage),
      lineCountInMaxIO(parallelIO * lineCountInSuperPage),
      waySize(conf.readUint(CONFIG_ICL, ICL_WAY_SIZE)),
      prefetchIOCount(conf.readUint(CONFIG_ICL, ICL_PREFETCH_COUNT)),
      prefetchIORatio(conf.readFloat(CONFIG_ICL, ICL_PREFETCH_RATIO)),
      useReadCaching(conf.readBoolean(CONFIG_ICL, ICL_USE_READ_CACHE)),
      useWriteCaching(conf.readBoolean(CONFIG_ICL, ICL_USE_WRITE_CACHE)),
      useReadPrefetch(conf.readBoolean(CONFIG_ICL, ICL_USE_READ_PREFETCH)),
      gen(rd()),
      dist(std::uniform_int_distribution<uint32_t>(0, waySize - 1)) {
  uint64_t cacheSize = conf.readUint(CONFIG_ICL, ICL_CACHE_SIZE);
  

  lineSize = superPageSize / lineCountInSuperPage;
  lastWriteToFTLTick =0;
   ghostWaySize= MAX(ghostCacheSize/lineSize, 1);
   if(victimSelectionPolicy==4 && useGhostCache)
   {
          cacheSize= cacheSize-ghostCacheSize;// cache size is ghost minus cached

   }
   //cacheSize=67108864;
   //int GenericCache::RegionStats::totalLiveRegions = 0;

  if (lineSize != superPageSize) {
    bSuperPage = true;;
  }

  if (!conf.readBoolean(CONFIG_FTL, FTL::FTL_USE_RANDOM_IO_TWEAK)) {
    lineSize = superPageSize;
    lineCountInSuperPage = 1;
    lineCountInMaxIO = parallelIO;
  }

  if (!useReadCaching && !useWriteCaching) {
    return;
  }
  // Fully-associated?
  if (waySize == 0) {  // this is fully assoicative cache..
    setSize = 1;
    waySize = MAX(cacheSize / lineSize, 1);
  }
  else {  // this is for maintaining the assoicaitvity.
    setSize = MAX(cacheSize / lineSize / waySize, 1);
  }
  // printf("linesize: %u cachesize: %lu WaySize: %u SetSize
  cacheWaySize = waySize;
  // %u\n",lineSize,cacheSize, waySize,setSize);
  printf("Set size %u | Way size %u | Line size %u | Capacity %lu MB | Lines "
         "Superpage %u\n",
         setSize, waySize, lineSize, (uint64_t)(((setSize * waySize * lineSize)/1024)/1024),
         lineCountInSuperPage);
  printf("Set size %u | GhostWays %u | Line size %u | GhostCacheSize %lu MB | Lines "
         "Superpage %u\n",
         setSize, ghostWaySize, lineSize, (uint64_t)(((setSize * ghostWaySize * lineSize )/1024)/1024),
         lineCountInSuperPage);
  debugprint(LOG_ICL_GENERIC_CACHE,
             "CREATE  | line count in super page %u | line count in max I/O %u",
             lineCountInSuperPage, lineCountInMaxIO);
printf("Associativity %lu_Way\n",cacheWaySize);
switch (evictionPolicyNumber) {
  case 1:
  printf("Modified Policy: Optimal\n");

      break;
  case 2:
  printf("Modified Policy: 000\n");
      break;
  case 3:
  printf("Modified Policy: RTQ%u\n",RTQDenominator);
      break;
  case 4:
  printf("Modified Policy: LRUWSR\n");
      break;
  case 5:
      printf("Modified Policy: CFLRU\n");    
                  break;
  case 6:
      printf("Modified Policy: LeastWrite\n");
          break;
        case 7:
        printf("Modified Policy: LeastAccess\n");    
          break;
          case 8:
        printf("Modified Policy: LeadRead\n"); 
        break;   
        case 9:
        printf("Modified Policy: FreqREc\n");    
          break;
  default:
      std::cerr << "Error: Invalid eviction policy number!\n";
      break;
}

//*****************************************************************************************
// DecisionTree<> dt;
// RandomForest<> rf;
// LinearSVM<> sv;
//trainModel("/home/waqar/MLCache/dummy_dataset.csv",dt);


//score();
// createAddressBasedClusters("/home/waqar/MLCache/SimpleSSD-Standalone/address_access_count.csv");
// std::exit(0);
//   size_t class0Count = 0;
// size_t class1Count = 0;
// CountLeafClasses(dt, class0Count, class1Count);

// std::cout << "Number of leaf nodes classified as Class 0: " << class0Count << std::endl;
// std::cout << "Number of leaf nodes classified as Class 1: " << class1Count << std::endl;
//*********************************************************************************************** */

//std::ifstream file("/home/waqar/MLCache/dummy_test_dataset.csv"); dummy_dataset.csv
/*std::ifstream file("/home/waqar/MLCache/dummy_dataset.csv");
    if (!file.is_open()) {
        std::cerr << "Failed to open the dataset file!" << std::endl;
        //return 1;
    }

    std::string line;
    bool isHeader = true;
    uint32_t correctPredictions =0;
    uint32_t totalRequessPrecitions =0;
    while (std::getline(file, line)) {
        if (isHeader) {
            isHeader = false;
            continue; // Skip header
        }

        std::stringstream ss(line);
        std::string token;
        std::vector<double> features;
        double feature;
        double label = 0;

        int col = 0;
        while (std::getline(ss, token, ',')) {
            feature = std::stod(token);
            if (col > 0 && col < 6) {
                features.push_back(feature); // First 3 columns are featuresf
            } else {
                label = feature; // Last column is label
            }
            col++;
        }

        // Convert features vector to array
        double inputFeatures[5];
        for (size_t i = 0; i < 5; ++i) {
            inputFeatures[i] = features[i];
            std::cout << "[ " <<inputFeatures[i] << " ,";
        }

        // Predict
        totalRequessPrecitions++;
        size_t prediction = predict(dt, inputFeatures, 5);
        if (prediction == static_cast<size_t>(label)) {
          correctPredictions++;
      }
        // Print prediction vs actual label
        std::cout << "] --> " << prediction << " ActualLabel "<< label<<"\n";
    }
    std::cout<<"Total "<< totalRequessPrecitions<< " CorrectPRed "<<correctPredictions <<" Accuracy "<< (float) correctPredictions/totalRequessPrecitions<<"\n";*/
//#######################################################################################################
  cacheData.resize(setSize);
  ghostCacheData.resize(setSize);
 // std::exit(0);
for (uint32_t i = 0; i < setSize; i++) {
    cacheData[i] = new Line[waySize]();  //intilization of cache data
  }
/*std::mt19937_64 rng(42);  // Initialize random seed
    std::uniform_int_distribution<uint64_t> dist64(0, UINT64_MAX);
    std::uniform_int_distribution<uint32_t> dist32(0, UINT32_MAX);
    std::uniform_int_distribution<int> distBool(0, 1); // For generating true/false randomly
    CacheWarmUP = true;
for (uint32_t i = 0; i < setSize; i++) {
    for (uint32_t j = 0; j < waySize; j++) {
      cacheData[i][j].tag = dist64(rng);
            cacheData[i][j].lastAccessed = dist64(rng);
            cacheData[i][j].insertedAt = dist64(rng);
            cacheData[i][j].dirty = distBool(rng); // Assigning random boolean value
            cacheData[i][j].valid = true;
           // cacheData[i][j].bId = dist32(rng);
            //cacheData[i][j].accessCount = dist64(rng);
           // cacheData[i][j].loadedFromBlock = distBool(rng);
    }
  }
  CacheWarmUP = false;*/
  printf("Denominator of RTQ %u\n",RTQDenominator);
  evictData.resize(lineCountInSuperPage);
  ghostEvictData.resize(lineCountInSuperPage);
  if(updateEviction)
  {
      printf("USING LRUWSR in this code i have created evictionwindow\n");
  }
  else
  {
    printf("LRUEvictions\n");
  }
printf("Value of parallelIO: %u\n",parallelIO);
printf("ReuseDistance: %lld\n",reuseDistanceClassification);
lruQueues.resize(setSize);
setMaps.resize(setSize);
  for (uint32_t i = 0; i < lineCountInSuperPage; i++) {
    evictData[i] = (Line **)calloc(parallelIO, sizeof(Line *));

  }

    {
        for (uint32_t i = 0; i < setSize; i++) {
    ghostCacheData[i] = new Line[ghostWaySize]();  //intilization of cache data
      }
      for (uint32_t i = 0; i < lineCountInSuperPage; i++) {
    ghostEvictData[i] = (Line **)calloc(parallelIO, sizeof(Line *));
    
       }

    }
  prefetchTrigger = std::numeric_limits<uint64_t>::max();
//regionResetflag = false;
  evictMode = (EVICT_MODE)conf.readInt(CONFIG_ICL, ICL_EVICT_GRANULARITY);
  prefetchMode =
      (PREFETCH_MODE)conf.readInt(CONFIG_ICL, ICL_PREFETCH_GRANULARITY);

  // Set evict policy functional
  policy = (EVICT_POLICY)conf.readInt(CONFIG_ICL, ICL_EVICT_POLICY);
  //printf("Policy used: ")
 policyAtGc = POLICY_LFU;
  switch (policy) {
    case POLICY_RANDOM:
      evictFunction = [this](uint32_t, uint64_t &) -> uint32_t {
        return dist(gen);
      };
      compareFunction = [this](Line *a, Line *b) -> Line * {
        if (a && b) {
          return dist(gen) > waySize / 2 ? a : b;
        }
        else if (a || b) {
          return a ? a : b;
        }
        else {
          return nullptr;
        }
      };
      printf("CacheEvictionPolicy: Random\n");
      break;
    case POLICY_FIFO:
      evictFunction = [this](uint32_t setIdx, uint64_t &tick) -> uint32_t {
        uint32_t wayIdx = 0;
        uint64_t min = std::numeric_limits<uint64_t>::max();

        for (uint32_t i = 0; i < waySize; i++) {
          tick += getCacheLatency() * 8;
          // pDRAM->read(MAKE_META_ADDR(setIdx, i, offsetof(Line, insertedAt)),
          // 8, tick);

          if (cacheData[setIdx][i].insertedAt < min) {
            min = cacheData[setIdx][i].insertedAt;
            wayIdx = i;
          }
        }

        return wayIdx;
      };
      compareFunction = [](Line *a, Line *b) -> Line * {

        if (a && b) {
          if (a->insertedAt < b->insertedAt) {
            return a;
          }
          else {
            return b;
          }
        }
        else if (a || b) {
          return a ? a : b;
        }
        else {
          return nullptr;
        }
      };
      printf("CacheEvictionPolicy: FIFO\n");

      break;
    case POLICY_LEAST_RECENTLY_USED:
      evictFunction = [this](uint32_t setIdx, uint64_t &tick) -> uint32_t {
        uint32_t wayIdx = 0;
        uint64_t min = std::numeric_limits<uint64_t>::max();

        for (uint32_t i = 0; i < waySize; i++) {  // check through all the
          tick += getCacheLatency() * 8;
          // pDRAM->read(MAKE_META_ADDR(setIdx, i, offsetof(Line,
          // lastAccessed)), 8, tick);

          if (cacheData[setIdx][i].lastAccessed < min) {
            min = cacheData[setIdx][i].lastAccessed;
            wayIdx = i;
          }
        }

        return wayIdx;  // return the cache line which has least recenctly used
                        // timestamp.
      };
      compareFunction = [](Line *a, Line *b) -> Line * {
        if (a && b) {
          if (a->lastAccessed < b->lastAccessed) {
            return a;
          }
          else {
            return b;
          }
        }
        else if (a || b) {
          return a ? a : b;
        }
        else {
          return nullptr;
        }
      };
         printf("CacheEvictionPolicy: LRU\n");

      break;
      case POLICY_LRU_CLEAN:
       evictFunction = [this](uint32_t setIdx, uint64_t &tick) -> uint32_t {
        uint32_t wayIdx = 0; // Index of the line to be evicted
    //uint64_t minAccessCount = std::numeric_limits<uint64_t>::max(); // Smallest access count

    // Vector of all cache line indices sorted by LRU
    std::vector<uint32_t> sortedLRUIndices;

    // Collect and sort all cache lines by LRU (most LRU first)
    for (uint32_t i = 0; i < waySize; i++) {
        tick += getCacheLatency() * 8; // Increment tick for latency cost
        sortedLRUIndices.push_back(i); // Add all indices
    }

    // Sort indices by LRU (ascending `lastAccessed` means most LRU first)
    std::sort(sortedLRUIndices.begin(), sortedLRUIndices.end(), [&](uint32_t a, uint32_t b) {
        return cacheData[setIdx][a].lastAccessed < cacheData[setIdx][b].lastAccessed;
    });

    // Take the 100 most LRU elements
    std::vector<uint32_t> lruCandidates(sortedLRUIndices.begin(), 
                                        sortedLRUIndices.begin() + std::min(waySize/2, static_cast<uint32_t>(sortedLRUIndices.size())));

    // Track if we find a line with the least access count
    bool foundLeastAccess = false;

    // From these candidates, find the line with the least access count
    for (uint32_t candidate : lruCandidates) {
      if(!cacheData[setIdx][candidate].dirty)
      {
           wayIdx = candidate;
           caching.cleanpagesEvicted++;
           foundLeastAccess = true;
           break;
      }
        // if (cacheData[setIdx][candidate].accessCount < minAccessCount) {
        //     minAccessCount = cacheData[setIdx][candidate].accessCount;
        //     wayIdx = candidate; // Update the eviction index
        //     foundLeastAccess = true; // Mark that we found a line with a smaller access count
        // }
    }

    // If no line with smaller access count is found, select the most LRU element
    if (!foundLeastAccess) {
        wayIdx = lruCandidates[0]; // First element is the most LRU
    }

    return wayIdx; // Return the selected index for eviction
    };
     compareFunction = [](Line *a, Line *b) -> Line * {
    if (a && b) {
        if (a->dirty == false && b->dirty == false) {
            // Both are clean, prioritize based on LRU
            return a->lastAccessed < b->lastAccessed ? a : b;
        } else if (a->dirty == false) {
            // Only 'a' is clean
            return a;
        } else if (b->dirty == false) {
            // Only 'b' is clean
            return b;
        } else {
            // Both are dirty, prioritize based on LRU
            return a->lastAccessed < b->lastAccessed ? a : b;
        }
    } else if (a || b) {
        return a ? a : b;
    } else {
        return nullptr;
    }
};
         printf("CacheEvictionPolicy: Clean_LRU\n");

      break;
      case POLICY_LFU:
          evictFunction = [this](uint32_t setIdx, uint64_t &tick) -> uint32_t {
              uint32_t wayIdx = 0;
              uint64_t minAccessCount = std::numeric_limits<uint64_t>::max();
              uint64_t minLastAccessTime = std::numeric_limits<uint64_t>::max();

              for (uint32_t i = 0; i < waySize; i++) {
                  tick += getCacheLatency() * 8;

                  if (cacheData[setIdx][i].accessCount < minAccessCount) {
                      // Found a line with a lower access count, prioritize it
                      minAccessCount = cacheData[setIdx][i].accessCount;
                      minLastAccessTime = cacheData[setIdx][i].lastAccessed;
                      wayIdx = i;
                  } else if (cacheData[setIdx][i].accessCount == minAccessCount &&
                            cacheData[setIdx][i].lastAccessed < minLastAccessTime) {
                      // Found a line with the same access count but less recently accessed, prioritize it
                      minLastAccessTime = cacheData[setIdx][i].lastAccessed;
                      wayIdx = i;
                  }
              }

              return wayIdx;
          };

              compareFunction = [](Line *a, Line *b) -> Line * {
                    
                  if (a && b) {
                    //std::cout << "a: " << a->tag <<"  b: "<<b->tag<<"\t";
                      if (a->accessCount < b->accessCount) {
                          // If a has a higher access count
                          return a;
                      } else if (b->accessCount < a->accessCount) {
                          // If b has a higher access count
                          return b;
                      } else {
                          // If both have the same access count, compare based on lastAccessTime (LRU tie-breaking)
                          if (a->lastAccessed < b->lastAccessed) {
                              return a;
                          } else {
                              return b;
                          }
                      }
                      
                  } else if (a || b) {
                      return a ? a : b;
                  } else {
                      return nullptr;
                  }
              };

                      printf("CacheEvictionPolicy: LFU\n");
                    break;
    case POLICY_OPTIMAL:
 evictFunction = [this](uint32_t setIdx, uint64_t &tick) -> uint32_t {
    uint32_t wayIdx = 0;
   // uint64_t farthestAccess = 0;

    // Step 1: Update the optimalMap to remove future accesses less than the current processing request
    for (auto &entry : optimalMap) {
        auto &accessSequences = entry.second.elements;
        
        // Remove accesses that are less than the current processing request
         accessSequences.erase(
        std::remove_if(accessSequences.begin(), accessSequences.end(),
                       [](uint64_t access) {  
                           return access < iclRequests;  // Access iclRequests directly in the lambda
                       }),
        accessSequences.end());
        entry.second.size = accessSequences.size();
        // If there's only one future access left, return the element (evict directly)
        if (accessSequences.size() == 1) {
            return wayIdx;  // Return the index of the evicted pagecode 
        }
          if (accessSequences.size() < 1) {
            // Return the index of the evicted page
            optimalMap.erase(entry.first);
        }
    }

    // Step 2: Find the page with the farthest future access (the one with the largest next future access)
    uint64_t maxAccess = 0;
    uint64_t lpn =0;
    for (uint32_t i = 0; i < waySize; i++) {
        // Get the current cache line's LPA (logical page address)
        auto currentLPA = cacheData[setIdx][i].tag;
          tick += getCacheLatency() * 8;
        // Check if this page is in the optimalMap
        if (optimalMap.find(currentLPA) != optimalMap.end()) {
            auto &valuePair = optimalMap[currentLPA];

            // If there are future accesses, pick the largest (the one that will be accessed farthest in the future)
            if (!valuePair.elements.empty()) {
                uint64_t nextAccess = valuePair.elements.front(); // Get the next access for this page

                if (nextAccess > maxAccess) {
                    maxAccess = nextAccess;
                    wayIdx = i;  // Update the wayIdx to the cache line with the farthest access
                    lpn = currentLPA;
                }
            }
        }
    }
         auto &valuePair = optimalMap[lpn];
         valuePair.elements.erase(valuePair.elements.begin());
          valuePair.size = valuePair.elements.size();

    // Step 3: Return the index of the evicted page (the one with the farthest future access)
    return wayIdx;
};
compareFunction = [](Line *a, Line *b) -> Line * {
    if (!a && !b) return nullptr;

    if (!a) return b;
    if (!b) return a;

    uint64_t farthestAccessA = 0;
    uint64_t farthestAccessB = 0;
    uint64_t currentSequence = iclCount;  // Assuming iclCount (globalSequenceNumber) is updated with each request.

    // Step 1: Remove accesses that are less than or equal to the current processing request (iclRequests).
    if (optimalMap.find(a->tag) != optimalMap.end()) {
        auto &valuePairA = optimalMap[a->tag];

        // Remove accesses that have already been processed (less than or equal to the currentSequence)
        valuePairA.elements.erase(
            std::remove_if(valuePairA.elements.begin(), valuePairA.elements.end(),
                           [currentSequence](uint64_t access) {
                               return access < currentSequence;
                           }),
            valuePairA.elements.end());

        valuePairA.size = valuePairA.elements.size(); // Update the size

        if (valuePairA.size == 1) return a; // Dead entry (if there's only one future access left, return this line)
        if (!valuePairA.elements.empty()) {
            farthestAccessA = valuePairA.elements.front(); // Get the farthest future access
        }
    }

    if (optimalMap.find(b->tag) != optimalMap.end()) {
        auto &valuePairB = optimalMap[b->tag];

        // Remove accesses that have already been processed (less than or equal to the currentSequence)
        valuePairB.elements.erase(
            std::remove_if(valuePairB.elements.begin(), valuePairB.elements.end(),
                           [currentSequence](uint64_t access) {
                               return access < currentSequence;
                           }),
            valuePairB.elements.end());

        valuePairB.size = valuePairB.elements.size(); // Update the size

        if (valuePairB.size == 1) return b; // Dead entry (if there's only one future access left, return this line)
        if (!valuePairB.elements.empty()) {
            farthestAccessB = valuePairB.elements.front(); // Get the farthest future access
        }
    }

    // Step 2: Compare the farthest future accesses to decide which line to evict.
   if (farthestAccessA > farthestAccessB) {
    if (optimalMap.find(a->tag) != optimalMap.end()) { // Check if tag exists
        auto &valuePair = optimalMap[a->tag];
        if (!valuePair.elements.empty()) { // Ensure the vector is not empty
        //std::cout <<"Deleted Value " <<valuePair.elements.begin()<<std::endl;
        auto it = valuePair.elements.begin();
        std::cout << " A Value at elements.begin(): "<<b->tag<<" " << *it << std::endl;
            valuePair.elements.erase(valuePair.elements.begin());
            valuePair.size = valuePair.elements.size();
        }
    }
    return a;
} else {
    if (optimalMap.find(b->tag) != optimalMap.end()) { // Check if tag exists
        auto &valuePair = optimalMap[b->tag];
        if (!valuePair.elements.empty()) { // Ensure the vector is not empty
        auto it = valuePair.elements.begin();
        std::cout << " B Value at elements.begin(): "<<b->tag<<" "<< *it << std::endl;
            valuePair.elements.erase(valuePair.elements.begin());
            valuePair.size = valuePair.elements.size();
        }
    }
    return b;
}
};
      printf("CacheEvictionPolicy: OPTIMAL\n");
      break;
  case ACCESS_COUNT:
      evictFunction = [this](uint32_t setIdx, uint64_t &tick) -> uint32_t {
    uint32_t wayIdx = 0; // Index of the line to be evicted
    uint64_t minAccessCount = std::numeric_limits<uint64_t>::max(); // Smallest access count
    uint64_t lruLastAccessTime = std::numeric_limits<uint64_t>::max(); // Oldest access time (LRU)

    bool hasLeastAccess = false; // Flag to check if a unique least access count is found

    // First pass: Identify the way with the least access count
    for (uint32_t i = 0; i < waySize; i++) {
        tick += getCacheLatency() * 8; // Increment tick for latency cost

        if (cacheData[setIdx][i].accessCount < minAccessCount) {
            minAccessCount = cacheData[setIdx][i].accessCount; // Update minimum access count
            wayIdx = i; // Update the eviction index
            hasLeastAccess = true; // Mark that a least accessed way was found
        }
    }

    // Second pass: Fall back to LRU if no unique least accessed line was found
    if (!hasLeastAccess) {
        for (uint32_t i = 0; i < waySize; i++) {
            if (cacheData[setIdx][i].lastAccessed < lruLastAccessTime) {
                lruLastAccessTime = cacheData[setIdx][i].lastAccessed; // Update LRU
                wayIdx = i; // Update the eviction index
            }
        }
    }

    return wayIdx; // Return the selected index for eviction
};
compareFunction = [](Line *a, Line *b) -> Line * {
    if (a && b) {
        // Compare based on access count
        if (a->accessCount < b->accessCount) {
            return a; // a has fewer accesses
        } else if (b->accessCount < a->accessCount) {
            return b; // b has fewer accesses
        } else {
            // Tie in access count, fall back to LRU comparison
            return (a->lastAccessed < b->lastAccessed) ? a : b;
        }
    } else if (a || b) {
        // If only one of the lines exists, return the non-null line
        return a ? a : b;
    } else {
        // Both lines are null
        return nullptr;
    }
};
 printf("CacheEvictionPolicy : AccessCount\n");
      break;
              default:
                panic("Undefined cache evict policy");

                break;
  }
      switch(policyAtGc)
        {
          ///////This portion has been added////////////////////////////////
          case POLICY_LRU_CLEAN:
           evictFunction1 = [this](uint32_t setIdx, uint64_t &tick) -> uint32_t {
                  uint32_t wayIdx = 0;
                  uint64_t min = std::numeric_limits<uint64_t>::max();
                  //bool foundClean = false;  // Flag to track if a clean line is found
                  for (uint32_t i = 0; i < waySize; i++) {
                      tick += getCacheLatency() * 8;
                      // Update min if needed for LRU
                      if (cacheData[setIdx][i].lastAccessed < min) {
                          min = cacheData[setIdx][i].lastAccessed;
                          wayIdx = i;
                      }
                      // Check if the line is clean
                      if (cacheData[setIdx][i].dirty == false) {
                          //foundClean = true;
                          TotalCleanEvicitons1++;
                          wayIdx = i;  // Return the first clean line found based on LRU
                          break;
                      }
                  }
                  return wayIdx;  // Return the cache line that is LRU and clean (if found)
              };
            compareFunction1 = [](Line *a, Line *b) -> Line * {
                      //printf("This is the true thing\n");
                    if (a && b) {
                        if (a->dirty == false && b->dirty == false) {
                            // Both are clean, prioritize based on LRU
                            return a->lastAccessed < b->lastAccessed ? a : b;
                        } else if (a->dirty == false) {
                            // Only 'a' is clean
                            return a;
                        } else if (b->dirty == false) {
                            // Only 'b' is clean
                            return b;
                        } else {
                            // Both are dirty, prioritize based on LRU
                            return a->lastAccessed < b->lastAccessed ? a : b;
                        }
                    } else if (a || b) {
                        return a ? a : b;
                    } else {
                        return nullptr;
                    }
                };
                 printf("CacheEvictionPolicyAtGC: POLICY_LRU_CLEAN\n");
                  break;
          case POLICY_LFU:
                evictFunction1 = [this](uint32_t setIdx, uint64_t &tick) -> uint32_t {
                    uint32_t wayIdx = 0;
                    uint64_t minAccessCount = std::numeric_limits<uint64_t>::max();
                    uint64_t minLastAccessTime = std::numeric_limits<uint64_t>::max();

                    for (uint32_t i = 0; i < waySize; i++) {
                        tick += getCacheLatency() * 8;

                        if (cacheData[setIdx][i].accessCount < minAccessCount) {
                            // Found a line with a lower access count, prioritize it
                            minAccessCount = cacheData[setIdx][i].accessCount;
                            minLastAccessTime = cacheData[setIdx][i].lastAccessed;
                            wayIdx = i;
                        } else if (cacheData[setIdx][i].accessCount == minAccessCount &&
                                  cacheData[setIdx][i].lastAccessed < minLastAccessTime) {
                            // Found a line with the same access count but less recently accessed, prioritize it
                            minLastAccessTime = cacheData[setIdx][i].lastAccessed;
                            wayIdx = i;
                        }
                    }

                    return wayIdx;
                };

                    compareFunction1 = [](Line *a, Line *b) -> Line * {
                          
                        if (a && b) {
                          //std::cout << "a: " << a->tag <<"  b: "<<b->tag<<"\t";
                            if (a->accessCount < b->accessCount) {
                                // If a has a higher access count
                                return a;
                            } else if (b->accessCount < a->accessCount) {
                                // If b has a higher access count
                                return b;
                            } else {
                                // If both have the same access count, compare based on lastAccessTime (LRU tie-breaking)
                                if (a->lastAccessed < b->lastAccessed) {
                                    return a;
                                } else {
                                    return b;
                                }
                            }
                            
                        } else if (a || b) {
                            return a ? a : b;
                        } else {
                            return nullptr;
                        }
                    };
                     printf("CacheEvictionPolicyAtGC: POLICY_LFU\n");

              break;
                    default:
                            panic("Undefined cache evict policyAtGC");

                            break;
        
        }
///////This portion has been added////////////////////////////////
  memset(&stat, 0, sizeof(stat));
  memset(&bypassStat, 0, sizeof(stat));
}

GenericCache::~GenericCache() {
  if (!useReadCaching && !useWriteCaching) {
    return;
  }

  for (uint32_t i = 0; i < setSize; i++) {
    delete[] cacheData[i];
  }

  for (uint32_t i = 0; i < lineCountInSuperPage; i++) {
    free(evictData[i]);
  }
}

uint64_t GenericCache::getCacheLatency() {
  static uint64_t latency = conf.readUint(CONFIG_ICL, ICL_CACHE_LATENCY);
  static uint64_t core = conf.readUint(CONFIG_CPU, CPU::CPU_CORE_ICL);

  return (core == 0) ? 0 : latency / core;
}

uint32_t GenericCache::calcSetIndex(uint64_t lca) {
  return lca % setSize;// actual set to flush
}

void GenericCache::calcIOPosition(uint64_t lca, uint32_t &row, uint32_t &col) {
  uint32_t tmp = lca % lineCountInMaxIO;

  row = tmp % lineCountInSuperPage;
  col = tmp / lineCountInSuperPage;
  //printf("For lca %lu Row is %u Col is %u LinecountMIX %u linesINSuperPage %u\n",lca,row,col,lineCountInMaxIO,lineCountInSuperPage);
}

uint32_t GenericCache::getEmptyWay(uint32_t setIdx, uint64_t &tick) { // the getEmptyWay function is responsible for finding an available empty way (cache entry) in the specified set of the cache. 
  uint32_t retIdx = waySize;
  uint64_t minInsertedAt = std::numeric_limits<uint64_t>::max();

  for (uint32_t wayIdx = 0; wayIdx < waySize; wayIdx++) {
    Line &line = cacheData[setIdx][wayIdx];

    if (!line.valid) {
      tick += getCacheLatency() * 8;
      // pDRAM->read(MAKE_META_ADDR(setIdx, wayIdx, offsetof(Line, insertedAt)),
      // 8, tick);

      if (minInsertedAt > line.insertedAt) {
        minInsertedAt = line.insertedAt;
        retIdx = wayIdx;
      }
    }
  }

  return retIdx;
}
uint32_t GenericCache::getGhostEmptyWay(uint32_t setIdx, uint64_t &tick) { // the getEmptyWay function is responsible for finding an available empty way (cache entry) in the specified set of the cache. 
  uint32_t retIdx = ghostWaySize;
  uint64_t minInsertedAt = std::numeric_limits<uint64_t>::max();

  for (uint32_t wayIdx = 0; wayIdx < ghostWaySize; wayIdx++) {
    Line &line = ghostCacheData[setIdx][wayIdx];

    if (!line.valid) {
      tick += getCacheLatency() * 8;
      // pDRAM->read(MAKE_META_ADDR(setIdx, wayIdx, offsetof(Line, insertedAt)),
      // 8, tick);

      if (minInsertedAt > line.insertedAt) {
        minInsertedAt = line.insertedAt;
        retIdx = wayIdx;
      }
    }
  }

  return retIdx;
}
uint32_t GenericCache::getEvictedWay(uint32_t setIdx, uint64_t lca) { // the getEmptyWay function is responsible for finding an available empty way (cache entry) in the specified set of the cache. 
  uint32_t retIdx = waySize;
  

  for (uint32_t wayIdx = 0; wayIdx < waySize; wayIdx++) {
    Line &line = cacheData[setIdx][wayIdx];

    if (line.tag==lca) {
      //tick += getCacheLatency() * 8;
      // pDRAM->read(MAKE_META_ADDR(setIdx, wayIdx, offsetof(Line, insertedAt)),
      // 8, tick);
        retIdx=wayIdx;
        break;
     
    }
  }

  return retIdx;
}
uint32_t GenericCache:: getWayForDirtyUpdate(uint64_t lca)
{
   uint32_t setIdx = calcSetIndex(lca);
  uint32_t wayIdx;

  for (wayIdx = 0; wayIdx < waySize; wayIdx++) {
    Line &line = cacheData[setIdx][wayIdx];
  
   // tick += getCacheLatency() * 8;
    // pDRAM->read(MAKE_META_ADDR(setIdx, wayIdx, offsetof(Line, tag)), 8,
    // tick);

    if (line.valid && line.tag == lca) {
      break;
    }
  }

  return wayIdx;

}
uint32_t GenericCache::getValidWay(uint64_t lca, uint64_t &tick) {
  uint32_t setIdx = calcSetIndex(lca);
  uint32_t wayIdx;

  for (wayIdx = 0; wayIdx < waySize; wayIdx++) {
    Line &line = cacheData[setIdx][wayIdx];
  
    tick += getCacheLatency() * 8;
    // pDRAM->read(MAKE_META_ADDR(setIdx, wayIdx, offsetof(Line, tag)), 8,
    // tick);

    if (line.valid && line.tag == lca) {
      break;
    }
  }

  return wayIdx;
}
uint32_t GenericCache::getNewValidWay(uint64_t lca, uint64_t &tick) {
  uint32_t setIdx = calcSetIndex(lca);
  uint32_t wayIdx;

  for (wayIdx = 0; wayIdx < ghostWaySize; wayIdx++) {
    Line &line = ghostCacheData[setIdx][wayIdx];
   // printf("Tag: %lu Dirty %d LastA %lu Insert %lu Valid %d\n",line.tag,line.dirty,line.lastAccessed,line.insertedAt,line.valid);
  
    tick += getCacheLatency() * 8;
    // pDRAM->read(MAKE_META_ADDR(setIdx, wayIdx, offsetof(Line, tag)), 8,
    // tick);

    if (line.valid && line.tag == lca) {
      break;
    }
  }

  return wayIdx;
}
void GenericCache :: simulateWritingToCacheDram(uint64_t lpn, uint64_t &tick)
{
    uint64_t beginAt;
   uint64_t finishedAt = tick;
  uint64_t i=0;
  uint64_t t= tick;
  SimpleSSD::ICL::Request request;
 // printf("Before the Loop IclCount %lu Tick %lu\n\n",iclCount,tick);
 gcinformation.nandWrite =movePagesToCache.size();
 printf("pages moved to Cache %ld GC Count %d before\n",movePagesToCache.size(),gcCounter);
 gcInProgress =true;
  //while (!movePagesToCache.empty()) {
    beginAt=tick;
        //uint64_t element = movePagesToCache.front();  // Get the front element
       // movePagesToCache.erase(movePagesToCache.begin());  // Remove the front element
        request.reqSubID = i++;
        request.range.slpn = lpn;// Change is done
        request.length = lineSize;
        request.offset = 0;
        
        request.loadedFromBlock = true;
        //printf("Writing %lu and SizeOfBlocksPages %ld\n",element,movePagesToCache.size());
        //pCache->writeBlockToCache(request, beginAt);// assigning the request to theDRAM// new
        //pCache->write(request, beginAt);
        if(useGhostCache)
        {
              //pCache->writeBlockToCache(request,beginAt);
              writeBlockToCache(request,beginAt);;
        }
        else{
         // pCache->writeVictimPagesToCache(request,beginAt);
         //writeVictimPagesToCache(request,beginAt);
        }
        //pCache->writeVictimPagesToCache(request,beginAt);
        finishedAt = MAX(finishedAt, beginAt);
        tick = finishedAt;
        tick += applyLatency(CPU::ICL, CPU::WRITE); 
   // }
  
    //tick = finishedAt;
    //tick += applyLatency(CPU::ICL, CPU::WRITE);  
    gcinformation.dramWriteTime = tick- t;
    //printf("pages moved to Cache %ld GC Count %d after\n",movePagesToCache.size(),gcCounter);
    gcInProgress= false;
    gcInvocationBucket[gcCounter]=gcinformation;
    CachedGcCompleted++;
    //printf("Completed pages moved to Cache %ld GC Count %d after\n",movePagesToCache.size(),gcCounter);
    return;
}
void GenericCache ::simulateWriteFromNandToDram(uint64_t &tick)
{
 uint64_t beginAt;
   uint64_t finishedAt = tick;
  uint64_t i=0;
  uint64_t t= tick;
  SimpleSSD::ICL::Request request;
 // printf("Before the Loop IclCount %lu Tick %lu\n\n",iclCount,tick);
 gcinformation.nandWrite =movePagesToCache.size();
 printf("pages moved to Cache %ld GC Count %d before\n",movePagesToCache.size(),gcCounter);
 gcInProgress =true;
  while (!movePagesToCache.empty()) {
    beginAt=tick;
        uint64_t element = movePagesToCache.front();  // Get the front element
        movePagesToCache.erase(movePagesToCache.begin());  // Remove the front element
        request.reqSubID = i++;
        request.range.slpn = element;// Change is done
        request.length = lineSize;
        request.offset = 0;
        
        request.loadedFromBlock = true;
        //printf("Writing %lu and SizeOfBlocksPages %ld\n",element,movePagesToCache.size());
        //pCache->writeBlockToCache(request, beginAt);// assigning the request to theDRAM// new
        //pCache->write(request, beginAt);
        if(useGhostCache)
        {
              //pCache->writeBlockToCache(request,beginAt);
              writeBlockToCache(request,beginAt);
        }
        else{
         // pCache->writeVictimPagesToCache(request,beginAt);
         writeVictimPagesToCache(request,beginAt);
        }
        //pCache->writeVictimPagesToCache(request,beginAt);
        finishedAt = MAX(finishedAt, beginAt);
        tick = finishedAt;
        tick += applyLatency(CPU::ICL, CPU::WRITE); 
    }
  //printf("After the Loop IclCount %lu Tick %lu\n\n",iclCount,tick);

    if(movePagesToCache.size()==0)
    {
    putPagesInCache=false;
    //return;
    }
    //tick = finishedAt;
    //tick += applyLatency(CPU::ICL, CPU::WRITE);  
    gcinformation.dramWriteTime = tick- t;
    //printf("pages moved to Cache %ld GC Count %d after\n",movePagesToCache.size(),gcCounter);
    gcInProgress= false;
    gcInvocationBucket[gcCounter]=gcinformation;
    CachedGcCompleted++;
   // printf("Completed pages moved to Cache %ld GC Count %d after\n",movePagesToCache.size(),gcCounter);
    return;
}
bool GenericCache::updateDirty2(uint64_t lca ,uint64_t &tick) {
  uint32_t setIdx = calcSetIndex(lca);
  uint32_t wayIdx;
bool ret=false;
caching.dirtyUpdateRequests++;
   wayIdx = getWayForDirtyUpdate(lca);// geting a valid way
    if (wayIdx != waySize) { // some space is avaiable in the cache to absorbe writes
      
     // stat.request[1]++;  //writing to the cache for updating the stats.
      totalDirtyStatusUpdate++;
      cacheData[setIdx][wayIdx].dirty = true;
      cacheData[setIdx][wayIdx].accessCount++;
     
      //cacheData[setIdx][wayIdx].lastAccessed= tick;
      dirtyStatusCounter++;
      /*if(cacheData[setIdx][wayIdx].lastAccessed < tick)
      {
        cacheData[setIdx][wayIdx].lastAccessed = tick;
      }*/
     // PageReuseBucket[cacheData[setIdx][wayIdx].accessCount]++;

      // DRAM access
     pDRAM->write(&cacheData[setIdx][wayIdx],1, tick);// cache hit and write 


      //  tick += applyLatency(CPU::ICL__GENERIC_CACHE, CPU::WRITE);

      ret = true;
    }
    
   return ret;
}

bool GenericCache::updateDirty(uint64_t lca , uint64_t &tick) {
  uint32_t setIdx = calcSetIndex(lca);
  uint32_t wayIdx;
bool ret=false;
caching.dirtyUpdateRequests++;
   wayIdx = getWayForDirtyUpdate(lca);// geting a valid way
    if (wayIdx != waySize) { // some space is avaiable in the cache to absorbe writes
      
     // stat.request[1]++;  //writing to the cache for updating the stats.
      totalDirtyStatusUpdate++;
      cacheData[setIdx][wayIdx].dirty = true;
      cacheData[setIdx][wayIdx].accessCount++;
      dirtyStatusCounter++;
     // PageReuseBucket[cacheData[setIdx][wayIdx].accessCount]++;
      //printf("UpdateWay %u lastAccessedTime %lu\n",wayIdx,cacheData[setIdx][wayIdx].lastAccessed);
      // DRAM access
       if(cacheData[setIdx][wayIdx].lastAccessed < tick)
      {
        cacheData[setIdx][wayIdx].lastAccessed = tick;
      }
      pDRAM->write(&cacheData[setIdx][wayIdx],1, tick);// cache hit and write


        tick += applyLatency(CPU::ICL__GENERIC_CACHE, CPU::WRITE);

      ret = true;
    }
    
   return ret;
}

void GenericCache::checkSequential(Request &req, SequentialDetect &data) {
                  //printf(" Lst LPN %lu CurrentLPN %lu Diff %lu\n",data.lastRequest.range.slpn,req.range.slpn,(req.range.slpn-data.lastRequest.range.slpn));

  if (data.lastRequest.reqID == req.reqID) {
    data.lastRequest.range = req.range;
    data.lastRequest.offset = req.offset;
    data.lastRequest.length = req.length;
    data.lastRequest.range.slpn=req.range.slpn;

    return;
  }
/*if (data.lastRequest.range.slpn * lineSize + data.lastRequest.offset +
          data.lastRequest.length ==
      req.range.slpn * lineSize + req.offset) */
 //**************************************************** Old Implemented******************** 
   //printf("PrefectectIOcount %u Range %lu Offset %lu\n",prefetchIOCount,req.range.slpn,req.offset);
       // printf("PrefectectIOcount %u Range %lu Offset %lu req.reqID: %lu req.length: %lu\n",prefetchIOCount,req.range.slpn,req.offset,req.reqID,req.length);
       //printf("data.lastRequest.range.slpn * lineSize + data.lastRequest.offse  %lu req.range.slpn * lineSize + req.offset %lu\n",(data.lastRequest.range.slpn * lineSize + data.lastRequest.offset +
          //data.lastRequest.length),(req.range.slpn * lineSize + req.offset));

 if (data.lastRequest.range.slpn * lineSize + data.lastRequest.offset +
          data.lastRequest.length ==
      req.range.slpn * lineSize + req.offset ) 
      {
    if (!data.enabled) {
      data.hitCounter++;
      data.accessCounter += data.lastRequest.offset + data.lastRequest.length;

      if (data.hitCounter >= prefetchIOCount &&
          (float)data.accessCounter / superPageSize >= prefetchIORatio) {
        data.enabled = true;
        caching.prefetcherActivationCounter++;
       // printf("data.hitCounter %u data.accessCounter %u prefetchIORatio %f data.lastRequest.offset %lu data.lastRequest.length %lu LPN %lu \n",data.hitCounter,data.accessCounter,prefetchIORatio,data.lastRequest.offset,data.lastRequest.length,req.range.slpn);
      }
    }
  }
  else {
    data.enabled = false;
    data.hitCounter = 0;
    data.accessCounter = 0;
     //**************************************************** Old Implemented******************** 
  }
     
  data.lastRequest = req;
}


void GenericCache::ghostEviction(uint64_t tick, bool flush) {
  FTL::Request reqInternal(lineCountInSuperPage);
  uint64_t beginAt;
  uint64_t finishedAt = tick;

  debugprint(LOG_ICL_GENERIC_CACHE, "----- | Begin eviction");

  for (uint32_t row = 0; row < lineCountInSuperPage; row++) {
    for (uint32_t col = 0; col < parallelIO; col++) {
      beginAt = tick;

      if (ghostEvictData[row][col] == nullptr) {
        continue;
      }
        totalEvictions++;
        ghostCache.ghostCacheTotalEvictions++;
      if (ghostEvictData[row][col]->valid && ghostEvictData[row][col]->dirty) {
        reqInternal.lpn = ghostEvictData[row][col]->tag / lineCountInSuperPage;
        reqInternal.ioFlag.reset();
        reqInternal.ioFlag.set(row);
        totalDirtyEvictions++;
        ghostCache.ghostCacheDirtyEvictions++;
        
    // printf("GhostEviction %lu\n",reqInternal.lpn);
              pFTL->write(reqInternal, beginAt);
      }

      if (flush) {
        ghostEvictData[row][col]->valid = false;
        ghostEvictData[row][col]->tag = 0;
      }

      ghostEvictData[row][col]->insertedAt = beginAt;
      ghostEvictData[row][col]->lastAccessed = beginAt;
      ghostEvictData[row][col]->dirty = false;
      ghostEvictData[row][col] = nullptr;

       

      finishedAt = MAX(finishedAt, beginAt);
    }
   
  }

  debugprint(LOG_ICL_GENERIC_CACHE,
             "----- | End eviction | %" PRIu64 " - %" PRIu64 " (%" PRIu64 ")",
             tick, finishedAt, finishedAt - tick);
              tick = finishedAt;

}
void GenericCache::updateGhostCacheForWrites(uint32_t setIdx,uint32_t wayIdx,uint64_t &tick)
{
           
      if (tick < ghostCacheData[setIdx][wayIdx].insertedAt) {
        tick = ghostCacheData[setIdx][wayIdx].insertedAt;
      }

      
        // Update last accessed time
        ghostCacheData[setIdx][wayIdx].insertedAt = tick;
        ghostCacheData[setIdx][wayIdx].lastAccessed = tick;
     
      // Update last accessed time
      ghostCacheData[setIdx][wayIdx].dirty = true;
      ghostCacheData[setIdx][wayIdx].accessCount++;
     // cacheData[setIdx][wayIdx].loadedFromBlock=req.loadedFromBlock;
     // DRAM access
      pDRAM->write(&ghostCacheData[setIdx][wayIdx], lineSize, tick);// cache hit and write
}
 void GenericCache::updateGhostCacheForReads(uint32_t setIdx,uint32_t wayIdx,uint64_t &tick)
 {
     //uint64_t tickBackup = tick;

      // Wait cache to be valid
      if (tick < ghostCacheData[setIdx][wayIdx].insertedAt) {
        tick = ghostCacheData[setIdx][wayIdx].insertedAt;
      }

      // Update last accessed time
      ghostCacheData[setIdx][wayIdx].lastAccessed = tick;
      ghostCacheData[setIdx][wayIdx].accessCount++;

      // DRAM access
      pDRAM->read(&ghostCacheData[setIdx][wayIdx],lineSize , tick);// 

     
 }
 void GenericCache::getEvictedPageStats( uint64_t accesscount)
{

   if (accesscount < 1) {
            pageEvictionsStatsMap[0]++;
        } else if (accesscount >= 1 && accesscount < 10) {
            pageEvictionsStatsMap[10]++;
              if (accesscount == 1) {
                  pageEvictionsStatsMap[1]++;
              } else if (accesscount == 2) {
                  pageEvictionsStatsMap[2]++;
              } else if (accesscount == 3) {
                  pageEvictionsStatsMap[3]++;
              } else if (accesscount == 4) {
                  pageEvictionsStatsMap[4]++;
              } else if (accesscount == 5) {
                  pageEvictionsStatsMap[5]++;
              } else if (accesscount == 6) {
                  pageEvictionsStatsMap[6]++;
              } else if (accesscount == 7) {
                  pageEvictionsStatsMap[7]++;
              } else if (accesscount == 8) {
                  pageEvictionsStatsMap[8]++;
              } else if (accesscount == 9) {
                  pageEvictionsStatsMap[9]++;
              }
        } else if (accesscount >= 10 && accesscount < 50) {
            pageEvictionsStatsMap[50]++;
        } else if (accesscount >= 50 && accesscount < 100) {
            pageEvictionsStatsMap[100]++;
        } else if (accesscount >= 100 && accesscount < 200) {
            pageEvictionsStatsMap[200]++;
        } else if (accesscount >= 200 && accesscount < 500) {
            pageEvictionsStatsMap[500]++;
        } else if (accesscount >= 500 && accesscount <= 1000) {
            pageEvictionsStatsMap[1000]++;
        } else {
            pageEvictionsStatsMap[10000]++;
        }
    

}
void GenericCache::getCacheAccessCountStats(uint64_t address, uint64_t accesscount)

{
      uint64_t AccessClass =999;
      uint64_t previousAccessClass = 999;
      auto prevIter = tagClassMap.find(address);
      if( prevIter != tagClassMap.end())
      {
        previousAccessClass = prevIter->second;
      }
      if(accesscount <  2)
      {
                    AccessClass = 0;
                    globalLBaReuseMap[1]++;
                    auto it = std::find(VectorArray[0].begin(), VectorArray[0].end(), address);
                if (it != VectorArray[0].end()) {
                  caching.AccessQueueReuse[0]++;
                  if( AccessClass != previousAccessClass)
                  {
                    caching.Accesstransitions[0]++;
                  }
                  
                }
                VectorArray[0].push_back(address);
                
        }
        else if ((accesscount >=  2 ) && (accesscount < 5 ) )
        {
                  AccessClass = 1;
                  globalLBaReuseMap[2]++;
                  auto it = std::find(VectorArray[1].begin(), VectorArray[1].end(), address);
                  if (it != VectorArray[1].end()) {
                    caching.AccessQueueReuse[1]++;
                    if( AccessClass != previousAccessClass)
                  {
                    caching.Accesstransitions[1]++;
                  }
                    
                  }
                  VectorArray[1].push_back(address);
                  
        }
        else if ((accesscount >= 5  ) && (accesscount < 10 ) )
        {
              AccessClass = 2;
              globalLBaReuseMap[5]++;
            auto it = std::find(VectorArray[2].begin(), VectorArray[2].end(), address);
            if (it != VectorArray[2].end()) {
              caching.AccessQueueReuse[2]++;
              if( AccessClass != previousAccessClass)
                  {
                    caching.Accesstransitions[2]++;
                  }
              
            }
        VectorArray[2].push_back(address);
        
        }
        else
        {
             AccessClass = 3;
              globalLBaReuseMap[10]++;
              auto it = std::find(VectorArray[3].begin(), VectorArray[3].end(), address);
              if (it != VectorArray[3].end()) {
                caching.AccessQueueReuse[3]++;
                if( AccessClass != previousAccessClass)
                  {
                    caching.Accesstransitions[3]++;
                  }
                
              }
              VectorArray[3].push_back(address);
              
        }
        tagClassMap[address] = AccessClass;
}
void GenericCache::processEvictedLine(const Line* line, uint64_t currentTime) {
    if (!line) {
        std::cerr << "Null pointer received.\n";
        return;
    }

    //Extract features from the Line structure
   //uint64_t recency = line->lastAccessed; // calculate it
  //uint64_t insertTime = line->insertedAt;//
 // uint64_t lifetimeLatency = recency - line->insertedAt;
   uint64_t frequency = line->accessCount; 
   uint64_t lifeTimeAccess = iclRequests -  lifeTimeAccessMap[line->tag];
   uint64_t evictionCount = lbaEvictionFrequency[line->tag];
   uint64_t CacheDistance =  uniqueAddress.size() -  LifeTimeDistanceMap[line->tag];

   
//if ( (line->tag != (lastEvictedPage - 1) && line->tag != (lastEvictedPage + 1))) {
   // Example: Print extracted features
     std::cout << line->tag
               << "," << lifeTimeAccessMap[line->tag]  // when it entered in the cache at the first time
    //            << "," << insertTime
    //            << "," << recency // this is lastAccessTime  
              
             << "," << frequency   // no of access it got
              << "," << lifeTimeAccess   // after how many access it got evicted
    //          << "," << lifetimeLatency   // latency
            << "," << evictionCount     // total number of evicted it has taken till now
             << "," << CacheDistance    // total unique address between the current and when it was entered in the cache 
              
             << "," << uniqueAddress.size()   // total unique address till now
              << "," << iclRequests
    //           << "," << currentTime
              << '\n';
//}
              lifeTimeAccessMap.erase(line->tag);
              LifeTimeDistanceMap.erase(line->tag);
              lastEvictedPage = line->tag;
              acceddCountValueEvictedLine = currentTime;
               acceddCountValueEvictedLine = ((line->accessCount < 2) && (evictionCount < 2))?1:999;
}
void GenericCache::evictCache(uint64_t tick, bool flush) { //@whm
  FTL::Request reqInternal(lineCountInSuperPage);
  liner=lineCountInSuperPage;
  uint64_t beginAt;
  uint64_t finishedAt = tick;
 //printEvictData();
 int pagesevicted=0;
  debugprint(LOG_ICL_GENERIC_CACHE, "----- | Begin eviction");
  for (uint32_t row = 0; row < lineCountInSuperPage; row++) {
    for (uint32_t col = 0; col < parallelIO; col++) { //for (uint32_t col = 0; col < parallelIO; col++) changed here
      beginAt = tick;
          totalTimesEvictionCalled++;

      if (evictData[row][col] == nullptr) {
        continue;
      }
      totalEvictions++;
      lbaEvictionFrequency[evictData[row][col]->tag]++;
      caching.lastEvictedTick=evictData[row][col]->lastAccessed;//// this is used to keep the track of the lastEvictedData.
                if(doEvictionByGC)
                {
                    pageEvictionIndicator[evictData[row][col]->tag]=true;
                        }
                else
                {
                  pageEvictionIndicator[evictData[row][col]->tag]=false;
                          }
                       //printf("LPN evicted--- %lu ICLCount %lu\n",evictData[row][col]->tag,iclRequests);
                       // displayOptmap();
                      getEvictedPageStats(evictData[row][col]->accessCount); 
                      // if(totalEvictions > 10000 && totalEvictions <=100000)
                      //        {
                      //       //printFeaturesOnEviction(evictData[row][col]->tag);
                      //       printFeaturesOnEvictionPerSet(evictData[row][col]->tag);
                      //       }
                    //  if (std::uniform_real_distribution<>(0.0, 1.0)(gen) < 0.30)
                    //     {
                    //         printFeaturesOnEviction(evictData[row][col]->tag);
                    //     }
                      auto iter =iofeatureMap.find(evictData[row][col]->tag);
                      if(iter != iofeatureMap.end())
                      {
                          iofeatureMap[evictData[row][col]->tag].accessCount = 0;
                      }
                       
                     // printFeaturesOnEviction(evictData[row][col]->tag);   
                     // getEvictedPageStats(evictData[row][col]->tag);   
                    //  EvictionReuseBucket[evictData[row][col]->tag]++;    
                    //  getEvictedPageStats(EvictionReuseBucket[evictData[row][col]->tag]);               
      if (evictData[row][col]->valid && evictData[row][col]->dirty) {
        reqInternal.lpn = evictData[row][col]->tag / lineCountInSuperPage;
        reqInternal.ioFlag.reset();
        reqInternal.ioFlag.set(row);
        totalDirtyEvictions++;
        
       
               //getEvictedPageStats(evictData[row][col]->accessCount);
        pFTL->DecachePage(reqInternal.lpn);
        //globalLBaReuseMap[reqInternal.lpn]=evictData[row][col]->accessCount;
        
      
        //LbaAccessFrequency[evictData[row][col]->accessCount]++;
        pagesevicted++;
        pFTL->write(reqInternal, beginAt);// write in background
        lastWriteToFTLTick = beginAt;


        
      }
      else
      {
        
        TotalCleanEvicitons2++;
       // printf("CleanEviction Of LPN %lu\n",evictData[row][col]->tag);
        //frequencyBucket[evictData[row][col]->accessCount]++;
        pFTL->DecachePage(evictData[row][col]->tag);
        
      }
     // printf("EvictionDone at col %u ICL %lu\n",col,iclCount);
      if (flush) {
        //evictData[row][col]->valid = false;
        //evictData[row][col]->tag = 0;
       // evictData[row][col]->accessCount=0;
       //printf("Row %u and Col %u ICL %lu GC %d\n",row,col,iclCount,gcCounter);
       evictData[row][col]->valid = false;
      evictData[row][col]->tag = 0;
       evictData[row][col]->age = 0;
      evictData[row][col]->accessCount=0;
      evictData[row][col]->flag = 0;
      evictData[row][col]->secondChanceFlag = false;
      evictData[row][col]->secondChanceTick =0;
      evictData[row][col]->secondChanceEvictCount =0;
      }
      
      evictData[row][col]->insertedAt = beginAt;
      evictData[row][col]->lastAccessed = beginAt;//
      evictData[row][col]->dirty = false;
      evictData[row][col]->loadedFromBlock=false;
      evictData[row][col] = nullptr;
      //evictData[row][col]->age = 0;
      //evictData[row][col]->flag = 0;
      finishedAt = MAX(finishedAt, beginAt);
     
       // break;
    }
  }
  //printf("Size of CachedLPN %ld\n",CachedValidLPN.size());
  /*auto it = CachedValidLPN.begin();
    while (it != CachedValidLPN.end()) {
        updateDirty(*it,beginAt);
        it = CachedValidLPN.erase(it); // Erase current element and get iterator to the next element
    }*/
      doEvictionByGC=false;
      //tick = finishedAt;
      //printEvictData();
      
  debugprint(LOG_ICL_GENERIC_CACHE,
             "----- | End eviction | %" PRIu64 " - %" PRIu64 " (%" PRIu64 ")",
             tick, finishedAt, finishedAt - tick);
        
}
bool GenericCache::evictionValueofLPN(uint64_t  lca) {

  auto iter = EvictionReuseBucket.find(lca);
  if(iter != EvictionReuseBucket.end())
  {
    if(iter->second >=10)
    {
         return true;
    }
    else
    {
      return false;
    }
   
  }
  else
  {
      return false;
  }
  
}
void GenericCache::modifedEviction(uint64_t &tick,uint64_t lca) {
  FTL::Request reqInternal(lineCountInSuperPage);
  uint64_t beginAt;
  uint64_t finishedAt = tick;
//printf("Modified Eviction called\n");
  debugprint(LOG_ICL_GENERIC_CACHE, "----- | Begin eviction");
  
      beginAt = tick;
        reqInternal.lpn = lca;
        reqInternal.ioFlag.reset();
        reqInternal.ioFlag.set(lca % lineCountInSuperPage);// modified evictions needed to be performed
        pFTL->write(reqInternal, beginAt);// this is the write operation to the nand flash
        printf("Eviction with %lu done\n", reqInternal.lpn );
finishedAt = MAX(finishedAt, beginAt);
  debugprint(LOG_ICL_GENERIC_CACHE,
             "----- | End eviction | %" PRIu64 " - %" PRIu64 " (%" PRIu64 ")",
             tick, finishedAt, finishedAt - tick);
           
//tick=finishedAt;
         
}
uint64_t GenericCache :: getCacheAccessCount(uint64_t lpn)
{
   uint32_t setId = lpn % setSize;
   uint64_t accessCount =0;
   for(uint32_t i =0;i<waySize;i++)
   {
      if(cacheData[setId][i].tag == lpn)
      {
        accessCount =cacheData[setId][i].accessCount;
        break;
      }
   }
   return accessCount;
}
void GenericCache :: updateAgeOfEachWay()
{
  for (uint32_t setId =0; setId < setSize;setId++)
  {
      for(uint32_t way =0;way<waySize;way++)
      {
        cacheData[setId][way].age++;
      }
  }
}
double GenericCache :: getPeriodValue(double frequency, double recency)
{
  if((frequency == 0)|| (recency ==0))
  {
    return 0;
  }
  else{
    return (double) recency/frequency; // ratio of recency to the value of frquency in that period // CCache paper
  }
}
double GenericCache :: getReadWritRatio(uint32_t frequency, uint32_t recency)
{
  if((frequency == 0)|| (recency ==0))
  {
    return 0;
  }
  else{
    return (double) recency/frequency; // ratio of recency to the value of frquency in that period // CCache paper
  }
}
uint32_t GenericCache::getlpnFrequencyPerSet(uint64_t address)
{
    uint64_t setIndex = address % setSize; // Define this function based on your cache organization

    // Maintain per-set frequency and queue
    accessQueuePerSet[setIndex].push_back(address);
    addressFrequencyPerSet[setIndex][address]++;

    if (accessQueuePerSet[setIndex].size() > (historyLenght*waySize)) {
        uint64_t oldestAddress = accessQueuePerSet[setIndex].front();
        accessQueuePerSet[setIndex].pop_front();
        addressFrequencyPerSet[setIndex][oldestAddress]--;

        if (addressFrequencyPerSet[setIndex][oldestAddress] == 0) {
            addressFrequencyPerSet[setIndex].erase(oldestAddress);
        }
    }

    return addressFrequencyPerSet[setIndex][address];
}
uint32_t GenericCache::getlpnFrequency(uint64_t address)
{
   accessQueue.push_back(address);
        addressFrequency[address]++;

        //If the queue size exceeds the window, remove the oldest entry
        if (accessQueue.size() > waySize) {
            uint64_t oldestAddress = accessQueue.front();
            accessQueue.pop_front();
            addressFrequency[oldestAddress]--;

            // If the frequency of the oldest address drops to 0, remove it from the hashmap
            if (addressFrequency[oldestAddress] == 0) {
                addressFrequency.erase(oldestAddress);
            }
        }
        return addressFrequency[address];
}
void GenericCache:: displayOptmap()
{
  for(auto key:optimalMap)
            {
              std::cout<<key.first<<","<<key.second.size<<",";
              for(int k :key.second.elements)
              {
                std::cout<<k<<", ";
              }
              std::cout<<endl;

            }
}
void GenericCache ::printFeatureVector( uint64_t lpn,const double* inputFeatures, size_t featureSize) {
    std::cout << lpn <<", ";
    for (size_t i = 0; i < featureSize; ++i) {
        std::cout << inputFeatures[i];
        if (i != featureSize - 1) {
            std::cout << ", ";
        }
    }
    std::cout << std::endl;
}
bool GenericCache::ExtendedperSetFeaturesForDeadPages(uint64_t lpn, std::vector<double> &featureVector, bool isWrite) {
    uint64_t setIndex = lpn % setSize;
    auto& historyList = featureHistoryPerSet[setIndex];
    auto& lpnMap = featureMapPerSet[setIndex];

    SetEntry entry;
    auto it = lpnMap.find(lpn);
    bool isSeenBefore = (it != lpnMap.end());
    uint64_t raw_recency = 0;

    // --- If seen before, update existing entry ---
    if (isSeenBefore) {
        entry = *(it->second);
        historyList.erase(it->second);  // Remove old position

        entry.distance = computeSetWiseReuseDistance(lpn, iclRequests);
        raw_recency = iclRequests - entry.lastAccess;
        entry.recency = std::log2(raw_recency + 1);
        //entry.recency = raw_recency;
        entry.trueRecency = 1.0 / (raw_recency + 1);
        entry.frequency = getlpnFrequencyPerSet(lpn);
        entry.periodValue = getPeriodValue(entry.frequency, entry.recency);
        entry.lastAccess = iclRequests;
        entry.accessCount= getCacheAccessCount(lpn);
    } else {
        // --- New entry ---
        entry.lpn = lpn;
        entry.distance = computeSetWiseReuseDistance(lpn, iclRequests);;;
        entry.recency = 0;
        entry.trueRecency = 1.0 / (iclRequests + 1);  // avoid div by 0
        entry.frequency = 1;
        entry.periodValue = 0;
        entry.lastAccess = iclRequests;
        entry.firstAccess = iclRequests;
        entry.accessCount = getCacheAccessCount(lpn);
    }

    // --- Additional derived features ---
    // entry.spatialDistance = std::log10((lastLPN == std::numeric_limits<uint64_t>::max())
    //                         ? 0
    //                         : (lpn > lastLPN ? lpn - lastLPN : lastLPN - lpn));
    entry.isSeenBefore = isSeenBefore?1.0:0.0;
    //isWrite?entry.isWrite++:entry.isRead++;
    if (isWrite) {
    entry.isWrite++;
} else {
    entry.isRead++;
}

    // entry.readFrequency = getPeriodValue(entry.frequency,(static_cast<double>(entry.isRead)));
    // entry.writeFrequency = getPeriodValue(entry.frequency,(static_cast<double>(entry.writeFrequency)));
  entry.readFrequency  = getReadWritRatio(entry.frequency,entry.isRead);
  entry.writeFrequency = getReadWritRatio(entry.frequency,entry.isWrite);
    entry.timeSinceFirstAccess = (entry.firstAccess > 0) ? (iclRequests - entry.firstAccess) : 0;
    entry.temporalLocalityScore = entry.frequency / (entry.recency + 1.0);
    entry.entropyApprox = (entry.accessCount > 1) ? std::log2(entry.accessCount) : 0.0;

    // --- Update LRU position ---
    historyList.push_back(entry);
    lpnMap[lpn] = std::prev(historyList.end());

    // --- Evict oldest if needed ---
    if (historyList.size() > (historyLenght * waySize)) {
        SetEntry& oldEntry = historyList.front();
        lpnMap.erase(oldEntry.lpn);
        historyList.pop_front();
    }

    // --- Prepare feature vector ---
    featureVector.clear();

    // DRAM cache features
    featureVector.push_back(static_cast<double>(entry.distance));
    featureVector.push_back(static_cast<double>(entry.recency));
    featureVector.push_back(static_cast<double>(entry.trueRecency));
    featureVector.push_back(static_cast<double>(entry.frequency));
    featureVector.push_back(static_cast<double>(entry.periodValue));
    featureVector.push_back(static_cast<double>(entry.accessCount));

    // IO request based features
    //featureVector.push_back(static_cast<double>(entry.spatialDistance));
    featureVector.push_back(static_cast<double>(entry.isSeenBefore));
    featureVector.push_back(static_cast<double>(entry.isWrite));
    featureVector.push_back(static_cast<double>(entry.isRead));
    featureVector.push_back(static_cast<double>(entry.readFrequency));
    featureVector.push_back(static_cast<double>(entry.writeFrequency));
    featureVector.push_back(static_cast<double>(entry.timeSinceFirstAccess));

    // Derived features
    featureVector.push_back(entry.temporalLocalityScore);
    featureVector.push_back(entry.entropyApprox);

    // --- Update lastLPN for next call ---
    lastLPN = lpn;

    return true;
}

bool GenericCache::perSetHistoryForDeadPages(uint64_t lpn, std::vector<double> &featureVector) {
    uint64_t setIndex = lpn % setSize;
    auto& historyList = featureHistoryPerSet[setIndex];
    auto& lpnMap = featureMapPerSet[setIndex];

    auto it = lpnMap.find(lpn);
    if (it != lpnMap.end()) {
        // Move to back to update "recency"
        SetEntry entry = *(it->second);
        historyList.erase(it->second);  // remove old position

        // Update fields
        entry.distance = computeSetWiseReuseDistance(lpn, iclRequests);
        double raw_recency = static_cast<double>(iclRequests - entry.lastAccess);
        entry.recency = std::log10(raw_recency + 1);
        entry.trueRecency = 1.0/(raw_recency + 1);
        entry.frequency = getlpnFrequencyPerSet(lpn);
        entry.periodValue = getPeriodValue(entry.frequency, entry.recency);
        entry.lastAccess = iclRequests;
        entry.accessCount++;

        // Insert at the back (most recent)
        historyList.push_back(entry);
        lpnMap[lpn] = std::prev(historyList.end());

    } else {
        // New entry
        SetEntry entry;
        entry.lpn = lpn;
        entry.distance = 0;
        entry.recency = 0;
        entry.frequency = 0;
        entry.periodValue = 0;
        entry.lastAccess = iclRequests;
        entry.trueRecency = 1.0/(iclRequests);
        entry.accessCount = 1;

        historyList.push_back(entry);
        lpnMap[lpn] = std::prev(historyList.end());

        // Evict oldest if full
        if (historyList.size() > (8*waySize)) {
            SetEntry& oldEntry = historyList.front();
            lpnMap.erase(oldEntry.lpn);
            historyList.pop_front();
        }
    }

    // Prepare feature vector
    auto& entry = *(lpnMap[lpn]);
    featureVector.clear();
    featureVector.push_back(static_cast<double>(entry.distance));
    featureVector.push_back(static_cast<double>(entry.recency));
    featureVector.push_back(static_cast<double>(entry.trueRecency));
    featureVector.push_back(static_cast<double>(entry.frequency));
    featureVector.push_back(static_cast<double>(entry.periodValue));
    featureVector.push_back(static_cast<double>(entry.accessCount));

    return true;
}

void GenericCache :: getMlPrediction(uint64_t lpn, bool isWrite)
{
              std:: vector<double> featureVector; 
         // extractFeaturesForDeadPagePrediction(lpn,featureVector);
         //perSetHistoryForDeadPages(lpn,featureVector);
         ExtendedperSetFeaturesForDeadPages(lpn,featureVector,isWrite);
          // Convert vector to array for prediction
          //size_t featureSize = featureVector.size();
         // const double* inputFeatures = featureVector.data();
          //std::cout<< " LPN "<<lpn<<"\t";
         // printFeatureVector(lpn,inputFeatures, featureSize);
          // Call the prediction function
          //size_t prediction = predict(dt, inputFeatures, featureSize);
         isWrite? bypassStat.totalPredictions[1]++:bypassStat.totalPredictions[0]++;
          // Check if prediction is 1
          // if(!prediction)
          // {
          //   printFeatureVector(lpn,inputFeatures, featureSize);
          // }
         // bool optDp = false;
          if(optimalDeadCheck(lpn))
          {
            bypassStat.optDeadPages++;
            //optDp = true;
          }
          // if ((prediction == 1)  ) { //&& !isWrite
          //     //printf("Dead LPN %lu \n",req.range.slpn);
          //     bypassStat.deadpages++;
          //     if(optDp)
          //     {
          //       bypassStat.trueDeadPages++;
          //     }
          // }
          if((iclRequests > 50000 && iclRequests <=100000) || (iclRequests > 180000 && iclRequests <=200000)||(iclRequests > 300000 && iclRequests <=310000)||(iclRequests > 480000 && iclRequests <=490000)||(iclRequests > 780000 && iclRequests <=790000)||(iclRequests > 1000000 && iclRequests <=1010000)|| (iclRequests > 1200000 && iclRequests <=1310000)||(iclRequests > 1600000 && iclRequests <=1710000))
            {
                            //printFeaturesOnEviction(evictData[row][col]->tag);
                             printFeaturesOnEvictionPerSet(lpn);
                            }
          //printFeaturesOnEvictionPerSet(lpn);
}
bool GenericCache::extractFeaturesForDeadPagePrediction(uint64_t lpn, std::vector<double> &featureVector) {
    iofeatures iorequest;

    if (iofeatureMap.find(lpn) != iofeatureMap.end()) {
        iofeatureMap[lpn].distance = computeSetWiseReuseDistance(lpn, iclRequests);
        //iofeatureMap[lpn].recency = iclRequests - iofeatureMap[lpn].lastAccess;
        double raw_recency = static_cast<double>(iclRequests - iofeatureMap[lpn].lastAccess);
        double log_recency = std::log10(raw_recency + 1);
        iofeatureMap[lpn].recency = log_recency;
        iofeatureMap[lpn].lastAccess = iclRequests;
        iofeatureMap[lpn].frequency = getlpnFrequencyPerSet(lpn);
        iofeatureMap[lpn].periodValue = getPeriodValue(iofeatureMap[lpn].frequency, iofeatureMap[lpn].recency);
        //iofeatureMap[lpn].lastDistance = iofeatureMap[lpn].distance;
        iofeatureMap[lpn].accessCount++;
    } else {
        iofeatureMap[lpn].distance = 0;
        iofeatureMap[lpn].recency = 0;
        iofeatureMap[lpn].frequency = 0;
        iofeatureMap[lpn].periodValue = 0;
        iofeatureMap[lpn].lastAccess = iclRequests;
        iofeatureMap[lpn].accessCount = 1;
    }

    // Clear and fill the single feature vector
    featureVector.clear();
    featureVector.push_back(static_cast<double>(iofeatureMap[lpn].distance));
    featureVector.push_back(static_cast<double>(iofeatureMap[lpn].recency));
    featureVector.push_back(static_cast<double>(iofeatureMap[lpn].frequency));
    featureVector.push_back(static_cast<double>(iofeatureMap[lpn].periodValue));
    //featureVector.push_back(static_cast<double>(iofeatureMap[lpn].lastAccess));
    featureVector.push_back(static_cast<double>(iofeatureMap[lpn].accessCount));

    return true;
}
bool GenericCache::extractFeaturesForEvictionCandidated(uint64_t lpn){
  iofeatures iorequest;
  
  if (iofeatureMap.find(lpn) != iofeatureMap.end())

  {
    // iofeatureMap[lpn].distance =
    //     uniqueAddress.size() - iofeatureMap[lpn].lastDistance;  // last accessed
    iofeatureMap[lpn].distance = computeSetWiseReuseDistance(lpn,iclRequests);
    //iofeatureMap[lpn].recency = iclRequests - iofeatureMap[lpn].lastAccess;

double raw_recency = static_cast<double>(iclRequests - iofeatureMap[lpn].lastAccess);

// Avoid log(0) by adding 1
double log_recency = std::log2(raw_recency + 1);

// Save it
iofeatureMap[lpn].recency = log_recency;
    iofeatureMap[lpn].lastAccess = iclRequests;
    iofeatureMap[lpn].frequency = getlpnFrequency(lpn);
    iofeatureMap[lpn].periodValue =
        getPeriodValue(iofeatureMap[lpn].frequency, iofeatureMap[lpn].recency);
    
    iofeatureMap[lpn].lastDistance =  iofeatureMap[lpn].distance;
    // iofeatureMap[req.range.slpn].label = getLabel(req.range.slpn,
    // iofeatureMap[req.range.slpn].accessCount);
    iofeatureMap[lpn].accessCount++;
    // iofeatureMap[req.range.slpn].accessCount=
    // iofeatureMap[req.range.slpn].label;

   
    /// printf("Read If LPN %lu IOMapSize %ld ICL %lu Dis %u Rec %u Freq
    /// %u\n",req.range.slpn,iofeatureMap.size(),iclCount,iorequest.distance,iorequest.recency,iorequest.frequency);
  }
  else {
    iofeatureMap[lpn].distance = 0;
    iofeatureMap[lpn].recency = 0;
    iofeatureMap[lpn].frequency = 0;
    iofeatureMap[lpn].periodValue = 0;
   iofeatureMap[lpn].lastAccess = iclRequests;
    //iofeatureMap[lpn].lastDistance = 0;
    // iofeatureMap[req.range.slpn].accessCount=
    // iofeatureMap[req.range.slpn].label;
    iofeatureMap[lpn].accessCount++;
    
  }
  return true;

}
void GenericCache::printFeaturesOnEvictionAll() {

  
for (const auto& entry : iofeatureMap) {
        uint64_t lpn = entry.first;
        const iofeatures& features = entry.second;

        std::cout << lpn << ","
                  << features.distance << ","
                  << features.recency << ","
                  << features.frequency << ","
                  << features.periodValue << ","
                  << features.accessCount << ","
                  << features.label << "\n";
    }

}
bool GenericCache::printFeaturesOnEvictionPerSet(uint64_t lpn) {
  uint64_t setIndex = lpn % setSize;
    auto& lpnMap = featureMapPerSet[setIndex];
    //static size_t writtenZeroLabels = 0;
  //   static const size_t MAX_ZERO_LABELS = 1500000;
  //   static std::mt19937 rng(std::random_device{}());
  //   static std::uniform_int_distribution<int> dist(1, 100);  // 1% chance


    auto it = lpnMap.find(lpn);
    if (it == lpnMap.end()) {
        // std::cerr << "LPN " << lpn << " not found in featureMapPerSet[" << setIndex << "]!\n";
        return false;
    }

      SetEntry& entry = *(it->second);

    // Compute label using your optimalDeadCheck function or similar logic
    uint32_t label = static_cast<uint32_t>(optimalDeadCheck(lpn));
    // if (label == 0) {
    //     if (writtenZeroLabels >= MAX_ZERO_LABELS)
    //         return false;

    //     // Randomly skip entries to limit the total to ~150000
    //     if (dist(rng) > 20)  // ~1% chance
    //         return false;

    //     ++writtenZeroLabels;
    // }
    std::ofstream fout("/home/waqar/MLCache/dataSetWithHistory2WiceWaySize.csv", std::ios::app);
    // long long oldDistance = 0;
    if (!fout.is_open()) {
        // std::cerr << "Error opening dataSetWithOptimalLableingPerSet.csv for writing!\n";
        return false;
    }

    if (entry.distance == -1) {
    // Assign log2 of max int value
    entry.distance = static_cast<uint32_t>(std::log2(std::numeric_limits<uint32_t>::max()));
    if((label == 0))
    {
      label = 1;
      //return false;
    }
} else {
    // Assign log2 of the actual distance
    // oldDistance = entry.distance;
    entry.distance = static_cast<uint32_t>(std::log2(entry.distance+1));
}
    fout <<  lpn << ","
         << entry.distance << ","
         << entry.recency << ","
         << entry.trueRecency << ","
         << entry.frequency << ","
         <<entry.periodValue << ","
         <<entry.accessCount << ","
         //<< entry.spatialDistance << ","
         <<entry.isSeenBefore << ","
         <<entry.isWrite << ","
        <<entry.isRead << ","
        <<entry.readFrequency<< ","
        <<entry.writeFrequency<< ","
        // << entry.timeSinceFirstAccess << ","
        //  <<entry.temporalLocalityScore << ","
         <<entry.entropyApprox << ","
        //  <<entry.lastAccess << ","
        //  <<iclRequests<< ","
         <<label << "\n";

    // fout <<"lpn " << lpn << ","
    //      << " dis "<<entry.distance << ","
    //      << " oD "<<oldDistance << ","
    //      << " rec " <<entry.recency << ","
    //      << " tru "<<entry.trueRecency << ","
    //      << "freq "<<entry.frequency << ","
    //      <<" pdV " << entry.periodValue << ","
    //      << "aCnt " <<entry.accessCount << ","
    //      //<< entry.spatialDistance << ","
    //      << " iSBr " <<entry.isSeenBefore << ","
    //      << " isWr "<<entry.isWrite << ","
    //     << " isRd " <<entry.isRead << ","
    //     << " rdF " <<entry.readFrequency<< ","
    //     << " wrF " <<entry.writeFrequency<< ","
    //     // << entry.timeSinceFirstAccess << ","
    //      //<< " tL " <<entry.temporalLocalityScore << ","
    //      << " eAp " <<entry.entropyApprox << ","
    //      << " lab " <<label << "\n";

    fout.close();

    return true;
}
void GenericCache::printFeaturesOnEviction(uint64_t lpn) {

    if (iofeatureMap.find(lpn) == iofeatureMap.end()) {
        std::cerr << "LPN " << lpn << " not found in iofeatureMap!\n";
        return;
    }

    iofeatures features = iofeatureMap[lpn];
  //features.label = bypassStat.labler[0];
  //features.label = (features.frequency || features.accessCount > 1)? 0:1;
    features.label = static_cast<uint32_t>(optimalDeadCheck(lpn));
              std::ofstream fout("/home/waqar/MLCache/dataSetWithOptimalLableingPerSet2.csv", std::ios::app);
             // std::ofstream fout("/home/waqar/MLCache/dummy_dataset.csv");
    if (!fout.is_open()) {
        std::cerr << "Error opening features.csv for writing!\n";
        return;
    }

      // Write feature row
    fout << lpn << ","
         << features.distance << ","     
         << features.recency << ","
         << features.frequency << ","
         << features.periodValue << ","
         << features.accessCount << ","
         << features.label << "\n";

    fout.close();

    // Optional: remove the entry after eviction if no longer needed
    // iofeatureMap.erase(lpn);

}
uint32_t GenericCache:: getLabel(uint64_t address)
{
  caching.requestCounter++;
  auto iter = optimalMap.find(address);
  if(iter != optimalMap.end())
  {
    size_t vectorSize = iter->second.size;
    //std::cout<<optimalMap[address]<<"  "<<optimalMap[address].size<<endl;
    //printf("%lu %lu %ld %ld\n",iter->first,address,optimalMap[address].size, iter->second.size);
   // printf("Adrees %lu VectorSize %ld\n",address,vectorSize);
    if(vectorSize < 2)
    {
      caching.ifArray[0]++;
      return 1;
      
    }
    else{
    //   if((accessCount) < vectorSize){
    //     caching.ifArray[1]++;
    //  //uint32_t distacneDiff = std::abs(optimalMap[address].elements[accessCount + 1] - optimalMap[address].elements[accessCount]);
    //   //  uint32_t distanceDiff = static_cast<uint32_t>(std::abs(static_cast<int64_t>(optimalMap[address].elements[accessCount + 1]) - 
    //   //                                       static_cast<int64_t>(optimalMap[address].elements[accessCount])));
    //                                         //printf("Distance %u Way %u\n",distanceDiff,waySize);
    //      uint32_t distanceDiff =  (optimalMap[address].elements[accessCount+1])    ;                              
    //  if(distanceDiff <= waySize)
    //  {
    //   caching.ifArray[2]++;
    //   return 0;
      
    //  }
    //  else
    //  {
    //   caching.ifArray[3]++;
    //   return 0;
    //  }
    // }
    // else
    // {
    //   caching.ifArray[4]++;
    //   return 1;
    // }
    caching.ifArray[2]++;
       return 0;
    }
  }
  else
  {
    //printf("Address Not Found %lu\n",address);
    caching.ifArray[5]++;
    return 1;
  }
}
// True when hit

uint32_t GenericCache:: CheckAndinsertAddress(uint64_t addr)
{
  auto it = deadEntriesTotal.find(addr);

    if (it != deadEntriesTotal.end()) {// address alreadyExists
        // Address already exists
        deadEntriesTotal[addr]++;
        return 0;
    } else {
        // Address does not exist, insert it
        deadEntriesTotal[addr]++;  // Or any default value you want
        return 1;
    }
}
bool GenericCache::read(Request &req, uint64_t &tick) {
  bool ret = false;
//addressHistoryInCacheModule.push_back(req.range.slpn);
//addressHistoryInCacheModule.emplace_back(req.range.slpn, false);

   //printf("Incoming read: %lu  IclCount %lu\n",req.range.slpn,iclCount);

 //extractFeaturesForEvictionCandidated(req.range.slpn);
// if(iclRequests > 50000 && iclRequests <=1200000)
// {
// printFeaturesOnEviction(req.range.slpn);
// }
//caching.mainCachePageReadRequest++;
//void predictionAccuracy();
bool updatedinsertion = false;
iofeatures iorequest;

// deadEntriesTotal[req.range.slpn]++;
//readCount[req.range.slpn]++;
//EvictionReuseBucket[req.range.slpn]++;
//ReuseDistanceMapInCache[computeReuseDistance (req.range.slpn,iclRequests)]++;
// bool reuseDistanceFlag = false;
// long long rd = computeSetWiseReuseDistance(req.range.slpn ,iclRequests);


// if((rd > waySize))
// {
//   //std::cout<<" Address "<<req.range.slpn<<" RD "<<rd<<" Icl "<<iclRequests<<"\n";
//   reuseDistanceFlag = true;
//   bypassStat.TN++;
// }
// if(rd == -1)
// {
//   bypassStat.FP++;
// }
// if(rd>waySize)
// {
//   bypassStat.FN++;
// }
// if((rd == -1) && (rd > waySize))
// {
// bypassStat.TP++;
// }
  FTL::Request reqInternal(lineCountInSuperPage, req);
//  if((iclCount % waySize)== 0)
//  {
//   updateAgeOfEachWay();
//  }
//createOptimalMap(req.range.slpn);
// if(globalBypassFlag)
// {
//   pFTL->read(reqInternal, tick);
//   caching.cacheBypassCounter++;
// }
//else{
  if (useReadCaching) {
    uint32_t setIdx = calcSetIndex(req.range.slpn);// this is ok..getting the actual set Id
    uint32_t wayIdx; 
    uint64_t arrived = tick;

    if (useReadPrefetch) {
      checkSequential(req, readDetect);
    }

    wayIdx = getValidWay(req.range.slpn, tick);//this is ok// this will give the way number where from we have to read.
    // Do we have valid data?
    if (wayIdx != waySize) {// if read hit..
      uint64_t tickBackup = tick;

      // Wait cache to be valid
      if (tick < cacheData[setIdx][wayIdx].insertedAt) {
        tick = cacheData[setIdx][wayIdx].insertedAt;
      }
      if( cacheData[setIdx][wayIdx].loadedFromBlock)
      {
        caching.pageHitInCacheAfterLoadedFromBlock++;
        reuseBlockMap[req.BlockId]++;
      }
      // Update last accessed time
      cacheData[setIdx][wayIdx].lastAccessed = tick;
      cacheData[setIdx][wayIdx].accessCount++;
      cacheData[setIdx][wayIdx].readAccessCount++;
      cacheData[setIdx][wayIdx].age = 0;
      cacheData[setIdx][wayIdx].flag++;
      //cacheData[setIdx][wayIdx].secondChanceFlag = false;
     // cacheData[setIdx][wayIdx].secondChanceTick = 0;
      // if(cacheData[setIdx][wayIdx].secondChanceFlag)
      // {
      //   cacheData[setIdx][wayIdx].secondChanceFlag = false;
      // }
      
     // printf("LPN %lu ReadHit\n",req.range.slpn);
      if(optimalBypassing)
      {
        //printf("read  \t");
        handleReuseTracking(req.range.slpn);
      }
      //handleReuseTracking(req.range.slpn);
      
      // DRAM access
      pDRAM->read(&cacheData[setIdx][wayIdx], req.length, tick);// 

      debugprint(LOG_ICL_GENERIC_CACHE,
                 "READ  | Cache hit at (%u, %u) | %" PRIu64 " - %" PRIu64
                 " (%" PRIu64 ")",
                 setIdx, wayIdx, arrived, tick, tick - arrived);

      ret = true; //return true if the read is found in the cache;
       caching.pageReadHitsInMainCache++;
//printf("ReadHit %lu at Tick %lu\n",req.range.slpn,tick);
      // Do we need to prefetch data?
      if (useReadPrefetch && req.range.slpn == prefetchTrigger) {
        debugprint(LOG_ICL_GENERIC_CACHE, "READ  | Prefetch triggered");

        req.range.slpn = lastPrefetched;

        // Backup tick
        arrived = tick;
        tick = tickBackup;
        goto ICL_GENERIC_CACHE_READ;// this is for prefetching the data.
      }/// this is read portion ok with respect to me..
    }
    // We should read data from NVM
    else {  // if it is not present in the cache then read from nvm and place in the Ram with some empty slot.
    ICL_GENERIC_CACHE_READ:
    uint64_t beginAt;
    if(cacheBypassing)
    {
          bypassStat.totalReadRequestsForBypassing++;
          bool isDeadOracle = false;
       if(optimalDeadCheck(req.range.slpn))
             {
                bypassStat.optDeadPages++;
                bypassStat.optReadDead++;
                isDeadOracle = true;
             }
      // if(optimalDeadCheck(req.range.slpn))
      //        {
      //           bypassStat.truePredictionByPredictor++;
      //           bypassStat.trueReadPredictionDead++;
      //           globalBypassFlag = true;
      //           bypassStat.readBypassedRequest++;
      //           pFTL->read(reqInternal, tick);
      //           caching.cacheBypassCounter++;
      //           return ret;
      //        }
      bool bypass = false;
      bool isDeadPred = false;
        bool predictionUsed = predictDeadOnArrival(req.range.slpn, bypass);// function for prediction
              isDeadPred = predictionUsed;
        if (!bypass) {
            // Proceed to insert into cache
        } else {
            // Skip cache insertion (dead-on-arrival)
           // bypassStat.readBypassedRequest++;
        }
      
        // if(optimalDeadCheck(req.range.slpn))
        //      {
        //         bypassStat.truePredictionByPredictor++;
        //         bypassStat.trueReadPredictionDead++;
        //         globalBypassFlag = true;
        //         bypassStat.readBypassedRequest++;
        //         pFTL->read(reqInternal, tick);
        //         return ret;
        //      }
             if(isDeadPred && isDeadOracle) bypassStat.TP++;

// False Positive
if(isDeadPred && !isDeadOracle) bypassStat.FP++;

// False Negative
if(!isDeadPred && isDeadOracle) bypassStat.FN++;

// True Negative
if(!isDeadPred && !isDeadOracle) bypassStat.TN++;


                  if(predictionUsed)
          {
            //globalBypassFlag = true;
            beginAt = tick;
            //printf("DeadPredictedAddress %lu\n", req.range.slpn);
             bypassStat.readBypassedRequest++;
            pFTL->read(reqInternal, beginAt);
             //bypassStat.readBypassedRequest++;
             caching.cacheBypassCounter++;
             if(optimalDeadCheck(req.range.slpn))
             {
                bypassStat.truePredictionByPredictor++;
                bypassStat.trueReadPredictionDead++;
             }
             
             return ret;

            
          }

            

      
    //   if(optimalBypassing)
    //   {
    //       if(returnOptimalBypassing(req.range.slpn,false))
    //       {
    //         pFTL->read(reqInternal, tick);
    //          bypassStat.readBypassedRequest++;
    //          caching.cacheBypassCounter++;
    //         return ret;
    //         // if(bypassStat.totalReadRequestsForBypassing> 150)
    //         // {
    //         //   std::exit(0);
    //         // }
    //       }
    //   }
    //   else{
    //     bool optimalBypassREsult = false;
    //     bool WSResultForBypassing = false;
    //       if(returnOptimalBypassing(req.range.slpn,false) )
    //       {
    //          optimalBypassREsult = true;
    //          bypassStat.optimalreadBypassedRequest++;
            
    //       }
    //     if(!ifAddressInSetLruQueue(req.range.slpn,false)) // if not found in the setQueue    && !(evictionValueofLPN(req.range.slpn))
    //     //if(optimalBypassREsult)
    //       {
    //          WSResultForBypassing = true; 
    //         pFTL->read(reqInternal, tick);
    //         bypassStat.readBypassedRequest++;
    //         caching.cacheBypassCounter++;
    //         if(optimalBypassREsult && WSResultForBypassing)
    //       {
    //           bypassStat.optimalVsWSCorrectness[0]++;
    //       }
    //         return ret;
    //       }
    //       else
    //       {
    //         if (bypassStat.hotReadWrites[6] <= 31) {
    //           updatedinsertion = false;;
    //       } else {
    //         updatedinsertion = true;; 
    //       // updatedinsertion = false;;
    //       }
            
    //       }
          
    // }

      // if(globalBypassFlag)
      //     {
      //       pFTL->read(reqInternal, tick);
      //        bypassStat.readBypassedRequest++;
      //        caching.cacheBypassCounter++;
      //       return ret;
            
      //     }
      //     else{
      //       if (historyAccessCount <= 5) {
      //         updatedinsertion = false;;
      //     } else {
      //       updatedinsertion = true;; 
      //     // updatedinsertion = false;;
      //     }
      //     }
         
          }
        // bypassStat.totalReadRequestsForBypassing++;
      
        //   //if(CheckAndinsertAddress(req.range.slpn))
        //    if(reuseDistanceFlag)
        //   //if(optimalDeadCheck(req.range.slpn))
        //   {
        //     beginAt = tick;
        //     pFTL->read(reqInternal, beginAt);
        //     bypassStat.readBypassedRequest++;
        //     caching.cacheBypassCounter++;
        //     return ret;
        //   }
      FTL::Request reqInternal(lineCountInSuperPage, req);
      std::vector<std::pair<uint64_t, uint64_t>> readList;
      uint32_t row, col;  // Variable for I/O position (IOFlag)
      uint64_t dramAt;
      uint64_t beginLCA, endLCA;
      uint64_t  finishedAt = tick;
//printf("Readmiss %lu at Tick %lu\n",req.range.slpn,tick);

      if (readDetect.enabled) {
        // TEMP: Disable DRAM calculation for prevent conflict
        pDRAM->setScheduling(false);

        if (!ret) {
          debugprint(LOG_ICL_GENERIC_CACHE, "READ  | Read ahead triggered");
        }

        beginLCA = req.range.slpn;
        //printf(" super********beginLCA %lu endLCA %lu lineCountInMaxIO %u prefetchTrigger %lu lineCountInSuperPage %u lastPrefetched %lu\n",beginLCA,endLCA,lineCountInMaxIO,prefetchTrigger,lineCountInSuperPage,lastPrefetched);

        // If super-page is disabled, just read all pages from all planes
        if (prefetchMode == MODE_ALL || !bSuperPage) {
          endLCA = beginLCA + lineCountInMaxIO;
          prefetchTrigger = beginLCA + lineCountInMaxIO / 2;

        }
        else {
          endLCA = beginLCA + lineCountInSuperPage;
          prefetchTrigger = beginLCA + lineCountInSuperPage / 2;

        }

        lastPrefetched = endLCA;
      }
      else { 
        beginLCA = req.range.slpn;
        endLCA = beginLCA + 1;
      }
        //bool evictFlag= false;
      for (uint64_t lca = beginLCA; lca < endLCA; lca++) {
        beginAt = tick;
        //printf("Insde the loop with LCA %lu \t",lca);
        // Check cache
        if (getValidWay(lca, beginAt) != waySize) { //  agar ye cache ma hai tw kuchmat karo
          continue;
        }

  
        // Find way to write data read from NVM
        setIdx = calcSetIndex(lca);
        wayIdx = getEmptyWay(setIdx, beginAt);// this portion is also ok..
       //printf("Empty way returned %u lpn %lu\n",wayIdx,lca);
          /*#################################################################*/
         
          if (wayIdx == waySize) {
            
          //wayIdx = optimalEviction(setIdx, beginAt);
          if(updateEviction)
          {
            switch (evictionPolicyNumber) {
              case 1:
              wayIdx = optimalEviction(setIdx, beginAt); 
             // wayIdx = practicalOptimalReplacement(setIdx, beginAt); 
                  break;
              case 2:
              wayIdx = BasicLRUReplacement(setIdx,beginAt);
                  break;
              case 3:
              wayIdx = LRUAccessBasedEvictionUpdateWithTick(setIdx,beginAt,false); // our policy
                  break;
              case 4:
              wayIdx = LRUWSR(setIdx,beginAt);
                  break;
              case 5:
              wayIdx = CFLRUReplacement(setIdx,beginAt);
                  break;
              case 6:
              wayIdx = BasicWriteAwareReplacement(setIdx,beginAt);
                  break;
                case 7:
              wayIdx = BasicAccessCountReplacement(setIdx,beginAt);
                  break;
                  case 8:
              wayIdx = BasicReadPriorityReplacement(setIdx,beginAt);
                  break;
                  case 9:
                  wayIdx = FrequencyRecencyAwareReplacement(setIdx,beginAt);
                      break;
              default:
                  std::cerr << "Error: Invalid eviction policy number!\n";
                  break;
          }
          }
          else
          {
              wayIdx = evictFunction(setIdx,beginAt);
          }
          
         //

          //if (cacheData[setIdx][wayIdx].dirty) {// yeha dirty ho ya na ho cache se evict karana zarori hai
            // We need to evict data before write
            calcIOPosition(cacheData[setIdx][wayIdx].tag, row, col);
            evictData[row][col] = cacheData[setIdx] + wayIdx;
                     
                      //evictFlag = true;

         // }
        }
         evictCache(beginAt);
          /*#################################################################*/
        /*if (wayIdx == waySize) {// if the cache is full
        //printf("WayId Before %u\n",wayIdx);
          wayIdx = evictFunction(setIdx, beginAt);// gives the way to be evicted from a given set.
          //printf("EvictedWay Returned %u\n",wayIdx);
            calcIOPosition(cacheData[setIdx][wayIdx].tag, row, col);
            //printf("Way selected for eviction %lu Col %u Row %u\n",cacheData[setIdx][wayIdx].tag,col,row);
            evictData[row][col] = cacheData[setIdx] + wayIdx;
           // printf("Evicted Entry contains %lu Dirty :%d Valid: %d\n",evictData[row][col]->tag,evictData[row][col]->dirty,evictData[row][col]->valid);
          //}
          evictCache(tick);
        }*/
        //printf("Before Contents of evictionCache\n");
        //printEvictData();
        cacheData[setIdx][wayIdx].insertedAt = beginAt;
        cacheData[setIdx][wayIdx].lastAccessed = beginAt;
        cacheData[setIdx][wayIdx].valid = true;
        cacheData[setIdx][wayIdx].dirty = false;

        readList.push_back({lca, ((uint64_t)setIdx << 32) | wayIdx});// this is the IO i have to read from the flash
        //printf("Rad list is crated witht he size %ld\n",readList.size());

        finishedAt = MAX(finishedAt, beginAt);
        //printf("Just after-------\n");
     //print();
      }
     // printf("\n");
      tick = finishedAt;
    evictCache(tick);
      
    // eviction from the cache will take place...code ok


      for (auto &iter : readList) {
        Line *pLine = &cacheData[iter.second >> 32][iter.second & 0xFFFFFFFF];

        // Read data
        reqInternal.lpn = iter.first / lineCountInSuperPage;// ok
        reqInternal.ioFlag.reset();
        reqInternal.ioFlag.set(iter.first % lineCountInSuperPage);
    //printf("ReadfromFlash %lu at Tick %lu lones %u\n",reqInternal.lpn,tick,lineCountInSuperPage);

        beginAt = tick;  // Ignore cache metadata access
        pFTL->read(reqInternal, beginAt);// this is the data to be read from the block.
        CurrentCachedPages++;
       // printf("Page is read from the block %d\n",block_index);
        if(pageEvictionIndication(reqInternal.lpn))// if the page that has been again red from the cache is rereferenced after the eviction by GC.
        {
              caching.pageEvictedByGcAgainAccessed++;
        }
        if(!pageEvictedByHost(reqInternal.lpn))
        {
         caching.pageEvictedByHostAgainAccessed++; 
        }
        // DRAM delay
        dramAt = pLine->insertedAt;
        pDRAM->write(pLine, lineSize, dramAt);

        // Set cache data
        beginAt = MAX(beginAt, dramAt);

        pLine->insertedAt = beginAt;
        if(updatedinsertion)
        {
          pLine->lastAccessed = middleWayOfSet(reqInternal.lpn);

        }
        else
        {
          pLine->lastAccessed = beginAt;
        }
        
        pLine->loadedFromBlock = false;
        //printf("BeginAt %lu\n",beginAt);
        //pLine->lastAccessed = (beginAt+caching.lastEvictedTick)/2;
        pLine->tag = iter.first;
        pLine->valid=true;// this is the updated version.
            //pageisPresentInSSD=false;
                
        pLine->accessCount=1;
        pLine->readAccessCount =1;

        if (pLine->tag == req.range.slpn) {
          finishedAt = beginAt;
        }
            //printf(" after Read Internal\n");
        
        //print();
        block_index= -1;
        debugprint(LOG_ICL_GENERIC_CACHE,
                   "READ  | Cache miss at (%u, %u) | %" PRIu64 " - %" PRIu64
                   " (%" PRIu64 ")",
                   iter.second >> 32, iter.second & 0xFFFFFFFF, tick, beginAt,
                   beginAt - tick);
    
}
      tick = finishedAt;

      if (readDetect.enabled) {
        if (ret) {
          // This request was prefetch
          debugprint(LOG_ICL_GENERIC_CACHE, "READ  | Prefetch done");

          // Restore tick
          tick = arrived;
        }
        else {
          debugprint(LOG_ICL_GENERIC_CACHE, "READ  | Read ahead done");
        }

        // TEMP: Restore
        pDRAM->setScheduling(true);
      }
    }

    tick += applyLatency(CPU::ICL__GENERIC_CACHE, CPU::READ);
  }//if reading cache used or not
  else {
    FTL::Request reqInternal(lineCountInSuperPage, req);
        
    pDRAM->write(nullptr, req.length, tick);

    pFTL->read(reqInternal, tick);//this is 
  }
 

  stat.request[0]++; // overall number of ICL Read Requests

  if (ret) {
    stat.cache[0]++; // read hit
  }
//
//}

  //  print();
//printf("readingOwn %lu at %lu\n",req.range.slpn,tick);
// getMlPrediction(req.range.slpn,false);
// handleICLRequestMapForErases(req.range.slpn);
caching.mainCachePageReadRequest++;
  return ret;
}
uint32_t GenericCache::ReUseDistanceBasedEvictionAgeAndAccessCount(uint32_t setIdx, uint64_t &tick) {
      uint32_t wayIdx = 0; // Index of the line to be evicted
    long long maxReuseDistance = -1; // Largest reuse distance found
    uint64_t maxAge = 0; // Maximum age value
    uint64_t leastAccessCount = UINT64_MAX; // Least access count found
    uint32_t maxAgeReuseNeg1Way = UINT32_MAX; // Index of the line with maximum age and reuseDistance == -1
    uint32_t maxAgeLeastAccessWay = UINT32_MAX; // Index of the line with maximum age and least access count
    uint32_t maxReuseDistanceWay = UINT32_MAX; // Index of the line with maximum reuseDistance
    bool foundMaxAgeReuseNeg1 = false; // Flag for first condition
    bool foundMaxAgeLeastAccess = false; // Flag for second condition

    // Iterate over all cache lines in the set
    for (uint32_t i = 0; i < waySize; i++) {
        tick += getCacheLatency() * 8; // Increment tick for latency cost
        auto iter = addressDistanceMapForReuse.find(cacheData[setIdx][i].tag); // Find the tag in reuse distance map

        if (iter != addressDistanceMapForReuse.end()) {
            uint64_t accessCount = cacheData[setIdx][i].accessCount;

            // First Step: Maximum age and reuseDistance == -1
            if (iter->second.reuseDistance == -1 && cacheData[setIdx][i].age > maxAge) {
                maxAge = cacheData[setIdx][i].age;
                maxAgeReuseNeg1Way = i;
                foundMaxAgeReuseNeg1 = true;
            }

            // Second Step: Maximum age and least access count
            if (!foundMaxAgeReuseNeg1 && 
                (accessCount < leastAccessCount || 
                (accessCount == leastAccessCount && cacheData[setIdx][i].age > maxAge))) {
                maxAge = cacheData[setIdx][i].age;
                leastAccessCount = accessCount;
                maxAgeLeastAccessWay = i;
                foundMaxAgeLeastAccess = true;
            }

            // Third Step: Maximum reuseDistance
            if (iter->second.reuseDistance > maxReuseDistance) {
                maxReuseDistance = iter->second.reuseDistance;
                maxReuseDistanceWay = i;
            }
        }
    }

    // Select based on the four-step criteria
    if (foundMaxAgeReuseNeg1) {
        // First: Maximum age and reuseDistance == -1
        wayIdx = maxAgeReuseNeg1Way;
        caching.reuseDistanceWay[0]++; // Track eviction statistics for reuseDistance == -1
    } else if (foundMaxAgeLeastAccess) {
        // Second: Maximum age and least access count
        wayIdx = maxAgeLeastAccessWay;
        caching.reuseDistanceWay[1]++; // Track eviction statistics for least access count
    } else if (maxReuseDistanceWay != UINT32_MAX) {
        // Third: Maximum reuseDistance
        wayIdx = maxReuseDistanceWay;
        caching.reuseDistanceWay[2]++; // Track eviction statistics for maximum reuseDistance
    } else {
        // Fallback: Select the most LRU line
        wayIdx = 0; // Default to the first line
        for (uint32_t i = 1; i < waySize; i++) {
            if (cacheData[setIdx][i].lastAccessed < cacheData[setIdx][wayIdx].lastAccessed) {
                wayIdx = i;
            }
        }
        caching.reuseDistanceWay[3]++; // Track eviction statistics for fallback
    }

    return wayIdx; // Return the selected index for eviction
}


uint32_t GenericCache:: ReUseDistanceBasedEvictionAge(uint32_t setIdx, uint64_t &tick) {
  uint32_t wayIdx = 0; // Index of the line to be evicted
    long long maxReuseDistance = -1; // Largest reuse distance found
    uint64_t maxAge = 0; // Maximum age value
    uint32_t maxAgeWay = UINT32_MAX; // Index of the line with maximum age
    uint32_t maxReuseDistanceWay = UINT32_MAX; // Index of the line with maximum reuse distance
    bool foundMaxAgeWithReuseDistanceNeg1 = false; // Flag to indicate if a suitable line is found

    // Iterate over all cache lines in the set
    for (uint32_t i = 0; i < waySize; i++) {
        tick += getCacheLatency() * 8; // Increment tick for latency cost
        auto iter = addressDistanceMapForReuse.find(cacheData[setIdx][i].tag); // Find the tag in reuse distance map

        if (iter != addressDistanceMapForReuse.end()) {
            // Check if reuseDistance is -1
            if (iter->second.reuseDistance == -1) {
                if (cacheData[setIdx][i].age > maxAge) {
                    maxAge = cacheData[setIdx][i].age;
                    maxAgeWay = i;
                    foundMaxAgeWithReuseDistanceNeg1 = true;
                }
            } else {
                // Update the line with the maximum reuseDistance
                if (iter->second.reuseDistance > maxReuseDistance) {
                    maxReuseDistance = iter->second.reuseDistance;
                    maxReuseDistanceWay = i;
                }
            }
        }
    }

    // Select the line with maximum age and reuseDistance -1 if found
    if (foundMaxAgeWithReuseDistanceNeg1) {
        wayIdx = maxAgeWay;
        caching.reuseDistanceWay[0]++; // Track eviction statistics
    } else if (maxReuseDistanceWay != UINT32_MAX) {
        // If no line with reuseDistance -1 is found, select the one with maximum reuseDistance
        wayIdx = maxReuseDistanceWay;
        caching.reuseDistanceWay[1]++; // Track eviction statistics
    } else {
        // Fallback: Select the most LRU line as a last resort
        wayIdx = 0; // Default to the first line
        for (uint32_t i = 1; i < waySize; i++) {
            if (cacheData[setIdx][i].lastAccessed < cacheData[setIdx][wayIdx].lastAccessed) {
                wayIdx = i;
            }
        }
    }

    return wayIdx; // Return the selected index for eviction
}
uint32_t GenericCache:: ReUseDistanceBasedEviction(uint32_t setIdx, uint64_t &tick) {
  uint32_t wayIdx = 0; // Index of the line to be evicted
    //long long ReuseDisatance = 0; // Smallest access count
    //uint64_t accessCount = std::numeric_limits<uint64_t>::max();;
    uint32_t reuseDistanceSelecteWay = 0;
    //uint32_t DeadWay = 0;
    // Vector of all cache line indices sorted by LRU
    std::vector<uint32_t> sortedLRUIndices;
 bool foundLeastAccess = false;
    // Collect and sort all cache lines by LRU (most LRU first)
    for (uint32_t i = 0; i < waySize; i++) {
        tick += getCacheLatency() * 8; // Increment tick for latency cost
        sortedLRUIndices.push_back(i); // Add all indices
        //   auto iter = addressDistanceMapForReuse.find(cacheData[setIdx][i].tag); // reuseDistanceMap
        //   if((iter != addressDistanceMapForReuse.end()))
        //   {
            
        //    // printf("inLoop Adress %lu ReuseDistance %lld\n",iter->first,iter->second.reuseDistance);
        // if (iter->second.reuseDistance > ReuseDisatance) {
        //     ReuseDisatance = iter->second.reuseDistance;
        //     //wayIdx = candidate; // Update the eviction index
        //     reuseDistanceSelecteWay = i;
        //     foundLeastAccess = true; // Mark that we found a line with a smaller access count
        // }
        // }
    }

    // Sort indices by LRU (ascending `lastAccessed` means most LRU first)
    std::sort(sortedLRUIndices.begin(), sortedLRUIndices.end(), [&](uint32_t a, uint32_t b) {
        return cacheData[setIdx][a].lastAccessed < cacheData[setIdx][b].lastAccessed;
    });

    // Take the 100 most LRU elements
    std::vector<uint32_t> lruCandidates(sortedLRUIndices.begin(), 
                                        sortedLRUIndices.begin() + std::min(waySize/2, static_cast<uint32_t>(sortedLRUIndices.size())));
    // std::vector<uint32_t> lruCandidates1(sortedLRUIndices.begin(), 
    //                                     sortedLRUIndices.begin() + std::min(waySize, static_cast<uint32_t>(sortedLRUIndices.size())));

    // Track if we find a line with the least access count
   

    // From these candidates, find the line with the least access count
    for (uint32_t candidate : lruCandidates) {
      //  if(!cacheData[setIdx][candidate].dirty)
      // {
      //      wayIdx = candidate;
      //      caching.cleanpagesEvicted++;
      //      return wayIdx;
      //      break;
      // } 
      
          auto iter = addressDistanceMapForReuse.find(cacheData[setIdx][candidate].tag); // reuseDistanceMap
          if((iter != addressDistanceMapForReuse.end()))
          {
            if((iter->second.reuseDistance == -1))
            {
              wayIdx = candidate;
              caching.DeadEvicted++;
              caching.reuseDistanceWay[0]++;
             // printf("WayId %u %lu %lu\t",wayIdx, cacheData[setIdx][candidate].tag,cacheData[setIdx][candidate].lastAccessed);
              return wayIdx;
              break;
            }
           //printf("inLoop Adress %lu ReuseDistance %lld\n",iter->first,iter->second.reuseDistance);
      
          }
    }
    //  for (uint32_t candidate : lruCandidates1) {
     
      
    //       auto iter = addressDistanceMapForReuse.find(cacheData[setIdx][candidate].tag); // reuseDistanceMap
    //       if((iter != addressDistanceMapForReuse.end()))
    //       {
            
    //        // printf("inLoop Adress %lu ReuseDistance %lld\n",iter->first,iter->second.reuseDistance);
    //     if (iter->second.reuseDistance > ReuseDisatance) {
    //         ReuseDisatance = iter->second.reuseDistance;
    //         //wayIdx = candidate; // Update the eviction index
    //         reuseDistanceSelecteWay = candidate;
    //         foundLeastAccess = true; // Mark that we found a line with a smaller access count
    //     }
    //     // if(accessCount < cacheData[setIdx][candidate].accessCount)
    //     // {
    //     //   accessCount = cacheData[setIdx][candidate].accessCount;
    //     //   accessCountSelectedWay = candidate;
    //     // }
    //       }
    // }
      // if(cacheData[setIdx][reuseDistanceSelecteWay].accessCount < cacheData[setIdx][accessCountSelectedWay].accessCount)
      // {
      //       wayIdx = reuseDistanceSelecteWay;
      //       caching.reuseDistanceWay[0]++;
      // }
      // else
      // {
      //       wayIdx = accessCountSelectedWay;
      //       caching.reuseDistanceWay[1]++;
      // }
    // If no line with smaller access count is found, select the most LRU element
    
    //printf("ReuseDistance %lu WaySelectee %lu ReuseDistanceWay %lu AccessCountWay %lu\n", ReuseDisatance,(cacheData[setIdx][wayIdx].tag),(cacheData[setIdx][reuseDistanceSelecteWay].tag),(cacheData[setIdx][accessCountSelectedWay].tag));
    if (foundLeastAccess) {
      wayIdx = reuseDistanceSelecteWay;
        caching.reuseDistanceWay[1]++; // First element is the most LRU
    }
    
    return wayIdx; // Return the selected index for eviction
}
uint32_t GenericCache:: LRUWSR(uint32_t setIdx, uint64_t &tick) {
//   // uint32_t wayIdx = 0; // Index of the line to be evicted
//     std::vector<uint32_t> sortedLRUIndices;
// caching.totalPagesRequested++;
//     // Collect and sort all cache lines by LRU (most LRU first)
//     for (uint32_t i = 0; i < waySize; i++) {
//         tick += getCacheLatency() * 8; // Increment tick for latency cost
//         sortedLRUIndices.push_back(i);
//     }

//     std::sort(sortedLRUIndices.begin(), sortedLRUIndices.end(), [&](uint32_t a, uint32_t b) {
//         return cacheData[setIdx][a].lastAccessed < cacheData[setIdx][b].lastAccessed;
//     });
//     //uint32_t replacementWindowStart = 0;
//     uint32_t replacementWindowEnd = std::min(static_cast<uint32_t>(waySize / 4), waySize);
// //for (uint32_t i = 0; i < sortedLRUIndices.size(); i++) {
//   for (uint32_t i = 0; i < replacementWindowEnd; i++) {
//         uint32_t victim = sortedLRUIndices[i]; 

//         if (cacheData[setIdx][victim].dirty) {
//             if (cacheData[setIdx][victim].flag < 2) {
//                 // Evict cold dirty page
//                 caching.dirtyPagesEvicted++;
//                 return victim;
//             } else {
//                 // Move to MRU and set cold flag
//                 cacheData[setIdx][victim].flag = 0;
//                 cacheData[setIdx][victim].lastAccessed = tick;
//                // sortedLRUIndices.push_back(victim); // Move it to MRU position
//                caching.totalpromoted++;
//             }
//         } else {
//             // Evict clean page immediately
//             caching.cleanpagesEvicted++;
//             return victim;
//         }
//     }
//     caching.lastStatement++;
//     return sortedLRUIndices[0]; // Should never reach here, fallback case

// new code 
std::vector<uint32_t> sortedLRUIndices;
caching.totalPagesRequested++;

// Step 1: Collect and sort all cache lines by LRU (oldest first)
for (uint32_t i = 0; i < waySize; i++) {
    tick += getCacheLatency() * 8; // Simulate latency cost
    sortedLRUIndices.push_back(i);
}
std::sort(sortedLRUIndices.begin(), sortedLRUIndices.end(), [&](uint32_t a, uint32_t b) {
    return cacheData[setIdx][a].lastAccessed < cacheData[setIdx][b].lastAccessed;
});

// Step 2: Check the true LRU candidate
uint32_t lruWay = sortedLRUIndices[0];
auto &lruEntry = cacheData[setIdx][lruWay];

if (!lruEntry.dirty) {
    // Case 1: Clean → Evict directly
    caching.cleanpagesEvicted++;
    return lruWay;
} else if (lruEntry.flag < 2) {
    // Case 2: Dirty & Cold → Evict directly
    caching.dirtyPagesEvicted++;
    return lruWay;
} else {
    // Case 3: Dirty & Hot → Promote to MRU
    lruEntry.flag = 0;
    lruEntry.lastAccessed = tick;
    caching.totalpromoted++;

    // Step 3: Look within replacement window for a cold page (flag < 2)
    uint32_t replacementWindowEnd = std::min(static_cast<uint32_t>(waySize / 4), waySize);

    for (uint32_t i = 1; i < replacementWindowEnd; i++) { // start from i=1 to skip promoted one
        uint32_t candidate = sortedLRUIndices[i];
        auto &entry = cacheData[setIdx][candidate];

        if (entry.flag < 2) {  // Only cold pages should be selected
            if (!entry.dirty) {
                caching.cleanpagesEvicted++;
            } else {
                caching.dirtyPagesEvicted++;
            }
            return candidate;
        }
    }
}

// Fallback: No cold page found in replacement window
caching.lastStatement++;
return sortedLRUIndices[0];
}
uint32_t GenericCache:: LRUAccessBasedEvictionUpdateWithTick(uint32_t setIdx, uint64_t &tick,bool isWrite) {
  uint32_t wayIdx = 0; // Index of the line to be evicted
  uint64_t minAccessCount = std::numeric_limits<uint64_t>::max(); // Smallest access count
  bool foundClean = false;

  // Vector of all cache line indices sorted by LRU
  std::vector<uint32_t> sortedLRUIndices;

  // Collect and sort all cache lines by LRU (most LRU first)
  for (uint32_t i = 0; i < waySize; i++) {
      tick += getCacheLatency() * 8; // Increment tick for latency cost
      sortedLRUIndices.push_back(i); // Add all indices
  }

  // Sort indices by LRU (ascending `lastAccessed` means most LRU first)
  std::sort(sortedLRUIndices.begin(), sortedLRUIndices.end(), [&](uint32_t a, uint32_t b) {
      return cacheData[setIdx][a].lastAccessed < cacheData[setIdx][b].lastAccessed;
  });

  // Take the 100 most LRU elements
  std::vector<uint32_t> lruCandidates(sortedLRUIndices.begin(), 
                                      sortedLRUIndices.begin() + std::min(waySize/4, static_cast<uint32_t>(sortedLRUIndices.size())));

  uint32_t selectedIdx = lruCandidates[0];
//std::cout<<" LPN "<<cacheData[setIdx][selectedIdx].tag<<" FlagValue "<< cacheData[setIdx][selectedIdx].flag <<" AccessCount "<<cacheData[setIdx][selectedIdx].accessCount<<"\n";
  // EvictionReuseBucket[cacheData[setIdx][selectedIdx].flag]++;
  //return selectedIdx;
  if ((cacheData[setIdx][selectedIdx].flag > 0 ) ) { // flag is more than 0   &&  &&(cacheData[setIdx][selectedIdx].dirty)
    
      caching.secChanceEvicted++;
    //   if (cacheData[setIdx][selectedIdx].secondChanceFlag &&
    //     cacheData[setIdx][selectedIdx].lastAccessed < cacheData[setIdx][selectedIdx].secondChanceTick) {
        
    //     // No access after second chance → aggressive decay
    //     //cacheData[setIdx][selectedIdx].flag /= 2;
    //     cacheData[setIdx][selectedIdx].flag = std::max(cacheData[setIdx][selectedIdx].flag - 1, 0u);
    //     cacheData[setIdx][selectedIdx].secondChanceFlag = true;
    //     std::cout << "Aggressive LPN " << cacheData[setIdx][selectedIdx].tag
    //               << " FlagValue " << cacheData[setIdx][selectedIdx].flag
    //               << " AccessCount " << cacheData[setIdx][selectedIdx].accessCount << "\n";
    // } else {
    //     // Accessed after second chance → lenient decay
    //     cacheData[setIdx][selectedIdx].flag = std::max(cacheData[setIdx][selectedIdx].flag - 1, 0u);
    //     cacheData[setIdx][selectedIdx].secondChanceFlag = true;
    //     std::cout << "Lenient LPN " << cacheData[setIdx][selectedIdx].tag
    //               << " FlagValue " << cacheData[setIdx][selectedIdx].flag
    //               << " AccessCount " << cacheData[setIdx][selectedIdx].accessCount << "\n";
    // }
    if (cacheData[setIdx][selectedIdx].secondChanceFlag &&
     ( cacheData[setIdx][selectedIdx].lastAccessed < cacheData[setIdx][selectedIdx].secondChanceTick)) {
  
      // No access after second chance → aggressive decay
      cacheData[setIdx][selectedIdx].flag = std::max(cacheData[setIdx][selectedIdx].flag - 1, 0u);
      cacheData[setIdx][selectedIdx].secondChanceEvictCount++;
      cacheData[setIdx][selectedIdx].secondChanceFlag = true;
  
      // std::cout << "Aggressive LPN " << cacheData[setIdx][selectedIdx].tag
      //           << " FlagValue " << cacheData[setIdx][selectedIdx].flag
      //           << " AccessCount " << cacheData[setIdx][selectedIdx].accessCount
      //           << " EvictCount " << cacheData[setIdx][selectedIdx].secondChanceEvictCount << "\n";
  
      // If not accessed for 5 eviction cycles, reset flag
      // if ((cacheData[setIdx][selectedIdx].secondChanceEvictCount >= 200) ) { //&& !cacheData[setIdx][selectedIdx].dirty
      //     cacheData[setIdx][selectedIdx].flag = 0; 
      //     cacheData[setIdx][selectedIdx].secondChanceFlag = false;
      //     cacheData[setIdx][selectedIdx].secondChanceEvictCount = 0;
      //     bypassStat.hotReadWrites[4]++;
      //   //  std::cout << "Resetting second chance: LPN " << cacheData[setIdx][selectedIdx].tag << "\n";
      // }
  
  } else {
      // Accessed after second chance → lenient decay
      cacheData[setIdx][selectedIdx].flag = std::max(cacheData[setIdx][selectedIdx].flag - 1, 0u);
      cacheData[setIdx][selectedIdx].secondChanceEvictCount = 0; // reset on access
      cacheData[setIdx][selectedIdx].secondChanceFlag = true;
      
      // std::cout << "Lenient LPN " << cacheData[setIdx][selectedIdx].tag
      //           << " FlagValue " << cacheData[setIdx][selectedIdx].flag
      //           << " AccessCount " << cacheData[setIdx][selectedIdx].accessCount << "\n";
  }
    // Update second chance tick
    cacheData[setIdx][selectedIdx].secondChanceTick = tick;
     //cacheData[setIdx][selectedIdx].secondChanceTick =  cacheData[setIdx][selectedIdx].flag;


     minAccessCount = std::numeric_limits<uint64_t>::max();
      //minAccessCount = 5;
      for (uint32_t candidate : lruCandidates) {
          if (!cacheData[setIdx][candidate].dirty) { // Clean entry
             // if (cacheData[setIdx][candidate].accessCount < minAccessCount) {
                if (cacheData[setIdx][candidate].flag < minAccessCount) {
                  //minAccessCount = cacheData[setIdx][candidate].accessCount;
                  minAccessCount = cacheData[setIdx][candidate].flag;
                  wayIdx = candidate;
                  foundClean = true;
              }
          }
      }

      if (!foundClean) {
          minAccessCount = std::numeric_limits<uint64_t>::max(); // Reset min access count
          for (uint32_t candidate : lruCandidates) {
              if (cacheData[setIdx][candidate].dirty) { // Dirty entry
                  // if (cacheData[setIdx][candidate].accessCount < minAccessCount) {
                  //     minAccessCount = cacheData[setIdx][candidate].accessCount;
                      if (cacheData[setIdx][candidate].flag < minAccessCount) {
                        minAccessCount = cacheData[setIdx][candidate].flag;
                      wayIdx = candidate;
                  }
              }
          }
          caching.dirtyPagesEvicted++;
      } else {
          caching.cleanpagesEvicted++;
      }
      //EvictionReuseBucket[cacheData[setIdx][wayIdx].accessCount]++; 
  } else {
    caching.firstChanceEvicted++;
    //EvictionReuseBucket[cacheData[setIdx][selectedIdx].accessCount]++;
   isWrite?bypassStat.hotReadWrites[1]++ : bypassStat.hotReadWrites[0]++;
      wayIdx = selectedIdx;
  }
  
  return wayIdx; //
}

void logPageInfo(uint64_t region_id, uint64_t offset, bool isDead)
{
    
  std::string filename = externalFileName;
    size_t lastSlash = filename.find_last_of("/\\");
    if (lastSlash != std::string::npos) {
        filename = filename.substr(lastSlash + 1); // Extract filename
    }

    std::string fullFilePath = "/home/waqar/MLCache/regionWiseHeatMap/" + filename;
  std::ofstream file;
    // Open in append mode
    file.open(fullFilePath, std::ios::out | std::ios::app);

    if (!file.is_open()) {
        std::cerr << "Error: Could not open file " << filename << std::endl;
        return;
    }

    // Write: region_id, offset, label (1 = dead, 0 = live)
    file << region_id << "," << offset << "," << (isDead ? 1 : 0) << "\n";

    file.close();
}
bool GenericCache::predictDeadOnArrival(uint64_t address, bool& bypassFlag) {
     int REGION_BITS = 8;
     int MAX_ACTIVE_REGIONS = 4096;
    const size_t victimCapacity = (1ULL << REGION_BITS);

    uint64_t regionID = address >> REGION_BITS;
    uint64_t offset = address & ((1ULL << REGION_BITS) - 1);

// if(optimalDeadCheck(address)) // if dead by oracle
// {
//   //updateRegionSummary(regionID,true);
//   //logPageInfo(regionID,offset,true);
//   //std::cout<<iclRequests<<","<<address<<"\n";
//   logPageInfo(iclRequests,address,true);
// }
// else
// {
//     //updateRegionSummary(regionID,false);
//   logPageInfo(iclRequests,address,false);
// }

    // Manage region LRU
    if (regionMap.find(regionID) == regionMap.end()) {
        if (regionMap.size() >= static_cast<size_t>(MAX_ACTIVE_REGIONS)) {
            uint64_t evictID = lruList.back();
            lruList.pop_back();
            // printf("EvictedRegion \n");
            // EvictedVectorMap.push_back(evictID);
            // predictionAccuracy(evictID);
            regionMap.erase(evictID);
            
            victimOffsets.erase(evictID);
        }
        
        
        lruList.push_front(regionID);
        regionMap[regionID].second = lruList.begin();
        // if(isRegionPresent(regionID))
        // {
        //   printf("New Region \n");
        //     predictionAccuracy(regionID);
        // } 
    } else {
        lruList.erase(regionMap[regionID].second);
        lruList.push_front(regionID);
        regionMap[regionID].second = lruList.begin();
    }

    RegionStats& stats = regionMap[regionID].first;
    auto& offsetSet = victimOffsets[regionID];
    
    // Prediction logic
    // if(iclRequests % 100000 == 0)
    // {
    //   predictionAccuracy();
    // }
    
    if (stats.canPredict()) { // region is dead
      
        if (offsetSet.count(offset)) { // miss prediction
            stats.penalize();
            
            offsetSet.erase(offset);
            bypassFlag = false;  // allow to be inserted in cache
            bypassStat.regionErases++;
        } else {
            offsetSet.insert(offset);
            //std::cout<<"address "<<address<<" Region "<<regionID<<" OffsetSize "<<offsetSet.size()<<"\n";

            //stats.reward();
            bypassFlag = true;   // predicted as dead; avoid inserting
            if (offsetSet.size() > victimCapacity) {
                offsetSet.erase(offsetSet.begin());
            }
        }
        //updateRegionSummary(regionID,bypassFlag);
        return bypassFlag;  // prediction attemptedq
    } else if (offsetSet.count(offset)) {  // region is live and 
        stats.penalize();
         
        offsetSet.erase(offset);
        bypassFlag = false;
        //updateRegionSummary(regionID,bypassFlag);
        return bypassFlag;
    } else {
        bypassFlag = false;
       // updateRegionSummary(regionID,bypassFlag);
        return bypassFlag;  // prediction not attempted
    }
    
}


void GenericCache::updateRegionSummary(uint64_t regionID, bool bypassFlag) {
    auto &s = regionSummary[regionID];
    if (bypassFlag)
        s.bypassCount++; // page is dead
    else
        s.insertCount++; // pages is live
}

void GenericCache::dumpRegionSummary(const std::string &filename) {
    std::ofstream out(filename);
    if (!out.is_open()) {
        std::cerr << "Error: Could not open file " << filename << " for writing\n";
        return;
    }

    out << "regionID,DoARatio\n";
    for (const auto &entry : regionSummary) {
        uint64_t id = entry.first;
        const auto &s = entry.second;

        uint64_t total = s.insertCount + s.bypassCount;
        double ratio = (total > 0) ? static_cast<double>(s.bypassCount) / total : 0.0;

        out << id << "," << ratio << "\n";
    }
}
uint32_t GenericCache::CFLRUReplacement(uint32_t setIdx, uint64_t &tick) {

  // Vector of all cache line indices sorted by LRU
  std::vector<uint32_t> sortedLRUIndices;

  // Collect and sort all cache lines by LRU (most LRU first)
  for (uint32_t i = 0; i < waySize; i++) {
      tick += getCacheLatency() * 8; // Increment tick for latency cost
      sortedLRUIndices.push_back(i); // Add all indices
  }

  // Sort indices by LRU (ascending `lastAccessed` means most LRU first)
  std::sort(sortedLRUIndices.begin(), sortedLRUIndices.end(), [&](uint32_t a, uint32_t b) {
      return cacheData[setIdx][a].lastAccessed < cacheData[setIdx][b].lastAccessed;
  });

  // Take the 100 most LRU elements
  std::vector<uint32_t> lruCandidates(sortedLRUIndices.begin(), 
                                      sortedLRUIndices.begin() + std::min(waySize/4, static_cast<uint32_t>(sortedLRUIndices.size())));

    // Step 2: Search for any clean entry
    // for (uint32_t i = 0; i < lruCandidates.size(); i++) {
    //    // tick += getCacheLatency() * 8; // Increment tick for latency cost

    //     // if (!cacheData[setIdx][i].dirty) { 
    //     //     return i; // Prefer a clean entry for eviction
    //     // }
    //     uint64_t regionID =cacheData[setIdx][i].tag >> 8; 
    //     RegionStats& stats = regionMap[regionID].first;
    //     if(stats.canPredict())
    //     {
    //       return i;
    //     }

    // }

    for (uint32_t i = 0; i < lruCandidates.size(); i++) {
    uint32_t lineIdx = lruCandidates[i];  // candidate line index
    uint64_t regionID = cacheData[setIdx][lineIdx].tag >> 8;

    auto it = regionMap.find(regionID);
    if (it != regionMap.end()) {
        // Region found → check prediction
        RegionStats& stats = it->second.first;
        if (stats.canPredict()) {
            return lineIdx;  // Evict this line
        }
     } //else {
    //     // Region not found → evict this line
    //     //return lineIdx;
    // }
}

    return lruCandidates[0]; // If no clean entry exists, evict the LRU entry
}
uint32_t GenericCache::BasicAccessCountReplacement(uint32_t setIdx, uint64_t &tick) {
    uint32_t wayIdx = 0; // Index of the line to be evicted
    uint32_t minTotalAccess = std::numeric_limits<uint32_t>::max();

    for (uint32_t i = 0; i < waySize; ++i) {
        tick += getCacheLatency() * 8; // Simulate latency

        uint32_t readCount  = cacheData[setIdx][i].readAccessCount;
        uint32_t writeCount = cacheData[setIdx][i].writeAccessCount;
        uint32_t totalAccess = readCount + writeCount;

        if (totalAccess < minTotalAccess) {
            minTotalAccess = totalAccess;
            wayIdx = i;
        }
    }

    return wayIdx; // Index of the cache line with the least total accesses
}
uint32_t GenericCache::BasicReadPriorityReplacement(uint32_t setIdx, uint64_t &tick) {
    uint32_t wayIdx = 0; // Index of the line to be evicted
    uint32_t minReadAccess = std::numeric_limits<uint32_t>::max();
    uint32_t minWriteAccess = std::numeric_limits<uint32_t>::max();

    for (uint32_t i = 0; i < waySize; ++i) {
        tick += getCacheLatency() * 8; // Simulate latency

        uint32_t readCount  = cacheData[setIdx][i].readAccessCount;
        uint32_t writeCount = cacheData[setIdx][i].writeAccessCount;

        if (readCount < minReadAccess || 
           (readCount == minReadAccess && writeCount < minWriteAccess)) {
            minReadAccess = readCount;
            minWriteAccess = writeCount;
            wayIdx = i;
        }
    }

    return wayIdx; // Index of the selected cache line for eviction
}
uint32_t GenericCache:: BasicWriteAwareReplacement(uint32_t setIdx, uint64_t &tick) {

     uint32_t wayIdx = 0; // Index of the line to be evicted
    uint32_t minWriteAccess = std::numeric_limits<uint32_t>::max();
    uint32_t minReadAccess = std::numeric_limits<uint32_t>::max();

    // Iterate through all cache lines to find the candidate
    for (uint32_t i = 0; i < waySize; i++) {
        tick += getCacheLatency() * 8; // Simulate latency cost

        uint32_t writeAccess = cacheData[setIdx][i].writeAccessCount;
        uint32_t readAccess = cacheData[setIdx][i].readAccessCount;

        if (writeAccess < minWriteAccess || 
            (writeAccess == minWriteAccess && readAccess < minReadAccess)) {
            minWriteAccess = writeAccess;
            minReadAccess = readAccess;
            wayIdx = i;
        }
    }

    return wayIdx; // Return the index of the selected cache line for eviction
}
uint32_t GenericCache::FrequencyRecencyAwareReplacement(uint32_t setIdx, uint64_t &tick) {
  // uint32_t wayIdx = 0; // Index of the line to be evicted
  // double minScore = std::numeric_limits<double>::max();

  // const double alpha = 0.6;  // weight for write access
  // const double beta  = 0.4;  // weight for read access
  // const double gamma = 0.0;  // weight for recency (time since last access)

  // for (uint32_t i = 0; i < waySize; i++) {
  //     tick += getCacheLatency() * 8; // Simulate latency cost

  //     const uint32_t writeAccess = cacheData[setIdx][i].writeAccessCount;
  //     const uint32_t readAccess  = cacheData[setIdx][i].readAccessCount;
  //     const uint64_t lastAccess  = cacheData[setIdx][i].lastAccessed;
  //     const uint64_t recency     = tick - lastAccess;

  //     // Normalize to avoid overflow or skew
  //     double score = alpha * writeAccess + beta * readAccess + gamma * recency;

  //     if (score < minScore) {
  //         minScore = score;
  //         wayIdx = i;
  //     }
  //}
  // uint32_t wayIdx = 0;
  // double minScore = std::numeric_limits<double>::max();

  // const double alpha = 0.5; // weight for write access
  // const double beta  = 0.2; // weight for read access
  // const double gamma = 0.3; // weight for recency (normalized)

  // // First pass: find min and max lastAccess for normalization
  // uint64_t minAccessTick = std::numeric_limits<uint64_t>::max();
  // uint64_t maxAccessTick = 0;

  // for (uint32_t i = 0; i < waySize; i++) {
  //     minAccessTick = std::min(minAccessTick, cacheData[setIdx][i].lastAccessed);
  //     maxAccessTick = std::max(maxAccessTick, cacheData[setIdx][i].lastAccessed);
  // }

  // for (uint32_t i = 0; i < waySize; i++) {
  //     tick += getCacheLatency() * 8;

  //     const uint32_t writeAccess = cacheData[setIdx][i].writeAccessCount;
  //     const uint32_t readAccess  = cacheData[setIdx][i].readAccessCount;
  //     const uint64_t lastAccess  = cacheData[setIdx][i].lastAccessed;

  //     // Normalize recency: higher value = more stale
  //     double recency = (maxAccessTick == minAccessTick) ? 0.0
  //                      : static_cast<double>(maxAccessTick - lastAccess) / (maxAccessTick - minAccessTick);

  //     double score = alpha * writeAccess + beta * readAccess + gamma * recency;

  //     if (score < minScore) {
  //         minScore = score;
  //         wayIdx = i;
  //     }
  // }

  // return wayIdx;

   // Return the index of the selected cache line for eviction
   uint32_t wayIdx = 0;
   double minScore = std::numeric_limits<double>::max();

   const double alpha = 0.5; // weight for write access
   //const double beta  = 0.3; // weight for read access
   const double gamma = 0.5; // weight for recency rank

   // First: collect lastAccess values and their indices
   std::vector<std::pair<uint64_t, uint32_t>> accessTimes;
   for (uint32_t i = 0; i < waySize; i++) {
       accessTimes.emplace_back(cacheData[setIdx][i].lastAccessed, i);
   }

   // Sort based on lastAccess (ascending): least recently used first
   std::sort(accessTimes.begin(), accessTimes.end());

   // Assign normalized recency ranks in [0, 1]
   std::vector<double> recencyRank(waySize);
   for (uint32_t rank = 0; rank < waySize; ++rank) {
       uint32_t index = accessTimes[rank].second;
       recencyRank[index] = static_cast<double>(rank) / (waySize - 1);
   }

   for (uint32_t i = 0; i < waySize; i++) {
       tick += getCacheLatency() * 8;

       const uint32_t writeAccess = cacheData[setIdx][i].writeAccessCount;
       const uint32_t readAccess  = cacheData[setIdx][i].readAccessCount;
       double recency = recencyRank[i];

       //double score = alpha *( writeAccess + readAccess ) + beta * readAccess + gamma * recency;
  double score = alpha *( writeAccess + readAccess )  + gamma * recency;

       if (score < minScore) {
           minScore = score;
           wayIdx = i;
       }
   }

   return wayIdx;
}
uint32_t GenericCache:: BasicLRUReplacement(uint32_t setIdx, uint64_t &tick) {

  uint32_t wayIdx = 0; // Index of the line to be evicted
  uint64_t minLastAccessed = std::numeric_limits<uint64_t>::max(); // Smallest timestamp

  // Iterate through all cache lines to find the least recently used (LRU) one
  for (uint32_t i = 0; i < waySize; i++) {
      tick += getCacheLatency() * 8; // Increment tick for latency cost

      if (cacheData[setIdx][i].lastAccessed < minLastAccessed) {
          minLastAccessed = cacheData[setIdx][i].lastAccessed;
          wayIdx = i;
      }
  }

  return wayIdx; // Return the index of the LRU entry for eviction
}
uint32_t GenericCache:: LRUAccessBasedEviction(uint32_t setIdx, uint64_t &tick) {
  uint32_t wayIdx = 0; // Index of the line to be evicted
  uint64_t minAccessCount = std::numeric_limits<uint64_t>::max(); // Smallest access count
  bool foundClean = false;

  // Vector of all cache line indices sorted by LRU
  std::vector<uint32_t> sortedLRUIndices;

  // Collect and sort all cache lines by LRU (most LRU first)
  for (uint32_t i = 0; i < waySize; i++) {
      tick += getCacheLatency() * 8; // Increment tick for latency cost
      sortedLRUIndices.push_back(i); // Add all indices
  }

  // Sort indices by LRU (ascending `lastAccessed` means most LRU first)
  std::sort(sortedLRUIndices.begin(), sortedLRUIndices.end(), [&](uint32_t a, uint32_t b) {
      return cacheData[setIdx][a].lastAccessed < cacheData[setIdx][b].lastAccessed;
  });

  // Take the 100 most LRU elements
  std::vector<uint32_t> lruCandidates(sortedLRUIndices.begin(), 
                                      sortedLRUIndices.begin() + std::min(waySize, static_cast<uint32_t>(sortedLRUIndices.size())));

  // First pass: Find the clean entry with the least access count
  for (uint32_t candidate : lruCandidates) {
      if (!cacheData[setIdx][candidate].dirty) { // Clean entry
          if (cacheData[setIdx][candidate].accessCount < minAccessCount) {
              minAccessCount = cacheData[setIdx][candidate].accessCount;
              wayIdx = candidate;
              foundClean = true;
          }
      }
  }

  // If no clean entry was found, find the dirty entry with the least access count
  if (!foundClean) {
      minAccessCount = std::numeric_limits<uint64_t>::max(); // Reset min access count
      for (uint32_t candidate : lruCandidates) {
          if (cacheData[setIdx][candidate].dirty) { // Dirty entry
              if (cacheData[setIdx][candidate].accessCount < minAccessCount) {
                  minAccessCount = cacheData[setIdx][candidate].accessCount;
                  wayIdx = candidate;
              }
          }
      }
      caching.dirtyPagesEvicted++;
  } else {
      caching.cleanpagesEvicted++;
  }
  
  return wayIdx; // Return the selected index for eviction
}
uint32_t GenericCache:: optimalCleanEviction(uint32_t setIdx, uint64_t &tick) { uint32_t wayIdx = 0;
  uint64_t maxAccess = 0;
  uint64_t lpn = 0;
  for (auto it = optimalMap.begin(); it != optimalMap.end(); ) {
    auto &accessSequences = it->second.elements;

    while (!accessSequences.empty() && accessSequences.front() < static_cast<long long>(iclRequests)) {
        //std::cout << "Erasing front access: " << accessSequences.front() << " (less than " << iclRequests << ")\n";
        accessSequences.erase(accessSequences.begin());
    }

    // Update the size of the access sequence
    it->second.size = accessSequences.size();


    // If no future accesses remain, remove the entry from the map
    if (accessSequences.empty()) {
        //std::cout << "Removing Key: " << it->first << " (No future accesses remain)\n";
        it = optimalMap.erase(it);
    } else {
        ++it;
    }
}
  int32_t cleanWayIdx = -1;  // Track the farthest clean block
  uint64_t maxCleanAccess = 0;

  for (uint32_t i = 0; i < waySize; i++) {
      auto currentLPA = cacheData[setIdx][i].tag;
      tick += getCacheLatency() * 8;

      // Check if the current block exists in the optimalMap
      if (optimalMap.find(currentLPA) != optimalMap.end()) {
          auto &valuePair = optimalMap[currentLPA];

          if (valuePair.size == 1) {
              valuePair.elements.erase(valuePair.elements.begin());
              valuePair.size = valuePair.elements.size();
              return i; // Return if it's the only future access
          }

          if (!valuePair.elements.empty()) {
              uint64_t nextAccess = valuePair.elements.front();

              // If block is clean, track the farthest clean access
              if (!cacheData[setIdx][i].dirty) { 
                  if (nextAccess > maxCleanAccess) {
                      maxCleanAccess = nextAccess;
                      cleanWayIdx = i;
                  }
              }

              // Track the farthest overall (dirty or clean)
              if (nextAccess > maxAccess) {
                  maxAccess = nextAccess;
                  wayIdx = i;
                  lpn = currentLPA;
              }
          }
      } else {
          return i; // Evict immediately if block will never be used again
      }
  }

  // Prefer evicting the farthest clean block if available
  if (cleanWayIdx != -1) {
      wayIdx = cleanWayIdx;
  }

  // Update optimalMap
  if (optimalMap.find(lpn) != optimalMap.end()) {
      auto &valuePair = optimalMap[lpn];
      if (!valuePair.elements.empty()) {
          valuePair.elements.erase(valuePair.elements.begin());
          valuePair.size = valuePair.elements.size();
      }
  }

  return wayIdx;
}
uint32_t GenericCache::practicalOptimalReplacement(uint32_t setIdx, uint64_t &tick) {

   const uint64_t windowSize = (32*16384);  // Finite future lookahead
    uint32_t lruIdx = 0;
    uint64_t oldestTick = UINT64_MAX;

    int32_t candidateIdx = -1;   // Best optimal candidate within lookahead
    uint64_t maxAccess = 0;
    uint64_t candidateLPN = 0;

    if ((iclRequests % 500000) == 0) {
        printf("in optimal completed %lu requests\n", iclRequests);
    }

    for (uint32_t i = 0; i < waySize; i++) {
        auto &entry = cacheData[setIdx][i];
        auto currentLPA = entry.tag;
        tick += getCacheLatency() * 8;

        // Track LRU
        if (entry.lastAccessed < oldestTick) {
            oldestTick = entry.lastAccessed;
            lruIdx = i;
        }

        auto it = optimalMap.find(currentLPA);
        if (it != optimalMap.end()) {
            auto &valuePair = it->second;

            // Remove accesses that happened in the past
            while (!valuePair.elements.empty() && valuePair.elements.front() < static_cast<long long>(iclRequests)) {
                valuePair.elements.erase(valuePair.elements.begin());
            }

            valuePair.size = valuePair.elements.size();
             if (valuePair.size == 1) {
    //      std::cout<<"Element Dead "<<currentLPA<<" ICL "<<iclRequests<<"\n";
            valuePair.elements.erase(valuePair.elements.begin());
            valuePair.size = valuePair.elements.size();
            return i;
        }
            if (valuePair.elements.empty()) {
                optimalMap.erase(it);
                return i;  // No future use — safe to evict
            }

            uint64_t nextAccess = valuePair.elements.front();

            if (nextAccess <= iclRequests + windowSize) {
                // Access is within window — consider for optimal eviction
                if (nextAccess > maxAccess) {
                    maxAccess = nextAccess;
                    candidateIdx = i;
                    candidateLPN = currentLPA;
                    bypassStat.hotReadWrites[5]++;
                }
            } else {
                // Future access too far — not optimal
                bypassStat.hotReadWrites[4]++;
                auto &valuePair = optimalMap[currentLPA];
                if (!valuePair.elements.empty()) {
                    valuePair.elements.erase(valuePair.elements.begin());
                    valuePair.size = valuePair.elements.size();
                }
                return i;
            }

        } else {
            // Not in map — no known reuse — evict immediately
            return i;
        }
    }

    // Use best candidate from finite future
    if (candidateIdx != -1) {
        auto &valuePair = optimalMap[candidateLPN];
        if (!valuePair.elements.empty()) {
            valuePair.elements.erase(valuePair.elements.begin());
            valuePair.size = valuePair.elements.size();
        }
        return candidateIdx;
    }

    // Fallback to LRU
    return lruIdx;
}
uint32_t GenericCache:: optimalEviction(uint32_t setIdx, uint64_t &tick) {
    uint32_t wayIdx = 0;
if((iclRequests % 500000) == 0)
{
  printf(" in optimal completed %lu requests\n",iclRequests);
}

    uint64_t maxAccess = 0;
uint64_t lpn = 0;

for (uint32_t i = 0; i < waySize; i++) {
    auto currentLPA = cacheData[setIdx][i].tag;
    tick += getCacheLatency() * 8;

    // Check if the current page exists in the optimalMap
    auto it = optimalMap.find(currentLPA);
    if (it != optimalMap.end()) {
        auto &valuePair = it->second;
       // std::cout<<"Before LPN "<<currentLPA<< " Front "<<valuePair.elements.front()<<" Size "<<valuePair.elements.size()<<" ICL "<<iclRequests <<"\n";

        // Remove expired accesses (those that happened before the current request)
        while (!valuePair.elements.empty() && valuePair.elements.front() < static_cast<long long>(iclRequests)) {
            valuePair.elements.erase(valuePair.elements.begin());
        }
       // std::cout<<"Current LPN "<<currentLPA<< " Front "<<valuePair.elements.front()<<" Size "<<valuePair.elements.size()<<" ICL "<<iclRequests <<"\n";
        valuePair.size = valuePair.elements.size();

        // If no future accesses remain, this cache line can be evicted immediately
        

        // If only one future access remains, evict it immediately
        if (valuePair.size == 1) {
    //      std::cout<<"Element Dead "<<currentLPA<<" ICL "<<iclRequests<<"\n";
            valuePair.elements.erase(valuePair.elements.begin());
            valuePair.size = valuePair.elements.size();
            bypassStat.labler[0] = 1;
            bypassStat.labler[1] = currentLPA;
            return i;
        }
        if (valuePair.elements.empty()) {
            optimalMap.erase(it);
  //          printf("LPN %lu Line is empty ICLCount %lu\n",currentLPA,iclRequests);
           bypassStat.labler[0] = 1;
            bypassStat.labler[1] = currentLPA;
            return i;
        }
        // Track the farthest future access
        uint64_t nextAccess = valuePair.elements.front();
        if (nextAccess > maxAccess) {
            maxAccess = nextAccess;
            wayIdx = i;
            lpn = currentLPA;
        }
//********************************************************************************Change to make it optimalWith future limited knowledge 

/*if (!valuePair.elements.empty()) {
  uint64_t nextAccess = valuePair.elements.front();

  if (nextAccess <= (iclRequests + 1000)) {
      if (nextAccess > maxAccess) {
          maxAccess = nextAccess;
          wayIdx = i;
          lpn = currentLPA;
          bypassStat.hotReadWrites[5]++;
      }
  } else {
      // If all future accesses are too far, treat it like no useful future access
      bypassStat.hotReadWrites[4]++;
      return i;
  }
}*/
//************************************************************************************************************************************** */


    } else {
        // If the key is not in the optimalMap, evict it immediately
         bypassStat.labler[0] = 1;
          bypassStat.labler[1] = currentLPA;
        return i;
    }
}

// Remove the selected cache line's next access from optimalMap
//printf("\nSelected LPN %lu\n",lpn);
auto it = optimalMap.find(lpn);
    if (it != optimalMap.end()) {
        auto &valuePair = it->second;
        if (!valuePair.elements.empty()) {
            valuePair.elements.erase(valuePair.elements.begin());
            valuePair.size = valuePair.elements.size();
        }
    }
 bypassStat.labler[0] = 0; 
bypassStat.labler[1] = cacheData[setIdx][wayIdx].tag;
return wayIdx;
}

void GenericCache::print()
{
    printf("----------##############Contents of ActualCache######################--------\n");

for(uint32_t i=0;i<setSize;i++)
      {
       for (uint32_t j = 0; j < waySize; j++) {
        Line& line = cacheData[i][j];
long long int reusedistance = 0;
auto iter = addressDistanceMapForReuse.find(line.tag);
if(iter != addressDistanceMapForReuse.end())
{
  reusedistance = iter->second.reuseDistance;
}
        std::cout << "Line " << j << ": ";
        std::cout << "Tag: " << line.tag << ", Last Accessed: " << line.lastAccessed
                  << ", Inserted At: " << line.insertedAt << ", Dirty: " << line.dirty
                  << ", Valid: " << line.valid 
                  << ", AccessCount: "<<line.accessCount
                  << ", LoadedFromBlock: "<<line.loadedFromBlock
                  << ", Age: "<<line.age
                  << ", ReuseDistance: "<<reusedistance;
                
        // Print more information if needed...
        std::cout << std::endl;
         std::cout << std::endl;
      }
    }
}
void GenericCache::printEvictData()
{
  
  
  printf("-----Contents of evictionCache--------\n");
for (size_t row = 0; row < evictData.size(); ++row) {
    for (size_t col = 0; col < parallelIO; ++col) {
        Line** linePtr = evictData[row];
        
        if (linePtr && linePtr[col]) {
            Line* line = linePtr[col];
            std::cout << "Row: " << row << ", Col: " << col ;
            std::cout << " Tag: " << line->tag;
            std::cout << " Last Accessed: " << line->lastAccessed ;
            std::cout << " Inserted At: " << line->insertedAt ;
            std::cout << " Dirty: " << (line->dirty ? "true" : "false") ;
            std::cout << " Valid: " << (line->valid ? "true" : "false")<<endl ;
            //std::cout << " Block ID: " << line->bId << std::endl;
            //std::cout << "---------------------" << std::endl;
        }
    }
}

}

bool GenericCache:: writeVictimPagesToCache(Request &req,uint64_t &tick)
{
      pageWrittenToRam++;
  bool ret = false;
  uint64_t flash = tick;
  bool dirty = false;
  debugprint(LOG_ICL_GENERIC_CACHE,
             "WRITE | REQ %7u-%-4u | LCA %" PRIu64 " | SIZE %" PRIu64,
             req.reqID, req.reqSubID, req.range.slpn, req.length);

  FTL::Request reqInternal(lineCountInSuperPage, req);

  if (req.length <= lineSize) {
    dirty = true;
  }
  else {
    pFTL->write(reqInternal, flash);// direct write the the storage.
    
  }

  if (useWriteCaching) {
    uint32_t setIdx = calcSetIndex(req.range.slpn);// this will give it a set id where the write operation will take place.
    
    uint32_t wayIdx;
    wayIdx = getValidWay(req.range.slpn, tick);//  if the requested Address is in the cache;
    if (wayIdx != waySize) { // some space is avaiable in the cache to absorbe writes
      uint64_t arrived = tick;
      if (tick < cacheData[setIdx][wayIdx].insertedAt) {
        tick = cacheData[setIdx][wayIdx].insertedAt;
      }


      if(cacheData[setIdx][wayIdx].loadedFromBlock)
      {
        caching.pageHitInCacheAfterLoadedFromBlock++;
        reuseBlockMap[req.BlockId]++;
      }
      // TODO: TEMPORAL CODE
      // We should only show DRAM latency when cache become dirty
      if (dirty) {
        // Update last accessed time
        cacheData[setIdx][wayIdx].insertedAt = tick;
        cacheData[setIdx][wayIdx].lastAccessed = tick;
      }
      else {
        cacheData[setIdx][wayIdx].insertedAt = flash;
        cacheData[setIdx][wayIdx].lastAccessed = flash;
      }

      // Update last accessed time
      cacheData[setIdx][wayIdx].dirty = dirty;
      cacheData[setIdx][wayIdx].accessCount++;
     // cacheData[setIdx][wayIdx].loadedFromBlock=false;


      // DRAM access
      pDRAM->write(&cacheData[setIdx][wayIdx], req.length, tick);// cache hit and write
      caching.pageWriteHitsInMainCache++;
      debugprint(
          LOG_ICL_GENERIC_CACHE,
          "WRITE | Cache hit at (%u, %u) | %" PRIu64 " - %" PRIu64 " (%" PRIu64
          ")",
          setIdx, wayIdx, arrived, tick,
          tick - arrived);  // it indicates that the cache access was a hit
//printf("write ka pehla part\n");
//printf("writeHit for LPn %lu and ICL %ld\n",req.range.slpn,iclCount);
      ret = true;
    }// this was the cache overwrite type of operation
    else { 
    
      uint64_t arrived = tick;

      wayIdx = getEmptyWay(setIdx, tick);// get an empty way for the current code is ok.

      if (wayIdx != waySize) { // cache miss with cache line avaiable
        // Wait cache to be valid
        if (tick < cacheData[setIdx][wayIdx].insertedAt) {
          tick = cacheData[setIdx][wayIdx].insertedAt;
        }

        // TODO: TEMPORAL CODE
        // We should only show DRAM latency when cache become dirty
        if (dirty) {
          // Update last accessed time
          cacheData[setIdx][wayIdx].insertedAt = tick;
          cacheData[setIdx][wayIdx].lastAccessed = tick;
          //cacheData[setIdx][wayIdx].lastAccessed = (tick + caching.lastEvictedTick)/2;  //insert the data at the middle of the lru list
        }
        else {
          cacheData[setIdx][wayIdx].insertedAt = flash;
          cacheData[setIdx][wayIdx].lastAccessed = flash;
        }

        // Update last accessed time
        cacheData[setIdx][wayIdx].valid = true;
        cacheData[setIdx][wayIdx].dirty = dirty;
        cacheData[setIdx][wayIdx].tag = req.range.slpn;
        cacheData[setIdx][wayIdx].accessCount++;
        cacheData[setIdx][wayIdx].loadedFromBlock = true;

        // DRAM access
        pDRAM->write(&cacheData[setIdx][wayIdx], req.length, tick);
        caching.mainCacheWritesWithoutFlush++;
        ret = true;
      }
      // We have to flush
      else { //if way returned is equal to the size of the cache .
        uint32_t row, col;  // Variable for I/O position (IOFlag)
        uint32_t setToFlush = calcSetIndex(req.range.slpn);// code is ok


        for (setIdx = 0; setIdx < setSize; setIdx++) {
          for (wayIdx = 0; wayIdx < waySize; wayIdx++) {
            if (cacheData[setIdx][wayIdx].valid) {
              calcIOPosition(cacheData[setIdx][wayIdx].tag, row, col);// ok returns the value for row and colums
              evictData[row][col] = compareFunction(evictData[row][col],cacheData[setIdx] + wayIdx);

            }
          }
        }
            
        if (evictMode == MODE_SUPERPAGE) {
          uint32_t row, col;  // Variable for I/O position (IOFlag)

          for (row = 0; row < lineCountInSuperPage; row++) {
            for (col = 0; col < parallelIO - 1; col++) {
              evictData[row][col + 1] =
                  compareFunction(evictData[row][col], evictData[row][col + 1]);
              evictData[row][col] = nullptr;
            }
          }
        }

        // We must flush setToFlush set
        bool have = false;

        for (row = 0; row < lineCountInSuperPage; row++) {
          for (col = 0; col < parallelIO; col++) {
            if (evictData[row][col] && calcSetIndex(evictData[row][col]->tag) == setToFlush) {
              have = true;
            }
          }
        }

        // We don't have setToFlush
         Line *pLineToFlush = nullptr;
        if (!have) {// agr huma eviction k liye kuch nai mila 
         

          for (wayIdx = 0; wayIdx < waySize; wayIdx++) {
            if (cacheData[setToFlush][wayIdx].valid) {
              pLineToFlush =
                  compareFunction(pLineToFlush, cacheData[setToFlush] + wayIdx);
            }
          }

          if (pLineToFlush) {
            calcIOPosition(pLineToFlush->tag, row, col);

            evictData[row][col] = pLineToFlush;
          }
        }
   

        tick += getCacheLatency() * setSize * waySize * 8;

    
          doEvictionByGC=true; // this is set when we are doing eviction becuuse of GC
          //printf("EvictinDone by Gc \n");p
        evictCache(tick, true);//this is ok code no need 
 
        // Update cacheline of current request
        setIdx = setToFlush;
        wayIdx = getEmptyWay(setIdx, tick);

        if (wayIdx == waySize) {
          panic("Cache corrupted!");
        }

        // DRAM latency
        pDRAM->write(&cacheData[setIdx][wayIdx], req.length, tick);

        // Update cache data
        cacheData[setIdx][wayIdx].insertedAt = tick;
       cacheData[setIdx][wayIdx].lastAccessed = tick; //cacheData[setIdx][wayIdx].lastAccessed = (tick + caching.lastEvictedTick)/2;
        //cacheData[setIdx][wayIdx].lastAccessed = (tick + caching.lastEvictedTick)/2; // entered element is inserted at the middle of mru positition
        cacheData[setIdx][wayIdx].valid = true;
        cacheData[setIdx][wayIdx].dirty = true;
        cacheData[setIdx][wayIdx].tag = req.range.slpn;
        cacheData[setIdx][wayIdx].accessCount=1;
        cacheData[setIdx][wayIdx].loadedFromBlock = true;;
       // printf("in the start write done on the set after eviction: %u & Way %u\n",setIdx,wayIdx);
      }  // marks the end of the code when the cache is full and there is no way:
         // avaialabe to handle the write so eviction has to take place.

      debugprint(LOG_ICL_GENERIC_CACHE,
                 "WRITE | Cache miss at (%u, %u) | %" PRIu64 " - %" PRIu64
                 " (%" PRIu64 ")",
                 setIdx, wayIdx, arrived, tick, tick - arrived);
    }// this is part cache was full and the eviction takes place.
    tick += applyLatency(CPU::ICL__GENERIC_CACHE, CPU::WRITE);
  }
  else {
    if (dirty) {
      pFTL->write(reqInternal, tick);
    }
    else {
      tick = flash;
    }

    // TEMP: Disable DRAM calculation for prevent conflict
    pDRAM->setScheduling(false);

    pDRAM->read(nullptr, req.length, tick);

    pDRAM->setScheduling(true);
  }

  stat.request[1]++;//overall write requests

  if (ret) {
    stat.cache[1]++;//writerequsts that that updated the same value in the cache//write hit
  }
    caching.mainCachePageWriteRequest++;

  return ret;
}
bool GenericCache::pageEvictionIndication(uint64_t lpn)// this will tell us if the page is evicted by the GC or by Host,, it is populated in the EvictCache function.
{
  auto iter= pageEvictionIndicator.find(lpn);
  bool temp=false;
  if(iter !=pageEvictionIndicator.end())
  {
    temp = iter->second;
  }
  return temp;
}
bool GenericCache::pageEvictedByHost(uint64_t lpn)// this will tell us if the page is evicted by the GC or by Host,, it is populated in the EvictCache function.
{
  auto iter= pageEvictionIndicator.find(lpn);
  bool temp=true;
  if(iter !=pageEvictionIndicator.end())
  {
    temp = iter->second;
  }
  return temp;
}
uint32_t GenericCache::score_precdiction(double *input) {
    if (input[3] <= 11436.5) {
        if (input[0] <= 1.5) {
            if (input[1] <= 6660.5) {
                if (input[3] <= 5487.0) {
                    if (input[3] <= 411.5) {
                        return 1; // Class 1
                    } else {
                        return 1; // Class 1
                    }
                } else {
                    return 0; // Class 0
                }
            } else {
                if (input[3] <= 5472.5) {
                    if (input[2] <= 13769.5) {
                        return 0; // Class 0
                    } else {
                        return 0; // Class 0
                    }
                } else {
                    if (input[2] <= 14958.5) {
                        return 1; // Class 1
                    } else {
                        return 0; // Class 0
                    }
                }
            }
        } else {
            if (input[2] <= 6874.5) {
                if (input[0] <= 2.5) {
                    if (input[1] <= 36.5) {
                        return 0; // Class 0
                    } else {
                        return 0; // Class 0
                    }
                } else {
                    if (input[2] <= 1.2916650176048279) {
                        return 0; // Class 0
                    } else {
                        return 0; // Class 0
                    }
                }
            } else {
                if (input[1] <= 14266.0) {
                    if (input[3] <= 7582.0) {
                        return 0; // Class 0
                    } else {
                        return 1; // Class 1
                    }
                } else {
                    if (input[1] <= 14537.5) {
                        return 0; // Class 0
                    } else {
                        return 0; // Class 0
                    }
                }
            }
        }
    } else {
        if (input[0] <= 1.5) {
            if (input[2] <= 40414.0) {
                if (input[1] <= 21942.5) {
                    if (input[3] <= 17330.5) {
                        return 1; // Class 1
                    } else {
                        return 1; // Class 1
                    }
                } else {
                    if (input[3] <= 12763.5) {
                        return 1; // Class 1
                    } else {
                        return 0; // Class 0
                    }
                }
            } else {
                if (input[1] <= 40577.5) {
                    if (input[3] <= 17958.5) {
                        return 1; // Class 1
                    } else {
                        return 1; // Class 1
                    }
                } else {
                    if (input[3] <= 24974.5) {
                        return 1; // Class 1
                    } else {
                        return 1; // Class 1
                    }
                }
            }
        } else {
            if (input[3] <= 11759.0) {
                if (input[2] <= 8337.25) {
                    return 0; // Class 0
                } else {
                    return 1; // Class 1
                }
            } else {
                if (input[2] <= 10150.75) {
                    if (input[1] <= 18157.5) {
                        return 0; // Class 0
                    } else {
                        return 0; // Class 0
                    }
                } else {
                    if (input[1] <= 20403.0) {
                        return 1; // Class 1
                    } else {
                        return 0; // Class 0
                    }
                }
            }
        }
    }
}
void GenericCache:: createOptimalMapForBypassing(uint64_t lpn)
{
 // uniqueAddress.insert(lpn);
  if(optimalMapForUniqueAccess.find(lpn) != optimalMapForUniqueAccess.end()) // if the page is already accessed
  
  {
    auto iter = optimalMapForUniqueAccess[lpn].elements;
    if(!iter.empty()){
      //optimalMapForUniqueAccess[lpn].elements.push_back(computeReuseDistance(lpn,iclRequests) ); // append the distance 
      optimalMapForUniqueAccess[lpn].elements.push_back(computeSetWiseReuseDistance(lpn,iclRequests) );
      optimalMapForUniqueAccess[lpn].size = optimalMapForUniqueAccess[lpn].elements.size();
    }
   
  }
  else
  {
    //optimalMapForUniqueAccess[lpn].elements.push_back(computeReuseDistance(lpn,iclRequests)); // this is first time comming entry
    optimalMapForUniqueAccess[lpn].elements.push_back(computeSetWiseReuseDistance(lpn,iclRequests));
    optimalMapForUniqueAccess[lpn].size = optimalMapForUniqueAccess[lpn].elements.size();
  }
}
void GenericCache:: createOptimalMap(uint64_t lpn)
{
  if(CacheAccessMap.find(lpn) != CacheAccessMap.end()) // if the page is already accessed
  
  {
    auto iter = CacheAccessMap[lpn].elements;
    if(!iter.empty()){
    CacheAccessMap[lpn].elements.push_back(iclRequests ); // append the distance 
    CacheAccessMap[lpn].size = CacheAccessMap[lpn].elements.size();
    }
   
  }
  else
  {
      CacheAccessMap[lpn].elements.push_back(iclRequests); // this is first time comming entry
      CacheAccessMap[lpn].size = CacheAccessMap[lpn].elements.size();
  }
}
uint64_t GenericCache :: middleWayOfSet(uint64_t address)
{
  uint32_t setIdx = address % setSize;
  vector<uint64_t> accessTimes;

  // Collect lastAccessed values of all ways in the set
  for (uint32_t  i = 0; i < waySize; i++) {
      accessTimes.push_back(cacheData[setIdx][i].lastAccessed);
  }
  
  // Sort to find the middle element
  sort(accessTimes.begin(), accessTimes.end());
   return accessTimes[waySize / 2];
}
// True when cold-miss/hit
bool GenericCache::write(
    Request &req,
    uint64_t &tick) {  // this generic cache will handle the eviction and
                       // placement of requests in the cache
   
                      //  if((iclRequests % 100000) == 0)
                      //  {
                      //    printf("Completed Requests %lu\n",iclRequests);
                      //  }
  bool ret = false;
  uint64_t flash = tick;
  bool dirty = false;
  bool updatedinsertion = false;
  uint64_t medianAccessTime = 0;
   
 //printf("Incoming Write: %lu  IclCount %lu\n",req.range.slpn,iclCount);
//addressHistoryInCacheModule.push_back(req.range.slpn);
//addressHistoryInCacheModule.emplace_back(req.range.slpn, true);

// bool reuseDistanceFlag = false;
// long long rd = computeSetWiseReuseDistance(req.range.slpn ,iclRequests);
// if((rd > waySize))
// {
//   reuseDistanceFlag = true;
//   //std::cout<<" Address "<<req.range.slpn<<" RD "<<rd<<" Icl "<<iclRequests<<"\n";

// }
//std::exit(0);
 //
//   extractFeaturesForEvictionCandidated(req.range.slpn);
//   if(iclRequests > 50000 && iclRequests <=100000)
// {
// printFeaturesOnEviction(req.range.slpn);
// }

  

  //ReuseDistanceMapInCache[computeReuseDistance (req.range.slpn,iclRequests)]++;
  //createOptimalMapForBypassing(req.range.slpn);
//  writeCount[req.range.slpn]++;
 //deadEntriesTotal[req.range.slpn]++;
//  if((iclCount % waySize) == 0)
//  {
//   updateAgeOfEachWay();
//  }
 //printf("Incoming Write %lu Req %lu\n",req.range.slpn,iclCount);
iofeatures iorequest;
// if(evictionPolicyNumber!=1)
// {
//   createOptimalMap(req.range.slpn);
// }


  debugprint(LOG_ICL_GENERIC_CACHE,
             "WRITE | REQ %7u-%-4u | LCA %" PRIu64 " | SIZE %" PRIu64,
             req.reqID, req.reqSubID, req.range.slpn, req.length);

  FTL::Request reqInternal(lineCountInSuperPage, req);

  if (req.length <= lineSize) {
    dirty = true;
  }
  else {
    pFTL->write(reqInternal, flash);// direct write the the storage.
    
  }
 
//   else
// {
  if (useWriteCaching) {
    uint32_t setIdx = calcSetIndex(req.range.slpn);// this will give it a set id where the write operation will take place.
    
    uint32_t wayIdx;
    wayIdx = getValidWay(req.range.slpn, tick);//  if the requested Address is in the cache;
    if (wayIdx != waySize) { // some space is avaiable in the cache to absorbe writes
      uint64_t arrived = tick;
      if (tick < cacheData[setIdx][wayIdx].insertedAt) {
        tick = cacheData[setIdx][wayIdx].insertedAt;
      }


      if(cacheData[setIdx][wayIdx].loadedFromBlock)
      {
        caching.pageHitInCacheAfterLoadedFromBlock++;
        reuseBlockMap[req.BlockId]++;
      }
      // TODO: TEMPORAL CODE
      // We should only show DRAM latency when cache become dirty
      if (dirty) {
        // Update last accessed time
        cacheData[setIdx][wayIdx].insertedAt = tick;
        cacheData[setIdx][wayIdx].lastAccessed = tick;
      }
      else {
        cacheData[setIdx][wayIdx].insertedAt = flash;
        cacheData[setIdx][wayIdx].lastAccessed = flash;
      }
      //printf("LPN %lu WriteHit\n",req.range.slpn);
      if(optimalBypassing)
      {
        //printf(" write  \t");
        handleReuseTracking(req.range.slpn);
      }
      //handleReuseTracking(req.range.slpn);
      // Update last accessed time
      cacheData[setIdx][wayIdx].dirty = dirty;
      cacheData[setIdx][wayIdx].accessCount++;
      cacheData[setIdx][wayIdx].age = 0;
      cacheData[setIdx][wayIdx].loadedFromBlock = false;
      cacheData[setIdx][wayIdx].flag++;
      //cacheData[setIdx][wayIdx].secondChanceFlag = false;
      //cacheData[setIdx][wayIdx].secondChanceTick = 0;
      // if(cacheData[setIdx][wayIdx].secondChanceFlag)
      // {
      //   cacheData[setIdx][wayIdx].secondChanceFlag = false;
      // }
       cacheData[setIdx][wayIdx].writeAccessCount++;
      // DRAM access
      pDRAM->write(&cacheData[setIdx][wayIdx], req.length, tick);// cache hit and write
      caching.pageWriteHitsInMainCache++;
      debugprint(
          LOG_ICL_GENERIC_CACHE,
          "WRITE | Cache hit at (%u, %u) | %" PRIu64 " - %" PRIu64 " (%" PRIu64
          ")",
          setIdx, wayIdx, arrived, tick,
          tick - arrived);  // it indicates that the cache access was a hit

      ret = true;
    }// this was the cache overwrite type of operation
    else {  


if(cacheBypassing)
{
        bypassStat.totalWriteRequestsForBypassing++;
bool isDeadOracle = false;
     if(optimalDeadCheck(req.range.slpn))
             {
                bypassStat.optDeadPages++;
                bypassStat.optWriteDead++;
                isDeadOracle = true;
             }
      bool bypass = false;
      bool isDeadPred = false;
        bool predictionUsed = predictDeadOnArrival(req.range.slpn, bypass);
            isDeadPred = predictionUsed;
        if (!bypass) {
            // Proceed to insert into cache
        } else {
            // Skip cache insertion (dead-on-arrival)
            //bypassStat.writeBypassedRequest++;
        }
        if(isDeadPred && isDeadOracle) bypassStat.TP++;

// False Positive
if(isDeadPred && !isDeadOracle) bypassStat.FP++;

// False Negative
if(!isDeadPred && isDeadOracle) bypassStat.FN++;

// True Negative
if(!isDeadPred && !isDeadOracle) bypassStat.TN++;
if(predictionUsed)
{
  //globalBypassFlag = true;
  //printf("DeadPredictedAddress %lu\n", req.range.slpn);
 // bypassStat.truePredictionByPredictor++;
 bypassStat.writeBypassedRequest++;
  if(optimalDeadCheck(req.range.slpn))
             {
                bypassStat.truePredictionByPredictor++;
                bypassStat.trueWritePredictionDead++;
             }
}


// True Positive


      //   if(optimalBypassing)
      //   {
      //       if(returnOptimalBypassing(req.range.slpn,true))
      //       {
      //         bypassStat.writeBypassedRequest++;
      //       }
            
      //   }
      //   else
      //   {
      // //   bool optimalBypassREsult = false;
      //   bool WSResultForBypassing = false;
      //     if(returnOptimalBypassing(req.range.slpn,true) )
      //     {
      //        optimalBypassREsult = true;
            
      //     }
          
      //     if(!ifAddressInSetLruQueue(req.range.slpn,true)) // the address is prent int he set queue it means this page is frequenty being accesses
      //    //if(optimalBypassREsult)
      //   {
      //     bypassStat.writeBypassedRequest++;
      //    medianAccessTime = middleWayOfSet(req.range.slpn);
      //   updatedinsertion = true;
      //   //WSResultForBypassing = true;
      //     //updatedinsertion = false;
      //     // pFTL->write(reqInternal,tick);
      //     // return ret; 
      //   }
      //   else
      //   {
      //     // this part can be helpful in the promotion or the insertion policies
      //   // medianAccessTime = middleWayOfSet(req.range.slpn);
      //   //   updatedinsertion = true;
      //   //****************************************************** */
      // //   medianAccessTime = middleWayOfSet(req.range.slpn);
      // //   if (bypassStat.hotReadWrites[6] <= 31) {
      // //     updatedinsertion = false;;
      // // } else {
      // //   updatedinsertion = true;; 
      // // }
      //  //****************************************************** */
      //   }
      //   if(optimalBypassREsult && WSResultForBypassing)
      //     {
      //         bypassStat.optimalVsWSCorrectness[1]++;
      //     }
        //}
}
//  bypassStat.totalWriteRequestsForBypassing++;
// //if(CheckAndinsertAddress(req.range.slpn))
// if(reuseDistanceFlag)
// //if(optimalDeadCheck(req.range.slpn))
//  {
//    bypassStat.writeBypassedRequest++;
//  }
      // if(globalBypassFlag) // bypass the all all the requests which has not been recalled lately
      // {
      //    bypassStat.writeBypassedRequest++;
      //    medianAccessTime = middleWayOfSet(req.range.slpn);
      //   updatedinsertion = true;
      // }
      uint64_t arrived = tick;

      wayIdx = getEmptyWay(setIdx, tick);// get an empty way for the current code is ok.

      if (wayIdx != waySize) { // cache miss with cache line avaiable
        // Wait cache to be valid
        if (tick < cacheData[setIdx][wayIdx].insertedAt) {
          tick = cacheData[setIdx][wayIdx].insertedAt;
        }

        // TODO: TEMPORAL CODE
        // We should only show DRAM latency when cache become dirty
        if (dirty) {
          // Update last accessed time
          cacheData[setIdx][wayIdx].insertedAt = tick;
          //cacheData[setIdx][wayIdx].lastAccessed = tick;
          if (updatedinsertion)
          {
            cacheData[setIdx][wayIdx].lastAccessed = medianAccessTime;
          }
          else
          {
            cacheData[setIdx][wayIdx].lastAccessed = tick;
          }

        }
        else {
          cacheData[setIdx][wayIdx].insertedAt = flash;
          cacheData[setIdx][wayIdx].lastAccessed = flash;
        }

        // Update last accessed time
        cacheData[setIdx][wayIdx].valid = true;
        cacheData[setIdx][wayIdx].dirty = dirty;
        cacheData[setIdx][wayIdx].tag = req.range.slpn;
        cacheData[setIdx][wayIdx].accessCount++;
         cacheData[setIdx][wayIdx].writeAccessCount++;
        cacheData[setIdx][wayIdx].loadedFromBlock = false;

        // DRAM access
        pDRAM->write(&cacheData[setIdx][wayIdx], req.length, tick);
        caching.mainCacheWritesWithoutFlush++;
        ret = true;
      }
      // We have to flush
      else { //if way returned is equal to the size of the cache .
        uint32_t row, col;  // Variable for I/O position (IOFlag)
        uint32_t setToFlush = calcSetIndex(req.range.slpn);// code is ok

           //uint64_t beginAt = tick;
          //uint32_t wayToFlush = 0;
         //printf("Before Eviction OPTMAP is\n");
         //displayOptmap();
         if(!updateEviction){
        for (setIdx = 0; setIdx < setSize; setIdx++) {
          for (wayIdx = 0; wayIdx < waySize; wayIdx++) {
            if (cacheData[setIdx][wayIdx].valid) {
              calcIOPosition(cacheData[setIdx][wayIdx].tag, row, col);// ok returns the value for row and colums
             evictData[row][col] = compareFunction(evictData[row][col],cacheData[setIdx] + wayIdx);

            }
             
             //wayToFlush = evictFunction(setIdx, tick);
           //calcIOPosition(cacheData[setIdx][wayIdx].tag, row, col);
            //evictData[row][col] = cacheData[setIdx] + wayIdx;
          }
          //  wayIdx = evictFunction(setIdx, tick);
          // calcIOPosition(cacheData[setIdx][wayIdx].tag, row, col);
          //  evictData[row][col] = cacheData[setIdx] + wayIdx;
          //  wayToFlush = wayIdx;
           
        
        }
      }
        else{
        uint64_t beginAt = tick;
        setIdx = setToFlush;
        wayIdx = getEmptyWay(setIdx, beginAt);// this portion is also ok..
       //printf("Empty way returned %u lpn %lu\n",wayIdx,lca);
          /*#################################################################*/
          
          if (wayIdx == waySize) {
          //wayIdx = optimalEviction(setIdx, beginAt);  // optimal policy
         //wayIdx = BasicLRUReplacement(setIdx,beginAt);
          //EvictionReuseBucket[setIdx]++;
          //wayIdx = optimalCleanEviction(setIdx,beginAt);
            //wayIdx = LRUAccessBasedEviction(setIdx,beginAt);
          //wayIdx = LRUAccessBasedEvictionUpdateWithTick(setIdx,beginAt); // this is lru WSR
            //wayIdx = ReUseDistanceBasedEviction(setIdx,beginAt); // this i have used in the leastAccessBasedCleanFirstthenDirty
            //wayIdx = ReUseDistanceBasedEvictionAgeAndAccessCount(setIdx,beginAt);
          //if (cacheData[setIdx][wayIdx].dirty) {// yeha dirty ho ya na ho cache se evict karana zarori hai
            // We need to evict data before write
            switch (evictionPolicyNumber) {
              case 1:
              wayIdx = optimalEviction(setIdx, beginAt); 
             // wayIdx = practicalOptimalReplacement(setIdx, beginAt); 
                  break;
              case 2:
              wayIdx = BasicLRUReplacement(setIdx,beginAt);
                  break;
              case 3:
              wayIdx = LRUAccessBasedEvictionUpdateWithTick(setIdx,beginAt,true);
                  break;
             case 4:
              wayIdx = LRUWSR(setIdx,beginAt);
              //std::cout<<"Way returned "<<wayIdx<<"\n";
                  break;
              case 5:
              wayIdx = CFLRUReplacement(setIdx,beginAt);
                  break;
                case 6:
              wayIdx = BasicWriteAwareReplacement(setIdx,beginAt);
                  break;
                case 7:
              wayIdx = BasicAccessCountReplacement(setIdx,beginAt);
                  break;
                  case 8:
              wayIdx = BasicReadPriorityReplacement(setIdx,beginAt);
                  break;
                  case 9:
                  wayIdx = FrequencyRecencyAwareReplacement(setIdx,beginAt);
                      break;
              default:
                  std::cerr << "Error: Invalid eviction policy number!\n";
                  break;
          }
            calcIOPosition(cacheData[setIdx][wayIdx].tag, row, col);
            evictData[row][col] = cacheData[setIdx] + wayIdx;
                     
                      //evictFlag = true;

          }
      //   }
      }
        //printf("WayId Returned %u\n", wayIdx);
            //printf("JustBeforeEvictions\n");
            //printEvictData();

        if (evictMode == MODE_SUPERPAGE) {
          uint32_t row, col;  // Variable for I/O position (IOFlag)

          for (row = 0; row < lineCountInSuperPage; row++) {
            for (col = 0; col < parallelIO - 1; col++) {
              evictData[row][col + 1] =
                  compareFunction(evictData[row][col], evictData[row][col + 1]);
              evictData[row][col] = nullptr;
            }
          }
        }

        // We must flush setToFlush set
        bool have = false;

        for (row = 0; row < lineCountInSuperPage; row++) {
          for (col = 0; col < parallelIO; col++) {
            if (evictData[row][col] && calcSetIndex(evictData[row][col]->tag) == setToFlush) {
              have = true;
            }
          }
        }

        // We don't have setToFlush
         
        if (!have) {// agr huma eviction k liye kuch nai mila 
         
                Line *pLineToFlush = nullptr;
          for (wayIdx = 0; wayIdx < waySize; wayIdx++) {
            if (cacheData[setToFlush][wayIdx].valid) {
              pLineToFlush =
                  compareFunction(pLineToFlush, cacheData[setToFlush] + wayIdx);
            }
          }

          if (pLineToFlush) {
            calcIOPosition(pLineToFlush->tag, row, col);

            evictData[row][col] = pLineToFlush;
          }
        }
   

        tick += getCacheLatency() * setSize * waySize * 8;

    
          doEvictionByGC = false;
          lastWriteToFTLTick = tick;
        evictCache(tick, true);//this is ok code no need 
 
        // Update cacheline of current request
        setIdx = setToFlush;
        wayIdx = getEmptyWay(setIdx, tick);
        //wayIdx = wayToFlush;
        if (wayIdx == waySize) {
          panic("Cache corrupted!");
        }

        
        //if(tick < cacheData[setIdx][wayIdx].lastAccessed)
          //{
            //printf("tick Modified from %lu to %lu\n", tick,cacheData[setIdx][wayIdx].lastAccessed);
            //tick = cacheData[setIdx][wayIdx].lastAccessed;
          //}
        // DRAM latency
        pDRAM->write(&cacheData[setIdx][wayIdx], req.length, tick);

        // Update cache data
        cacheData[setIdx][wayIdx].insertedAt = tick;
        //cacheData[setIdx][wayIdx].lastAccessed = tick;
        if (updatedinsertion)
        {
          cacheData[setIdx][wayIdx].lastAccessed = medianAccessTime;
        }
        else
        {
          cacheData[setIdx][wayIdx].lastAccessed = tick;
        }
        cacheData[setIdx][wayIdx].valid = true;
        cacheData[setIdx][wayIdx].dirty = true;
        cacheData[setIdx][wayIdx].tag = req.range.slpn;
        cacheData[setIdx][wayIdx].accessCount=1;
         cacheData[setIdx][wayIdx].writeAccessCount = 1;;
        cacheData[setIdx][wayIdx].loadedFromBlock = false;
      
       // printf("in the start write done on the set after eviction: %u & Way %u\n",setIdx,wayIdx);
      }  // marks the end of the code when the cache is full and there is no way:
         // avaialabe to handle the write so eviction has to take place.
        
      debugprint(LOG_ICL_GENERIC_CACHE,
                 "WRITE | Cache miss at (%u, %u) | %" PRIu64 " - %" PRIu64
                 " (%" PRIu64 ")",
                 setIdx, wayIdx, arrived, tick, tick - arrived);
    }// this is part cache was full and the eviction takes place.
    tick += applyLatency(CPU::ICL__GENERIC_CACHE, CPU::WRITE);
  }
  else {
    if (dirty) {
      pFTL->write(reqInternal, tick);
    }
    else {
      tick = flash;
    }

    // TEMP: Disable DRAM calculation for prevent conflict
    pDRAM->setScheduling(false);

    pDRAM->read(nullptr, req.length, tick);

    pDRAM->setScheduling(true);
  }
   // }
  stat.request[1]++;//overall write requests

  if (ret) {
    stat.cache[1]++;//writerequsts that that updated the same value in the cache//write hit
  }
   
//print();
// getMlPrediction(req.range.slpn, true);
// handleICLRequestMapForErases(req.range.slpn);
caching.mainCachePageWriteRequest++;
  return ret;
}
void GenericCache :: handleMLCodeGeneration()
{
        // Step 1: Call the Python script to generate the C code
        // Open a file for writing
        std::string filename = externalFileName;
    size_t lastSlash = filename.find_last_of("/\\");
    if (lastSlash != std::string::npos) {
        filename = filename.substr(lastSlash + 1); // Extract filename
    }
       std::string fullFilePath = "/home/waqar/MLCache/";
       std::string IntermediateFile = "/home/waqar/MLCache/HM_intermediateFiles/";
       fullFilePath += filename;
       IntermediateFile += std::to_string(caching.fileIndex++) + "_" + filename;;
    
        std::cout<<"\n Handling the IO"<<endl;
    std::ofstream outFile(fullFilePath);
    std::ofstream intermeidateFilePointer(IntermediateFile);
    
    if (!outFile) {
        std::cerr << "Error opening file for writing" << std::endl;
        return;
    }
     if (!intermeidateFilePointer) {
        std::cerr << "Error opening file for writing intermeidateFilePointer" << std::endl;
        return;
    }

    // Copy the global queue to a temporary queue to preserve the original
    printf("QueueSize %ld \n",labeledRequestQueue.size() );
    std::queue<iofeatures> tempQueue = labeledRequestQueue;

    // Iterate through the temporary queue
    while (!tempQueue.empty()) {
        iofeatures features = tempQueue.front();
        tempQueue.pop();
          if(features.label)
          {
            caching.labelCount[1]++;
          }
          else
          {
            caching.labelCount[0]++;
          }
        // Write the fields to the fileq
        outFile << features.lpa <<","
                << features.frequency << ","
                << features.recency << ","
                << features.periodValue << ","
                << features.distance << ","
                << features.accessCount << ","
                << features.AccessSize << ","
                << features.label << std::endl;
        intermeidateFilePointer << features.lpa <<","
                << features.frequency << ","
                << features.recency << ","
                << features.periodValue << ","
                << features.distance << ","
                << features.accessCount << ","
                << features.AccessSize << ","
                << features.label << std::endl;
    }

    // Close the file
    outFile.close();
    intermeidateFilePointer.close();

}
bool GenericCache::writeBlockToCache( // write block data to GhostCache.
    Request &req,
    uint64_t &tick) {  // this generic cache will handle the eviction and
                       // placement of requests in the cache
                       dirtyStatusCounter++;
  bool ret = false;
  uint64_t flash = tick;
  bool dirty = false;
  debugprint(LOG_ICL_GENERIC_CACHE,
             "WRITE | REQ %7u-%-4u | LCA %" PRIu64 " | SIZE %" PRIu64,
             req.reqID, req.reqSubID, req.range.slpn, req.length);
  FTL::Request reqInternal(lineCountInSuperPage, req);
       
  if (req.length <=lineSize) {
    dirty = true;
  }
  

  if (useWriteCaching) {
    uint32_t setIdx = calcSetIndex(req.range.slpn);// this will give it a set id where the write operation will take place.
    
    uint32_t wayIdx;

    wayIdx = getNewValidWay(req.range.slpn, tick);// A way which is valid and the lca == equal to the tag of that way means cache hit
    if (wayIdx != ghostWaySize) { // some space is avaiable in the cache to absorbe writes
      uint64_t arrived = tick;
      // Wait cache to be valid
      if (tick < ghostCacheData[setIdx][wayIdx].insertedAt) {
        tick = ghostCacheData[setIdx][wayIdx].insertedAt;
      }

      // TODO: TEMPORAL CODE
      // We should only show DRAM latency when cache become dirty
      if (dirty) {
        // Update last accessed time
        ghostCacheData[setIdx][wayIdx].insertedAt = tick;
        ghostCacheData[setIdx][wayIdx].lastAccessed = tick;
      }
      else {
        ghostCacheData[setIdx][wayIdx].insertedAt = flash;
        ghostCacheData[setIdx][wayIdx].lastAccessed = flash;
      }

      // Update last accessed time
      ghostCacheData[setIdx][wayIdx].dirty = dirty;

      // DRAM access
      pDRAM->write(&ghostCacheData[setIdx][wayIdx], req.length, tick);// cache hit and write
        //printf("write done on the set: %u & Way %u\n",setIdx,wayIdx);

        
      debugprint(
          LOG_ICL_GENERIC_CACHE,
          "WRITE | Cache hit at (%u, %u) | %" PRIu64 " - %" PRIu64 " (%" PRIu64
          ")",
          setIdx, wayIdx, arrived, tick,
          tick - arrived);  // it indicates that the cache access was a hit
          ghostCache.ghostCachepageWriteHits++;
      ret = true;
    }// this was the cache overwrite type of operation
    else {  
      uint64_t arrived = tick;
      wayIdx = getGhostEmptyWay(setIdx, tick);// get an empty way for the current code is ok.
      if (wayIdx != ghostWaySize) { // cache is not full
        // Wait cache to be valid
        if (tick < ghostCacheData[setIdx][wayIdx].insertedAt) {
          tick = ghostCacheData[setIdx][wayIdx].insertedAt;
        }

        // TODO: TEMPORAL CODE
        // We should only show DRAM latency when cache become dirty
        if (dirty) {
          // Update last accessed time
          ghostCacheData[setIdx][wayIdx].insertedAt = tick;
          ghostCacheData[setIdx][wayIdx].lastAccessed = tick;
        }
        else {
          ghostCacheData[setIdx][wayIdx].insertedAt = flash;
          ghostCacheData[setIdx][wayIdx].lastAccessed = flash;
        }

        // Update last accessed time
        ghostCacheData[setIdx][wayIdx].valid = true;
        ghostCacheData[setIdx][wayIdx].dirty = dirty;
        ghostCacheData[setIdx][wayIdx].tag = req.range.slpn;

        // DRAM access
        pDRAM->write(&ghostCacheData[setIdx][wayIdx], req.length, tick);
                //printf("write done on the set: %u & Way %u\n",setIdx,wayIdx);
            ghostCache.ghostCacheWritesWithoutFlush++;
        ret = true;
      }
      // We have to flush
      else {// when the cache is already full
        uint32_t row, col;  // Variable for I/O position (IOFlag)////// **************************************from here we have to do flushing*********************
        uint32_t setToFlush = calcSetIndex(req.range.slpn);// calculate the setId of the set to be flushed

        //printf("Incoming write is here %lu\n",req.range.slpn);
        for (setIdx = 0; setIdx < setSize; setIdx++) {//this 
          for (wayIdx = 0; wayIdx < ghostWaySize; wayIdx++) {
            if (ghostCacheData[setIdx][wayIdx].valid) {
              calcIOPosition(ghostCacheData[setIdx][wayIdx].tag, row, col);// ok returns the value for row and colums
              ghostEvictData[row][col] = compareFunction(ghostEvictData[row][col], ghostCacheData[setIdx] + wayIdx);//determine which cache lines should be evicted
                                                   // printf("Evicted way ID: %u\n", wayIdx);                                   
                                                   
            }
          }
        }

        if (evictMode == MODE_SUPERPAGE) {
          uint32_t row, col;  // Variable for I/O position (IOFlag)
      //  printf("Evict mode enabled\n");
          for (row = 0; row < lineCountInSuperPage; row++) {
            for (col = 0; col < parallelIO - 1; col++) {
              ghostEvictData[row][col + 1] =compareFunction(ghostEvictData[row][col], ghostEvictData[row][col + 1]);   
              ghostEvictData[row][col] = nullptr;
            }
          }
        }

        // We must flush setToFlush set
        bool have = false;

        for (row = 0; row < lineCountInSuperPage; row++) {
          for (col = 0; col < parallelIO; col++) {
            if (ghostEvictData[row][col] && calcSetIndex(ghostEvictData[row][col]->tag) == setToFlush) {
              have = true;
            }
          }
        }

        // We don't have setToFlush
         Line *pLineToFlush = nullptr;
        if (!have) {
         

          for (wayIdx = 0; wayIdx < ghostWaySize; wayIdx++) {
            if (ghostCacheData[setToFlush][wayIdx].valid) {
              pLineToFlush =compareFunction(pLineToFlush, ghostCacheData[setToFlush] + wayIdx);
            }
          }

          if (pLineToFlush) {
            calcIOPosition(pLineToFlush->tag, row, col);

            ghostEvictData[row][col] = pLineToFlush;// evict data to flush
          }
        }
           
        tick += getCacheLatency() * setSize * ghostWaySize * 8;
        ghostEviction(tick, true);

        setIdx = setToFlush;
        wayIdx = getGhostEmptyWay(setIdx, tick);

        if (wayIdx == ghostWaySize) {
          panic("Cache corrupted!");
        }

        // DRAM latency
        pDRAM->write(&ghostCacheData[setIdx][wayIdx], req.length, tick);

        // Update cache data
        ghostCacheData[setIdx][wayIdx].insertedAt = tick;
        ghostCacheData[setIdx][wayIdx].lastAccessed = tick;
        ghostCacheData[setIdx][wayIdx].valid = true;
        ghostCacheData[setIdx][wayIdx].dirty = true;
        ghostCacheData[setIdx][wayIdx].tag = req.range.slpn;
        
      }  // marks the end of the code when the cache is full and there is no way
         // avaialabe to handle the write so eviction has to take place.

      debugprint(LOG_ICL_GENERIC_CACHE,
                 "WRITE | Cache miss at (%u, %u) | %" PRIu64 " - %" PRIu64
                 " (%" PRIu64 ")",
                 setIdx, wayIdx, arrived, tick, tick - arrived);
    } //Here i have removed the cachePart where we were checking the cache first 

    tick += applyLatency(CPU::ICL__GENERIC_CACHE, CPU::WRITE);
  }
  else {// this is used only if cache is not used for writing
    if (dirty) {
     // pFTL->write(reqInternal, tick);
    }
    else {
      tick = flash;
    }

    // TEMP: Disable DRAM calculation for prevent conflict
    
    pDRAM->setScheduling(false);

    pDRAM->read(nullptr, req.length, tick);

    pDRAM->setScheduling(true);
  }

  stat.request[1]++;

  if (ret) {
    stat.cache[1]++; //writerequest that updated the same value in the cache //overwrite
  }

    ghostCache.ghostCachePageWriteRequest++;
   // printf("Request Written to Cache \n");
  return ret;
}

bool GenericCache:: writeForCachedGC( Request &req, uint64_t &tick){
  // printf("IncomingWrite: %lu Tick: %ld\n",req.range.slpn,tick);
      
  bool ret = false;
  uint64_t flash = tick;
  bool dirty = false;
  debugprint(LOG_ICL_GENERIC_CACHE,
             "WRITE | REQ %7u-%-4u | LCA %" PRIu64 " | SIZE %" PRIu64,
             req.reqID, req.reqSubID, req.range.slpn, req.length);

  FTL::Request reqInternal(lineCountInSuperPage, req);

  if (req.length <= lineSize) {
    dirty = true;
  }
  else {
    pFTL->write(reqInternal, flash);// direct write the the storage.
    
  }

  if (useWriteCaching) {
    uint32_t setIdx = calcSetIndex(req.range.slpn);// this will give it a set id where the write operation will take place.
    
    uint32_t wayIdx;
    wayIdx = getValidWay(req.range.slpn, tick);// geting a valid way
    if (wayIdx != waySize) { // some space is avaiable in the cache to absorbe writes
      uint64_t arrived = tick;
      if (tick < cacheData[setIdx][wayIdx].insertedAt) {
        tick = cacheData[setIdx][wayIdx].insertedAt;
      }

      // TODO: TEMPORAL CODE
      // We should only show DRAM latency when cache become dirty
      if (dirty) {
        // Update last accessed time
        cacheData[setIdx][wayIdx].insertedAt = tick;
        cacheData[setIdx][wayIdx].lastAccessed = tick;
      }
      else {
        cacheData[setIdx][wayIdx].insertedAt = flash;
        cacheData[setIdx][wayIdx].lastAccessed = flash;
      }

      // Update last accessed time
      cacheData[setIdx][wayIdx].dirty = dirty;
      cacheData[setIdx][wayIdx].accessCount++;
      cacheData[setIdx][wayIdx].loadedFromBlock=req.loadedFromBlock;
      // DRAM access
      pDRAM->write(&cacheData[setIdx][wayIdx], req.length, tick);// cache hit and write
      //movePageFromGhostToCacheWrites++;
      caching.pageWriteHitsInMainCache++;
      debugprint(
          LOG_ICL_GENERIC_CACHE,
          "WRITE | Cache hit at (%u, %u) | %" PRIu64 " - %" PRIu64 " (%" PRIu64
          ")",
          setIdx, wayIdx, arrived, tick,
          tick - arrived);  
      ret = true;
    }
    else {  // when the cache miss occurs and there is an empty way to handle
      uint64_t arrived = tick;
      uint64_t returnedWayFromGhostCache= getNewValidWay(req.range.slpn,tick); //search in ghostCache
      if(returnedWayFromGhostCache != ghostWaySize)
      {
            updateGhostCacheForWrites(setIdx,returnedWayFromGhostCache,tick);
            ghostCache.pagesMovedFromGhostCacheWrites++;
            ret = true;
            //return ret;
      }
      else
      {
      wayIdx = getEmptyWay(setIdx, tick);// get an empty way for the current code is ok.

      if (wayIdx != waySize) { // cache miss with cache line avaiable
        // Wait cache to be valid
        if (tick < cacheData[setIdx][wayIdx].insertedAt) {
          tick = cacheData[setIdx][wayIdx].insertedAt;
        }

        // TODO: TEMPORAL CODE
        // We should only show DRAM latency when cache become dirty            
        if (dirty) {
          // Update last accessed time
          cacheData[setIdx][wayIdx].insertedAt = tick;
          cacheData[setIdx][wayIdx].lastAccessed = tick;
        }
        else {
          cacheData[setIdx][wayIdx].insertedAt = flash;
          cacheData[setIdx][wayIdx].lastAccessed = flash;
        }

        // Update last accessed time
        cacheData[setIdx][wayIdx].valid = true;
        cacheData[setIdx][wayIdx].dirty = dirty;
        cacheData[setIdx][wayIdx].tag = req.range.slpn;
        cacheData[setIdx][wayIdx].accessCount++;
        cacheData[setIdx][wayIdx].loadedFromBlock=false;;

        // DRAM access
        pDRAM->write(&cacheData[setIdx][wayIdx], req.length, tick);
        caching.mainCacheWritesWithoutFlush++;
        ret = true;
      }
      // We have to flush
      else { //if way returned is equal to the size of the cache .
        uint32_t row, col;  // Variable for I/O position (IOFlag)
        uint32_t setToFlush = calcSetIndex(req.range.slpn);// code is ok


        for (setIdx = 0; setIdx < setSize; setIdx++) {
          for (wayIdx = 0; wayIdx < waySize; wayIdx++) {
            if (cacheData[setIdx][wayIdx].valid) {
              calcIOPosition(cacheData[setIdx][wayIdx].tag, row, col);// ok returns the value for row and colums
              evictData[row][col] = compareFunction(evictData[row][col],cacheData[setIdx] + wayIdx);

            }
          }
        }
            //printf("JustBeforeEvictions\n");
            //printEvictData();

        if (evictMode == MODE_SUPERPAGE) {
          uint32_t row, col;  // Variable for I/O position (IOFlag)

          for (row = 0; row < lineCountInSuperPage; row++) {
            for (col = 0; col < parallelIO - 1; col++) {
              evictData[row][col + 1] =
                  compareFunction(evictData[row][col], evictData[row][col + 1]);
              evictData[row][col] = nullptr;
            }
          }
        }

        // We must flush setToFlush set
        bool have = false;

        for (row = 0; row < lineCountInSuperPage; row++) {
          for (col = 0; col < parallelIO; col++) {
            if (evictData[row][col] && calcSetIndex(evictData[row][col]->tag) == setToFlush) {
              have = true;
            }
          }
        }

        // We don't have setToFlush
         Line *pLineToFlush = nullptr;
        if (!have) {// agr huma eviction k liye kuch nai mila 
         

          for (wayIdx = 0; wayIdx < waySize; wayIdx++) {
            if (cacheData[setToFlush][wayIdx].valid) {
              pLineToFlush =
                  compareFunction(pLineToFlush, cacheData[setToFlush] + wayIdx);
            }
          }

          if (pLineToFlush) {
            calcIOPosition(pLineToFlush->tag, row, col);

            evictData[row][col] = pLineToFlush;
          }
        }
   

        tick += getCacheLatency() * setSize * waySize * 8;

    
 
        evictCache(tick, true);//this is ok code no need 
 
        // Update cacheline of current request
        setIdx = setToFlush;
        wayIdx = getEmptyWay(setIdx, tick);

        if (wayIdx == waySize) {
          panic("Cache corrupted!");
        }

        // DRAM latency
        pDRAM->write(&cacheData[setIdx][wayIdx], req.length, tick);

        // Update cache data
        cacheData[setIdx][wayIdx].insertedAt = tick;
        cacheData[setIdx][wayIdx].lastAccessed = tick;
        cacheData[setIdx][wayIdx].valid = true;
        cacheData[setIdx][wayIdx].dirty = true;
        cacheData[setIdx][wayIdx].tag = req.range.slpn;
        cacheData[setIdx][wayIdx].accessCount=1;
        cacheData[setIdx][wayIdx].loadedFromBlock=false;;
       // printf("in the start write done on the set after eviction: %u & Way %u\n",setIdx,wayIdx);
      }  
      debugprint(LOG_ICL_GENERIC_CACHE,
                 "WRITE | Cache miss at (%u, %u) | %" PRIu64 " - %" PRIu64
                 " (%" PRIu64 ")",
                 setIdx, wayIdx, arrived, tick, tick - arrived);
    }// elsepart of the ghostpart;
    }// this is part cache was full and the eviction takes place.
    tick += applyLatency(CPU::ICL__GENERIC_CACHE, CPU::WRITE);
  }
  else {
    if (dirty) {
      pFTL->write(reqInternal, tick);
    }
    else {
      tick = flash;
    }

    // TEMP: Disable DRAM calculation for prevent conflict
    pDRAM->setScheduling(false);

    pDRAM->read(nullptr, req.length, tick);

    pDRAM->setScheduling(true);
  }

  stat.request[1]++;//overall write requests

  if (ret) {
    stat.cache[1]++;//writerequsts that that updated the same value in the cache//write hit
  }

     // print();
//printf("Written %lu at %lu\n",req.range.slpn,tick);
caching.mainCachePageWriteRequest++;
  return ret;

    }
    
    void GenericCache::printIncommingRequest(Request &request)
    {
        std::cout << "reqID: " << request.reqID << ", reqSubID: " << request.reqSubID << ", offset: " << request.offset << ", length: " << request.length <<" LPN:"<<request.range.slpn<<endl;;

    }
bool GenericCache::readForCachedGc(Request &req, uint64_t &tick){
  bool ret = false;
  //printf("Incoming Read: %lu Tick: %ld\n",req.range.slpn,tick);

  debugprint(LOG_ICL_GENERIC_CACHE,
             "READ  | REQ %7u-%-4u | LCA %" PRIu64 " | SIZE %" PRIu64,
             req.reqID, req.reqSubID, req.range.slpn, req.length);
//printf("The ICL Count %ld\n",iclCount);
  if (useReadCaching) {
    uint32_t setIdx = calcSetIndex(req.range.slpn);// this is ok..getting the actual set Id
    uint32_t wayIdx;
    uint64_t arrived = tick;

    if (useReadPrefetch) {
      checkSequential(req, readDetect);
    }

    wayIdx = getValidWay(req.range.slpn, tick);//this is ok// this will give the way number where from we have to read.
    // Do we have valid data?
    if (wayIdx != waySize) {// if read hit..
      uint64_t tickBackup = tick;

      // Wait cache to be valid
      if (tick < cacheData[setIdx][wayIdx].insertedAt) {
        tick = cacheData[setIdx][wayIdx].insertedAt;
      }

      // Update last accessed time
      cacheData[setIdx][wayIdx].lastAccessed = tick;
      cacheData[setIdx][wayIdx].accessCount++;

      // DRAM access
      pDRAM->read(&cacheData[setIdx][wayIdx], req.length, tick);// 

      debugprint(LOG_ICL_GENERIC_CACHE,
                 "READ  | Cache hit at (%u, %u) | %" PRIu64 " - %" PRIu64
                 " (%" PRIu64 ")",
                 setIdx, wayIdx, arrived, tick, tick - arrived);

      ret = true; //return true if the read is found in the cache;
      caching.pageReadHitsInMainCache++;

      // Do we need to prefetch data?
      if (useReadPrefetch && req.range.slpn == prefetchTrigger) {
        debugprint(LOG_ICL_GENERIC_CACHE, "READ  | Prefetch triggered");

        req.range.slpn = lastPrefetched;

        // Backup tick
        arrived = tick;
        tick = tickBackup;
        //movePageFromGhostToCacheReads++;
        //caching.pageReadHitsInMainCache++;
        goto ICL_GENERIC_CACHE_READ;// this is for prefetching the data.
      }/// this is read portion ok with respect to me..
    }
    // We should read data from NVM
    else {  // if it is not present in the cache then read from nvm and place in the Ram with some empty slot.
    ICL_GENERIC_CACHE_READ:
      FTL::Request reqInternal(lineCountInSuperPage, req);
      std::vector<std::pair<uint64_t, uint64_t>> readList;
      uint32_t row, col;  // Variable for I/O position (IOFlag)
      uint64_t dramAt;
      uint64_t beginLCA, endLCA;
      uint64_t beginAt, finishedAt = tick;

         uint32_t ghostWayReturned= getNewValidWay(reqInternal.lpn,tick);
         beginAt = tick;
         if(ghostWayReturned != ghostWaySize) // way is present in the ghostCache
         {
          updateGhostCacheForReads(setIdx,ghostWayReturned,beginAt);
          //movePageFromGhostToCacheReads++;
          ghostCache.pagesMovedFromGhostCacheReads++; // ghost cache read hits
              ret = true;
         }
        else
        {
        if (readDetect.enabled) {
        // TEMP: Disable DRAM calculation for prevent conflict
        pDRAM->setScheduling(false);

        if (!ret) {
          debugprint(LOG_ICL_GENERIC_CACHE, "READ  | Read ahead triggered");
        }

        beginLCA = req.range.slpn;

        // If super-page is disabled, just read all pages from all planes
        if (prefetchMode == MODE_ALL || !bSuperPage) {
          endLCA = beginLCA + lineCountInMaxIO;
          prefetchTrigger = beginLCA + lineCountInMaxIO / 2;
        }
        else {
          endLCA = beginLCA + lineCountInSuperPage;
          prefetchTrigger = beginLCA + lineCountInSuperPage / 2;
        }

        lastPrefetched = endLCA;
      }
      else {
        beginLCA = req.range.slpn;
        endLCA = beginLCA + 1;
      }
      for (uint64_t lca = beginLCA; lca < endLCA; lca++) {
        beginAt = tick;

        // Check cache
        if (getValidWay(lca, beginAt) != waySize) {
          continue;
        }

  
        // Find way to write data read from NVM
        setIdx = calcSetIndex(lca);
        wayIdx = getEmptyWay(setIdx, beginAt);// this portion is also ok..
       //printf("Empty way returned %u lpn %lu\n",wayIdx,lca);
          /*#################################################################*/
          if (wayIdx == waySize) {
          wayIdx = evictFunction(setIdx, beginAt);

          //if (cacheData[setIdx][wayIdx].dirty) {
            // We need to evict data before write
            calcIOPosition(cacheData[setIdx][wayIdx].tag, row, col);
            evictData[row][col] = cacheData[setIdx] + wayIdx;
                      evictCache(tick);

          //}
        }
        cacheData[setIdx][wayIdx].insertedAt = beginAt;
        cacheData[setIdx][wayIdx].lastAccessed = beginAt;
        cacheData[setIdx][wayIdx].valid = true;
        cacheData[setIdx][wayIdx].dirty = false;

        readList.push_back({lca, ((uint64_t)setIdx << 32) | wayIdx});// this is the IO i have to read from the flash
        //printf("Rad list is crated witht he size %ld\n",readList.size());

        finishedAt = MAX(finishedAt, beginAt);

      }

      tick = finishedAt;

      evictCache(tick);

      for (auto &iter : readList) {
        Line *pLine = &cacheData[iter.second >> 32][iter.second & 0xFFFFFFFF];

        // Read data
        reqInternal.lpn = iter.first / lineCountInSuperPage;// ok
        reqInternal.ioFlag.reset();
        reqInternal.ioFlag.set(iter.first % lineCountInSuperPage);

          // Ignore cache metadata access
        
        pFTL->read(reqInternal, beginAt);// this is the data to be read from the block.

        dramAt = pLine->insertedAt;
        pDRAM->write(pLine, lineSize, dramAt);

        // Set cache data
        beginAt = MAX(beginAt, dramAt);

        pLine->insertedAt = beginAt;
        pLine->lastAccessed = beginAt;
        pLine->tag = iter.first;
        pLine->valid=true;// this is the updated version.
            //pageisPresentInSSD=false;
                
        pLine->accessCount=1;

        if (pLine->tag == req.range.slpn) {
          finishedAt = beginAt;
        }
            //printf(" after Read Internal\n");
     
        block_index= -1;
        debugprint(LOG_ICL_GENERIC_CACHE,
                   "READ  | Cache miss at (%u, %u) | %" PRIu64 " - %" PRIu64
                   " (%" PRIu64 ")",
                   iter.second >> 32, iter.second & 0xFFFFFFFF, tick, beginAt,
                   beginAt - tick);
  }
    

      tick = finishedAt;

      if (readDetect.enabled) {
        if (ret) {
          // This request was prefetch
          debugprint(LOG_ICL_GENERIC_CACHE, "READ  | Prefetch done");

          // Restore tick
          tick = arrived;
        }
        else {
          debugprint(LOG_ICL_GENERIC_CACHE, "READ  | Read ahead done");
        }

        // TEMP: Restore
        pDRAM->setScheduling(true);
      }
    }
  }

    tick += applyLatency(CPU::ICL__GENERIC_CACHE, CPU::READ);
  }//if reading cache used or not
  else {
    FTL::Request reqInternal(lineCountInSuperPage, req);
        
    pDRAM->write(nullptr, req.length, tick);

    pFTL->read(reqInternal, tick);//this is 
  }
 

  stat.request[0]++; // overall number of ICL Read Requests

  if (ret) {
    stat.cache[0]++; // read hit
  }
  caching.mainCachePageReadRequest++;
  return ret;

}

void GenericCache:: displayEvictLines()
{
  printf("Contents of evictLines-------\n");
  for (const auto& line : evictLines) {
        std::cout << "Tag: " << line.tag << ", Last Accessed: " << line.lastAccessed
                  << ", Inserted At: " << line.insertedAt << ", Dirty: " << line.dirty
                  << ", Valid: " << line.valid << ", bId: " << line.bId << std::endl;
    }

}
void GenericCache :: computeCacheAccessAtEnd()
{

}
void GenericCache :: computerCDF()
{
  /*long long totalReusedAccesses = 0;
  std::vector<std::pair<uint64_t, long long int>> sortedReuseDistances;

  // Collect valid reuse distances (ignore -1)
  for (const auto& entry : ReuseDistanceMapInCache) {
      if (entry.first != (uint64_t)-1) { // Exclude first-time accesses
          totalReusedAccesses += entry.second;
          sortedReuseDistances.push_back(entry);
      }
  }

  // Sort reuse distances in ascending order
  std::sort(sortedReuseDistances.begin(), sortedReuseDistances.end());

  // Compute and print CDF
  long long cumulativeSum = 0;
  std::cout << "Cumulative Distribution Function (CDF):\n";
  for (const auto& entry : sortedReuseDistances) {
      cumulativeSum += entry.second;
      double cdf = (double)cumulativeSum / totalReusedAccesses;
      std::cout << "Reuse Distance: " << entry.first << " -> CDF: " << cdf << std::endl;
  }*/
  long long totalReusedAccesses = 0;
  std::map<uint64_t, long long> reuseBins; // Stores reuse distance bins

  // Predefined bins
  std::vector<uint64_t> binRanges = {10, 50, 100, 200, 500, 2000, 10000, 20000, 50000, 100000,INT_MAX}; 

  // Collect reuse distances into bins (ignore -1)
  for (const auto& entry : ReuseDistanceMapInCache) {
      if (entry.first != (uint64_t)-1) { // Exclude first-time accesses
          totalReusedAccesses += entry.second;
          for (uint64_t bin : binRanges) {
              if (entry.first <= bin) {
                  reuseBins[bin] += entry.second;
                  break;
              }
          }
      }
  }

  // Compute and print CDF
  long long cumulativeSum = 0;
  std::cout << "\n=== Cumulative Distribution Function (CDF) ===\n";
  for (int bin : binRanges) {
      cumulativeSum += reuseBins[bin];
      double cdf = (double)cumulativeSum / totalReusedAccesses;
      std::cout << "Reuse Distance ≤ " << bin << " -> CDF: " << cdf << std::endl;
  }
}
long long GenericCache::computeSetWiseReuseDistance(uint64_t address, uint64_t sequenceNumber) {
  const uint64_t setIndex = address % setSize;
  
  // References to per-set data
  auto& activeSet = activeAddressesPerSet[setIndex];
  auto& lastAccessSet = lastAccessPerSet[setIndex];

  long long reuseDistance = -1;

  // If we've seen this address in this set before
  if (lastAccessSet.find(address) != lastAccessSet.end()) {
      uint64_t prevIndex = lastAccessSet[address];
      auto it = activeSet.upper_bound(prevIndex);
      reuseDistance = std::distance(it, activeSet.end());
  }

  // Remove previous access entry from the active set
  if (lastAccessSet.find(address) != lastAccessSet.end()) {
      activeSet.erase(lastAccessSet[address]);
  }

  // Add current access
  activeSet.insert(sequenceNumber);
  lastAccessSet[address] = sequenceNumber;

  return reuseDistance;
}
long long GenericCache :: computeReuseDistance(uint64_t address, uint64_t sequenceNumber)
{

  // long long int reuseDistance = -1; // Default if first access

  // if (lastAccess.find(address) != lastAccess.end()) { // If seen before
  //     uint64_t prevIndex = lastAccess[address];

  //     // Count unique addresses between accesses
  //     unordered_set<uint64_t> tempSet;
  //     for (auto it = lastAccess.begin(); it != lastAccess.end(); it++) {
  //         if (it->second > prevIndex && it->second < sequenceNumber) {
  //             tempSet.insert(it->first);
  //         }
  //     }
  //     reuseDistance = tempSet.size();

  // }

  // // Update last access index
  // lastAccess[address] = sequenceNumber;
// //printf("ReuseDistance %lld Req %lu\n",reuseDistance,iclRequests);
//   return reuseDistance; // Returns -1 if first access, otherwise reuse distance
  long long reuseDistance = -1; // Default if first access

    if (lastAccess.find(address) != lastAccess.end()) { // If seen before
        uint64_t prevIndex = lastAccess[address];
        auto start = activeAddresses.upper_bound(prevIndex);
        reuseDistance = distance(start, activeAddresses.end());
    }
    
    // Remove previous occurrence of the address if it exists
    activeAddresses.erase(lastAccess[address]);
    
    // Insert the new occurrence in active addresses
    activeAddresses.insert(sequenceNumber);
    
    // Update last access index
    lastAccess[address] = sequenceNumber;
   // std::cout<<" ReuseDistance "<<reuseDistance<<" "<<iclRequests<<"\n";
    return reuseDistance; // Returns -1 if first access, otherwise reuse distance

}
long long GenericCache :: computeReuseDistanceEfficient(uint64_t address, uint64_t sequenceNumber)
{

  long long reuseDistance = -1; // Default if first access

  if (lastAccess.find(address) != lastAccess.end()) { // If seen before
      uint64_t prevIndex = lastAccess[address];

      // Count unique addresses in the range (prevIndex, sequenceNumber)
      auto it = activeAddresses2.lower_bound(prevIndex);
      reuseDistance = std::distance(it, activeAddresses2.lower_bound(sequenceNumber));
  }

  // Update last access index and active addresses
  lastAccess[address] = sequenceNumber;
  //activeAddresses2[sequenceNumber] = address;

  // printf("ReuseDistance %lld Req %lu\n", reuseDistance, sequenceNumber);
  return reuseDistance;

}
bool GenericCache:: ifAddressInSetLruQueue(uint64_t address, bool readorWrite) // if page is present it return true, if it is not present it returns false meaning to bypass
{
     
     size_t setIndex = address % setSize;  // Compute set index
    std::deque<uint64_t>& lruQueue = lruQueues[setIndex];  // Get LRU queue for this set
bypassStat.rTQRequests++;
// if(bypassStat.rTQRequests % 200000 == 0)
// {
//   double hitRate = (bypassStat.rTQRequests > 0) ? 
//                          static_cast<double>(bypassStat.rTQHits) / bypassStat.rTQRequests : 0.0;
//         printf("RTQ HitRate after %u requests: %.6f (%u hits / %u requests)\n",
//                bypassStat.rTQRequests, hitRate, bypassStat.rTQHits, bypassStat.rTQRequests);
// }
    // Search for the address in the LRU queue
    auto it = std::find(lruQueue.begin(), lruQueue.end(), address);

    if (it != lruQueue.end()) {  // if the address is in the queue
      size_t position = std::distance(lruQueue.begin(), it); // Get the index
        // std::cout << "Address " << address << " found at position " << position 
        //           << " in LRU queue of set " << setIndex << "\n";
        bypassStat.hotReadWrites[6] = position;
        //  uint64_t erasedAddress = *it; // Store the value to be erased
        // //  std::cout << "Address " << address << " found at position " << position 
        // //            << " in LRU queue of set " <<  bypassStat.hotReadWrites[6] << "\n";
        //  std::cout << "Erasing address " << erasedAddress << " at position " << position 
        //       << " in LRU Req " << iclRequests << "\n";
        lruQueue.erase(it);  // Remove from old position
        //printf("WS_NoBypass --- LPN %lu is recenct Nobyass\n",address);
        // if(readorWrite)
        // {
        //     printf("WS_WriteNoBypass --- LPN %lu is recenct Nobyass\n",address);
        // }
        // else
        // {
        //   printf("WS_ReadNoBypass --- LPN %lu is recenct Nobyass\n",address);
        // }
        bypassStat.rTQHits++;
        return true;  // Address was found in the cache
    }

    // Address not found, insert it at MRU position
    if (lruQueue.size() >= (waySize/RTQDenominator)) {  // If full, evict LRU (front of the queue) // modified on 1 may 2025
    // auto evictedItem = lruQueue.front();  // Save the front item
    // std::cout << "Evicting from LRU queue: " << evictedItem << std::endl;
        lruQueue.pop_front();
    }
if(!readorWrite) // if read only
{
  lruQueue.push_back(address); 
 // printf("RTQ in %lu Req %lu RTQSize %ld\n",address,iclRequests,lruQueue.size());
}
     // Insert at MRU position
     //printf("WS_Bypass --- LPN %lu Bypassed \n",address);
    //  uint64_t lastAccessSequence = 0;
    //  auto iter = lastAccess.find(address);
    //  if(iter !=lastAccess.end())
    //  {
    //     lastAccessSequence = iter->second;
    //  }
      //  if(readorWrite)
      // {
      //       printf("WS_WriteBypass --- LPN %lu is LastAccess %lu diff %lu ICLCount %lu\n",address,lastAccessSequence,iclRequests - lastAccessSequence,iclRequests);
      //   }
      //   else
      //   {
      //     printf("WS_ReadBypass --- LPN %lu is LastAccess %lu diff %lu ICLCount %lu\n",address,lastAccessSequence,iclRequests - lastAccessSequence,iclRequests);
      //   }
       // lastAccess[address] = iclRequests;
    return false;  // Address was not found
}

bool GenericCache:: returnOptimalBypassing(uint64_t address,bool isWrite) // if true then write else read
{
 //#######################################################################################

  auto it = inputOptimalMapForUniqueAddress.find(address);
  if (it == inputOptimalMapForUniqueAddress.end()) {
      // Address not found
      bypassStat.byPassClassifier[0]++; // elementNotFound
      // if(isWrite)
      // {
      //   printf("OPT_WriteBypass -- LPN %lu NotFound\n",address);
      // }
      // else
      // {
      //   printf("OPT_ReadBypass -- LPN %lu NotFound\n",address);
      // }
      
      return true;
  }

  ValueVectorPair& data = it->second;

  if (data.elements.size() == 1) {
      bypassStat.byPassClassifier[1]++; // deadpage
      if (isWrite) {
          bypassStat.byPassClassifier[5]++;
      } else {
          bypassStat.byPassClassifier[6]++;
      }
      
      //printf("OPT_Bypass -- LPN %lu Dead Element %lld\n",address,data.elements[0]);
      // if(isWrite)
      // {
      //   printf("OPT_WriteBypass -- LPN %lu Dead Element %lld\n",address,data.elements[0]);
      // }
      // else
      // {
      //   printf("OPT_ReadBypass -- LPN %lu Dead Element %lld\n",address,data.elements[0]);
      // }
      return true;
  }

  if (data.elements.size() < 2) {
    //printf("OPT_Bypass -- LPN %lu notEngouthSpace\n",address);
    //  if(isWrite)
    //   {
    //     printf("OPT_WriteBypass -- LPN %lu notEngouthSpace\n",address);
    //   }
    //   else
    //   {
    //     printf("OPT_ReadBypass -- LPN %lu notEngouthSpace\n",address);
    //   }
      return true; // Not enough reuse info → bypass
  }

  long long reuseDistance = data.elements[0];
 // std::cout<<" LPN "<<address<<" Distance "<<reuseDistance<<" Size "<<data.elements.size()<<" ICLCount "<<iclRequests<<"\n";
  // Check for dead page marked by -1
  if (reuseDistance == -1) {
      bypassStat.byPassClassifier[1]++; // deadpage again
      if (isWrite) {
          bypassStat.byPassClassifier[5]++;
      } else {
          bypassStat.byPassClassifier[6]++;
      }

      // Clean up and return
      data.elements.erase(data.elements.begin());
      data.size = data.elements.size();
      if (data.elements.empty()) {
          inputOptimalMapForUniqueAddress.erase(it);
      }
      //printf("OPT_Bypass -- LPN %lu FirstTime %lld bypass \n",address, reuseDistance);
      // if(isWrite)
      // {
      //   printf("OPT_WriteBypass -- LPN %lu FirstTime %lld bypass \n",address, reuseDistance);
      // }
      // else
      // {
      //   printf("OPT_ReadBypass -- LPN %lu FirstTime %lld bypass \n",address, reuseDistance);
      // }
     
      return true;
  }

  // Remove the front element to prepare for next access
  data.elements.erase(data.elements.begin());
  data.size = data.elements.size();

  if (data.size == 1) {
      bypassStat.byPassClassifier[2]++; // only one left now
  }

  if (data.elements.empty()) {
      inputOptimalMapForUniqueAddress.erase(it); // Cleanup
  }

  if (reuseDistance > (waySize)) {
      bypassStat.byPassClassifier[3]++; // reuse distance more than associativity
      if (isWrite) {
          bypassStat.byPassClassifier[7]++;
      } else {
          bypassStat.byPassClassifier[8]++;
      }
     // printf("OPT_Bypass -- LPN %lu ReuseDistance %llu  dataSize %ld \n",address, reuseDistance,data.elements.size());
    //  if(isWrite)
    //   {
    //     printf("OPT_WriteBypass -- LPN %lu ReuseDistance %llu  dataSize %ld \n",address, reuseDistance,data.elements.size());
    //   }
    //   else
    //   {
    //     printf("OPT_ReadBypass -- LPN %lu ReuseDistance %llu  dataSize %ld \n",address, reuseDistance,data.elements.size());
    //   }
     
      return true;
  } else {
      bypassStat.byPassClassifier[4]++; // should be kept in cache
     //printf("OPT_NoBypass -- LPN %lu ReuseDistance %llu  dataSize %ld \n",address, reuseDistance,data.elements.size());
      // if(isWrite)
      // {
      //   printf("OPT_WriteNoBypass -- LPN %lu ReuseDistance %llu  dataSize %ld \n",address, reuseDistance,data.elements.size());
      // }
      // else
      // {
      //   printf("OPT_ReadNoBypass --LPN %lu ReuseDistance %llu  dataSize %ld \n",address, reuseDistance,data.elements.size());
      // }
     
      if(reuseDistance >= waySize/2)
      {
           bypassStat.hotReadWrites[6] = 50;
      }
      else{
        bypassStat.hotReadWrites[6] = 10;
      }
      return false;
  }
}
size_t GenericCache::optimalDeadCheck(uint64_t address) {
  auto it = optimalMap.find(address);
  if (it == optimalMap.end()) 
  {
        return 1;
  }

  ValueVectorPair& data = it->second;

  if (data.size == 1) {
      // Optional: log before erasing
      return 1;
      }
      else
      {
        return 0;
      }
  //  else if(data.size > 10) {
  //   return 3;
  //  }
  //  else
  //  {
  //     // Unexpected: nothing to erase
  //     // std::cerr << "Warning: Reuse vector empty for address: " << address << "\n";
  //     return 2;
  // }
}
void GenericCache::handleReuseTracking(uint64_t address) {
  
  auto it = inputOptimalMapForUniqueAddress.find(address);
  if (it == inputOptimalMapForUniqueAddress.end()) return;

  ValueVectorPair& data = it->second;

  if (!data.elements.empty()) {
      // Optional: log before erasing
       //std::cout << "Trimming: " << address << " reuse = " << data.elements[0] << " Size "<< data.elements.size()<<"\n";
      data.elements.erase(data.elements.begin());
      data.size = data.elements.size();
      if (data.elements.empty()) {
          inputOptimalMapForUniqueAddress.erase(it);
      }
  } else {
      // Unexpected: nothing to erase
      // std::cerr << "Warning: Reuse vector empty for address: " << address << "\n";
  }
}
void GenericCache::handleICLRequestMapForErases(uint64_t address) {
  auto it = optimalMap.find(address);
  if (it == optimalMap.end()) return;

  ValueVectorPair& data = it->second;

  if (!data.elements.empty()) {
      // Optional: log before erasing
       //std::cout << "Trimming: " << address << " reuse = " << data.elements[0] << " Size "<< data.elements.size()<<"\n";
      data.elements.erase(data.elements.begin());
      data.size = data.elements.size();
      if (data.elements.empty()) {
          optimalMap.erase(it);
      }
  } else {
      // Unexpected: nothing to erase
      // std::cerr << "Warning: Reuse vector empty for address: " << address << "\n";
  }
}

void GenericCache:: displayGhostCache()
{
   printf("--Contents of ActualCache--------\n");

for(uint32_t i=0;i<setSize;i++)
      {
       for (uint32_t j = 0; j < ghostWaySize; j++) {
        Line& line = ghostCacheData[i][j];

        std::cout << "Line " << j << ": ";
        std::cout << "Tag: " << line.tag << ", Last Accessed: " << line.lastAccessed
                  << ", Inserted At: " << line.insertedAt << ", Dirty: " << line.dirty
                  << ", Valid: " << line.valid 
                  << ", AccessCount: "<<line.accessCount
                  << ", LoadedFromBlock: "<<line.loadedFromBlock;
        // Print more information if needed...
        std::cout << std::endl;
         std::cout << std::endl;
      }
    }
}



void GenericCache:: EvictedLinesToFTl(uint64_t &tick)
{
  FTL::Request reqInternal(lineCountInSuperPage);
  liner=lineCountInSuperPage;
  uint64_t beginAt;
  uint64_t finishedAt = tick;
  uint64_t time_access=0;
  //int p=0;
  getin=true;
  getin2=false;
 // int ioTosend=0;
 //displayEvictLines();
 if(evictLines.size() <16) return;
  for (auto it = evictLines.begin(); it != evictLines.end();) {
  beginAt=tick;
 //if(ioTosend++ > 25)return;
    const auto& line = *it;
       SimpleSSD::ICL::Line dummyLine = line; // Copy the line to a dummy variable
            it = evictLines.erase(it);
            reqInternal.ioFlag.reset();
        reqInternal.ioFlag.set(0);
            
    if (dummyLine.dirty && dummyLine.valid) {
     
      
      reqInternal.lpn=dummyLine.tag;
       if(tick>time_access)
       {
             logical_check=true;
             time_access=tick;
         // printf(" eviction Id: %d Tag: %lu dirty %d  Size %ld IOCount %ld GCCount %d\n", p++,line.tag,line.dirty,evictLines.size(),myIoCount,gcCounter);
               pFTL->DecachePage(reqInternal.lpn);
             pFTL->write(reqInternal, beginAt);
             
              
            //writeInternal(EvictedRequest, tick,true);
                        
            
       }
     
            //break;
            //newFTLRequest(dummyLine.tag,beginAt);
            //writeInternal(Request &req, uint64_t &tick)
            //finishedAt = MAX(finishedAt, tick);
            
        
        //internal++;
    } 
    else
    {
           pFTL->DecachePage(reqInternal.lpn);
    }
    
     finishedAt = MAX(finishedAt, beginAt);
   tick += applyLatency(CPU::FTL__PAGE_MAPPING, CPU::WRITE);
   printf("done with eviction of LPN %lu\n",reqInternal.lpn);
   //if(ioTosend++ >20)break;
}

            //  printf("Eviction cache size size is after Removal##################### %ld\n",evictLines.size());
            getin=false;
            getin2=true;
              evictLines.clear();

}

// True when flushed
void GenericCache::flush(LPNRange &range, uint64_t &tick) {
 //printf("I wanted to check if the page has reached here or not\n");
  if (useReadCaching || useWriteCaching) {
    uint64_t ftlTick = tick;
    uint64_t finishedAt = tick;
    FTL::Request reqInternal(lineCountInSuperPage);

    for (uint32_t setIdx = 0; setIdx < setSize; setIdx++) {
      for (uint32_t wayIdx = 0; wayIdx < waySize; wayIdx++) {
        Line &line = cacheData[setIdx][wayIdx];

        tick += getCacheLatency() * 8;

        if (line.tag >= range.slpn && line.tag < range.slpn + range.nlp) {
          if (line.dirty) {
            reqInternal.lpn = line.tag / lineCountInSuperPage;
            reqInternal.ioFlag.set(line.tag % lineCountInSuperPage);

            ftlTick = tick;
            pFTL->write(reqInternal, ftlTick);
            finishedAt = MAX(finishedAt, ftlTick);
          }

          line.valid = false;;
        }
      }
    }

    tick = MAX(tick, finishedAt);;
    tick += applyLatency(CPU::ICL__GENERIC_CACHE, CPU::FLUSH);
  }
}

// True when hit
void GenericCache::trim(LPNRange &range, uint64_t &tick) {
  if (useReadCaching || useWriteCaching) {
    uint64_t ftlTick = tick;
    uint64_t finishedAt = tick;
    FTL::Request reqInternal(lineCountInSuperPage);

    for (uint32_t setIdx = 0; setIdx < setSize; setIdx++) {
      for (uint32_t wayIdx = 0; wayIdx < waySize; wayIdx++) {
        Line &line = cacheData[setIdx][wayIdx];

        tick += getCacheLatency() * 8;

        if (line.tag >= range.slpn && line.tag < range.slpn + range.nlp) {
          reqInternal.lpn = line.tag / lineCountInSuperPage;
          reqInternal.ioFlag.set(line.tag % lineCountInSuperPage);

          ftlTick = tick;
          pFTL->trim(reqInternal, ftlTick);
          finishedAt = MAX(finishedAt, ftlTick);

          line.valid = false;
        }
      }
    }

    tick = MAX(tick, finishedAt);
    tick += applyLatency(CPU::ICL__GENERIC_CACHE, CPU::TRIM);
  }
}

void GenericCache::format(LPNRange &range, uint64_t &tick) {
  if (useReadCaching || useWriteCaching) {
    uint64_t lpn;
    uint32_t setIdx;
    uint32_t wayIdx;
//printf("Here is some times\n");
    for (uint64_t i = 0; i < range.nlp; i++) {
      lpn = range.slpn + i;
      setIdx = calcSetIndex(lpn);
      wayIdx = getValidWay(lpn, tick);

      if (wayIdx != waySize) {
        // Invalidate
        cacheData[setIdx][wayIdx].valid = false;
      }
    }
  }

  // Convert unit
  range.slpn /= lineCountInSuperPage;
  range.nlp = (range.nlp - 1) / lineCountInSuperPage + 1;

  pFTL->format(range, tick);
  tick += applyLatency(CPU::ICL__GENERIC_CACHE, CPU::FORMAT);
}

void GenericCache::getStatList(std::vector<Stats> &list, std::string prefix) {
  Stats temp;

  temp.name = prefix + "generic_cache.read.request_count";
  temp.desc = "Read request count";
  list.push_back(temp);

  temp.name = prefix + "generic_cache.read.from_cache";
  temp.desc = "Read requests that served from cache";
  list.push_back(temp);

  temp.name = prefix + "generic_cache.write.request_count";
  temp.desc = "Write request count";
  list.push_back(temp);

  temp.name = prefix + "generic_cache.write.to_cache";
  temp.desc = "Write requests that served to cache";
  list.push_back(temp);
  //genericCacheStats();
}
void GenericCache::genericCacheStats()
{
 
  printf("Eviction Chance Per Address\n");
uint32_t evictionSum = 0;
 for(auto iter:EvictionReuseBucket)
 {
 // std::cout<<"Bucket  "<<iter.first<<"  Count "<<iter.second<<std::endl;
  evictionSum +=iter.second;
 }
// std::vector<std::pair<uint64_t, long long>> sortedVec(
//   EvictionReuseBucket.begin(), EvictionReuseBucket.end());

// // Sort by key (first element of the pair)
// std::sort(sortedVec.begin(), sortedVec.end());
// uint32_t total1AccessEntries =0;
// for (const auto &iter : deadEntriesTotal) {
//   //std::cout << "Bucket " << iter.first << "  Count " << iter.second << std::endl;
//   if(iter.second == 1)
//   {
//     total1AccessEntries++;
//   }
//   evictionSum += iter.second;
// }

//  size_t countOnes = std::count_if(deadEntriesTotal.begin(), deadEntriesTotal.end(),
//                                      [](const std::pair<uint64_t, uint64_t>& p) {
//                                          return p.second == 1;
//                                      });
//                                    //  printFeaturesOnEvictionAll();
// printf("TotalIclPages %u IclDead %u PectageoOneAccess %f\n",evictionSum,total1AccessEntries, ((float)countOnes/evictionSum)*100);
 //printf("TotalRequests %u NewOneAccess %zu PectageoOneAccess %f oneEntries %u deadPages %lu totalReadPred %lu totalWritePred %lu optDeadPages %lu trueDeadPages %lu\n",evictionSum,countOnes, ((float)countOnes/evictionSum)*100,total1AccessEntries,bypassStat.deadpages,bypassStat.totalPredictions[0],bypassStat.totalPredictions[1],bypassStat.optDeadPages, bypassStat.trueDeadPages);
 // Count addresses that have exactly 1 read and 0 writes
   size_t countUniqueReads = std::count_if(readCount.begin(), readCount.end(),
    [this](const std::pair<uint64_t, uint64_t>& p) {  // Capture 'this'
        return p.second == 1 && writeCount.find(p.first) == writeCount.end();
    });


    double precision = (bypassStat.TP) ? 
                   (double)bypassStat.TP / (bypassStat.TP + bypassStat.FP) : 0;

double recall = (bypassStat.TP) ? 
                (double)bypassStat.TP / (bypassStat.TP + bypassStat.FN) : 0;

double f1 = (precision + recall) ? 
            2 * precision * recall / (precision + recall) : 0;

double accuracy = (double)(bypassStat.TP + bypassStat.TN) / 
                  (bypassStat.TP + bypassStat.FP + bypassStat.FN + bypassStat.TN);
  printf("ReadOnceButNotWrite: %zu\n", countUniqueReads);
 printf("TotalReusedPAgesEvicted %u NotFound %u\n",caching.totalReusedPAgesEvicted,caching.totalReusedPAgesEvictednotFound);
 printf("-------------------------------Cache Stats---------------------------\n");
 std::cout << "Precision: " << precision
          << "  Recall: " << recall
          << "  F1: " << f1
          << "  Accuracy: " << accuracy
          << std::endl;
std::cout << "TP: " << bypassStat.TP
          << "  FP: " << bypassStat.FP
          << "  FN: " << bypassStat.FN
          << "  TN: " << bypassStat.TN
          << std::endl;

  printf("cacheBypassCounter %lu truePredictionByPredictor %lu regionErases %u optimalDeadPages %lu\n",caching.cacheBypassCounter,bypassStat.truePredictionByPredictor,bypassStat.regionErases,bypassStat.optDeadPages);
  printf("OptReadDead %lu OptWriteDead %lu TrueReadDead %lu TrueWriteDead %lu\n",bypassStat.optReadDead,bypassStat.optWriteDead, bypassStat.trueReadPredictionDead, bypassStat.trueWritePredictionDead); 
  printf("ReadCorrectBypass %u WriteCorrectBypass %u optimalreadBypassedRequest %u\n",bypassStat.optimalVsWSCorrectness[0],bypassStat.optimalVsWSCorrectness[1], bypassStat.optimalreadBypassedRequest);
   printf("rTQRequests: %u rTQHits %u RTQhitRate %f\n", bypassStat.rTQRequests,bypassStat.rTQHits,(float)bypassStat.rTQHits/bypassStat.rTQRequests);
  printf("totalReadRequestsForBypassing %u,  totalWriteRequestsForBypassing %u, readBypassed %u, writeBypassed %u TotalDeadPredicted %u\n",bypassStat.totalReadRequestsForBypassing, bypassStat.totalWriteRequestsForBypassing, bypassStat.readBypassedRequest, bypassStat.writeBypassedRequest, bypassStat.writeBypassedRequest+bypassStat.readBypassedRequest );
  std::cout << "AddNotFound " << bypassStat.byPassClassifier[0] <<", Dead "<< bypassStat.byPassClassifier[1]<<", galti "<< bypassStat.byPassClassifier[2]<<", AssociativityMore "<< bypassStat.byPassClassifier[3]<<", NoBypass "<< bypassStat.byPassClassifier[4]<< ", ReadDead "<< bypassStat.byPassClassifier[6]<<", WriteDead "<< bypassStat.byPassClassifier[5]<<", ReadAsso "<< bypassStat.byPassClassifier[8]<<", WriteAsso "<< bypassStat.byPassClassifier[7]<<"\n";
  printf("DirtyUpdateRequestRecived %lu\n",caching.dirtyUpdateRequests);
  printf("DirtyPage.Updates %lu\n",totalDirtyStatusUpdate);
  printf("Total.Evictions %lu\n",totalEvictions);
  printf("Total.DirtyEvictions %lu\n",totalDirtyEvictions);
  printf("totalPagesRequested %u\n",caching.totalPagesRequested);
  printf("totalpromoted %u\n",caching.totalpromoted);
  printf("cleanpagesEvicted %u\n",caching.cleanpagesEvicted);
  printf("dirtyPagesEvicted %u\n",caching.dirtyPagesEvicted);
  printf("firstChanceEvicted %u secChanceEvicted %u firstChanceEvicted %f secChanceEvicted %f\n",caching.firstChanceEvicted,caching.secChanceEvicted,(float)caching.firstChanceEvicted/totalEvictions,(float)caching.secChanceEvicted/totalEvictions);
printf("DeadEvicted %u\n",caching.DeadEvicted);
printf("ReuseDistanceEvicted %u AccessCount %u\n",caching.reuseDistanceWay[0],caching.reuseDistanceWay[1]);
  printf("TotalReadReqestMainCache %lu\n",caching.mainCachePageReadRequest);
  printf("TotalWriteReqestMainCache %lu\n",caching.mainCachePageWriteRequest);
  printf("ReadHitsInMainCache %lu\n",caching.pageReadHitsInMainCache);
  printf("WriteHitsInMainCache %lu\n",caching.pageWriteHitsInMainCache);
  printf("HitRate %lf\n", (float)(caching.pageReadHitsInMainCache+ caching.pageWriteHitsInMainCache)/(caching.mainCachePageWriteRequest+caching.mainCachePageReadRequest+caching.cacheBypassCounter));

  printf("TotalWriteReqestGhostCache %lu\n",ghostCache.ghostCachePageWriteRequest);
//printAccessCountToFile();
  std::cout << "\nPageEvictionBuckets with AcessCount:\n";
  uint32_t EvictionCount =0;
    for (const auto& bucket : pageEvictionsStatsMap) {
        std::cout << "Bucket: " << bucket.first << ", Count: " << bucket.second << "\n";
        EvictionCount +=bucket.second;
    }
  printf("TatalEvictionCount %u\n",EvictionCount);
  pageEvictionsStatsMap.clear();
 
        std::cout << "coldread= " << bypassStat.hotReadWrites[0] <<" coldWrite= "<< bypassStat.hotReadWrites[1]<<" hotRead= "<< bypassStat.hotReadWrites[2]<<" hotWrites= "<< bypassStat.hotReadWrites[3]<<" MidHRead= "<< bypassStat.hotReadWrites[4]<<" MidGWrite= "<< bypassStat.hotReadWrites[5]<<"\n";

 std::string filename = externalFileName;

    // Strip path
    size_t lastSlash = filename.find_last_of("/\\");
    if (lastSlash != std::string::npos) {
        filename = filename.substr(lastSlash + 1);
    }

    // Construct full training file path
    //std::string NewtrainingFilePath = "/home/waqar/MLCache/ESL/trainingFiles/AtGenericCacheWitheOperation/" + filename;
          //std::ofstream outFile(NewtrainingFilePath);
          std::string NewtrainingFilePath = "/home/waqar/MLCache/ESL/RegionProfileCorrelation12/" + filename;
          //dumpRegionSummary(NewtrainingFilePath);

    
//     if (!outFile.is_open()) {
//         std::cerr << "Error: Could not open file " << filename << " for writing.\n";
//         return;
//     }
// for (const auto& entry : addressHistoryInCacheModule) {
//     uint64_t addr = entry.first;
//     bool status = entry.second;
//     outFile << addr << ","<<status<<"\n";
//     // use addr and status
// }
//     outFile.close();
// for (const auto& addr : deadEntriesTotal) {
//         outFile << addr.first << ","<<addr.second<<"\n";
//     }

        //computerCDF();
  // printf("GhostCacheWriteHits %lu\n",ghostCache.ghostCachepageWriteHits);
  // printf("PagesServedFromGhostCacheReads %lu\n",ghostCache.pagesMovedFromGhostCacheReads);
  // printf("PagesServedFromGhostCacheWrites %lu\n",ghostCache.pagesMovedFromGhostCacheWrites);
  // printf("GhostCacheTotalEvictions %lu\n",ghostCache.ghostCacheTotalEvictions);
  // printf("GhostCacheDirtyEvictions %lu\n",ghostCache.ghostCacheDirtyEvictions);
  // printf("prefetcherActivationCounter %lu\n",caching.prefetcherActivationCounter);
  // printf("PageEvictedByGcAgainAccessed %lu\n",caching.pageEvictedByGcAgainAccessed);
  // printf("pageEvictedByHostAgainAccessed %lu\n",caching.pageEvictedByHostAgainAccessed);
  // printf("pageHitInCacheAfterLoadedFromBlock %lu\n",caching.pageHitInCacheAfterLoadedFromBlock);
  // printf("CachedGcCompleted %lu\n",CachedGcCompleted);
  // printf("PageWrittenToRam %lu\n",pageWrittenToRam);
  // printf("maxpageMovedInGC %lu\n",maxpageMovedInGC);
  // printf("WriteTickClashes %u\n",myBusyArray[1]);
  // printf("ReadTickClashes %u\n",myBusyArray[0]);
  //  printf("GCTickClashes %u\n",myBusyArray[2]);
  //   printf("DrityupdateTimeClash %lu\n",caching.timeClashInDirtyUpdate);
  //  printf(" %u \t %u\t %u\t %u\t %u\t %u\n",caching.ifArray[0],caching.ifArray[1],caching.ifArray[2],caching.ifArray[3], caching.ifArray[4],caching.ifArray[5]);
   




//   if(cachedGC)
//   {
//       printf("PagesCopied.to.Cache.From.Block %lu\n",totalPagesMovedFromBlockToCache);
//   }
//   else
//   {
//       printf("PagesCopied.from.VictumBlock.freeBlock %lu\n",totalPagesMovedFromBlockToCache);

//   }
//   printf("BYPASSES %u Requests %u\n\n",caching.bypasses,caching.requestCounter);
// //   for(auto i : reuseBlockMap)
// //   {
// //     printf("(%u %u)\n",i.first, i.second);
// //   }
//   printf("Size o f LabSeq %ld\n",labelSeq.size());
//    for (const auto& pair : labelSeq) {
//         uint64_t key = pair.first;
// auto vecIter = pair.second;
//         // Print the key
//         std::cout << "Key: " << key << " Size : "<<vecIter.size()<< " Values:  ";

//         // Print the values in the vector
//         for (const auto& value : pair.second) {
//             std::cout << "(" <<value.accessCount <<","<<value.accuracy<<")";
//         }
//         std::cout << std::endl;  // Newline after printing each key-value pair
//     }
    // printf("ReadBypass %d WriteBypass %d (bypass 0) %u (bypass 1) %u (bypass 2) %u (bypass 3) %u (bypass 4) %u (bypass 5) %u (bypass 6) %u\n",caching.readBypass,caching.writeBypass,caching.bypassValues[0],caching.bypassValues[1],caching.bypassValues[2],caching.bypassValues[3],caching.bypassValues[4],caching.bypassValues[5],caching.bypassValues[6]);
     
    //  for(int i = 0;i<4;i++)
    //  {
    //   printf(" %d = %u,%u \t", i,caching.AccessQueueReuse[i],caching.Accesstransitions[i]);
    //  }
    //  printf("\n");
}
void GenericCache::printAccessCountToFile()
{
       std::string filename = externalFileName;
    size_t lastSlash = filename.find_last_of("/\\");
    if (lastSlash != std::string::npos) {
        filename = filename.substr(lastSlash + 1); // Extract filename
    }

    std::string fullFilePath = "/home/waqar/MLCache/deadOrAliveAccessPerApplication/" ;
    fullFilePath += "" + filename;
    std::ofstream outputFile(fullFilePath);
    if (!outputFile.is_open()) {
        std::cerr << "Failed to open file for writing: " << fullFilePath << std::endl;
        return;
    }
  
//outfile << "address,access_count\n";
// for (const auto& pair : deadEntriesTotal) {
//     uint64_t addr = pair.first;
//     uint64_t count = pair.second;

//     // Use addr and count
// outputFile << addr << "," << count << "\n";
// }
for (const auto& pair : ApplicationLevelAccessMap) {
    uint64_t addr = pair.first;
    uint64_t count = pair.second.accessCount;
   uint64_t size = pair.second.accessSize;
   uint64_t firstTimeSize = pair.second.firstTimeSize;
    // Use addr and count
outputFile << addr << "," << count << "," << size << "," << firstTimeSize<<"\n";
}
outputFile.close();
    
}

void GenericCache::getStatValues(std::vector<double> &values) {
  values.push_back(stat.request[0]);//read requests
  values.push_back(stat.cache[0]);//read hits
  values.push_back(stat.request[1]);//writeRequests
  values.push_back(stat.cache[1]);//writeHits
}

void GenericCache::resetStatValues() {
  memset(&stat, 0, sizeof(stat));
    memset(&bypassStat, 0, sizeof(bypassStat));
  memset(&caching, 0, sizeof(caching));
  memset(&ghostCache, 0, sizeof(ghostCache));
}

void GenericCache::RegionStats::penalize() {
    if (!isLiveRegion) {
        if (confidenceCounter > 0) confidenceCounter--;  // decrement (saturating at 0)

        misPredictionCount++;
        int total = misPredictionCount + correctDeadPredictionCount;
        float misRate = total ? (float)misPredictionCount / total : 0.0f;

        if (total >= 32 && misRate > 0.1f) {
           //if (total >= 32) {
            isLiveRegion = true;
            totalLiveRegions++;
            
        }
    }
}

// ---- Reward on correct dead prediction ----
void GenericCache::RegionStats::reward() {
    if (!isLiveRegion) {
        if (confidenceCounter < 15) confidenceCounter++;  // increment (saturating at 7)
        correctDeadPredictionCount++;
    }
}

// ---- Dynamic prediction threshold ----
bool GenericCache::RegionStats::canPredict() const {
    // Predict only if confidence is high (e.g., ≥6 out of 7)
    return !isLiveRegion && confidenceCounter >= 7;
   // return !isLiveRegion;
}
// void GenericCache::RegionStats::penalize() {

//     if (!isLiveRegion) {
//             confidenceScore *= 0.9f;
//              //confidenceScore = std::max(0.0f, confidenceScore - 0.1f);

//             misPredictionCount++;
//             int total = misPredictionCount + correctDeadPredictionCount;
//             float misRate = total ? (float)misPredictionCount / total : 0.0f;
//             if (total >= 8 && misRate > 0.1f) {
//                 isLiveRegion = true;
//                 totalLiveRegions++;
//                 //printf("TotalLiveREgions %d misspredictionCount\n",totalLiveRegions);
              
             
//             }
//         }
// }

// // ---- Reward on correct dead prediction ----
// void GenericCache::RegionStats::reward() {
   
//             if (!isLiveRegion) {
//         confidenceScore = std::min(1.0f, confidenceScore + 0.1f);
//             correctDeadPredictionCount++;

//         }
// }

// // ---- Dynamic prediction threshold ----
// bool GenericCache::RegionStats::canPredict() const {

//                              // std::cout<<"InCanPredict "<<totalLiveRegions<<"\n";
//                            // predictionAccuracy();
   
//     return !isLiveRegion && confidenceScore > 0.7f;
//}
// void GenericCache::RegionStats::reward() {
//     if (!isLiveRegion) {
//         confidenceScore = std::min(1.0f, confidenceScore + 0.1f);
//         correctDeadPredictionCount++;

//         // Update sliding window
//         if (windowCount < WINDOW_SIZE) {
//             recentResults[windowIndex] = 1;
//             correctInWindow++;
//             windowCount++;
//         } else {
//             // Remove oldest entry
//             if (recentResults[windowIndex] == 1) {
//                 correctInWindow--;
//             }
//             recentResults[windowIndex] = 1;
//             correctInWindow++;
//         }
//         windowIndex = (windowIndex + 1) % WINDOW_SIZE;
//     }
// }

// void GenericCache::RegionStats::penalize() {
//     if (!isLiveRegion) {
//         confidenceScore = std::max(0.0f, confidenceScore - 0.1f);
//         misPredictionCount++;

//         // Update sliding window
//         if (windowCount < WINDOW_SIZE) {
//             recentResults[windowIndex] = 0;
//             windowCount++;
//         } else {
//             if (recentResults[windowIndex] == 1) {
//                 correctInWindow--;  // removing old "correct"
//             }
//             recentResults[windowIndex] = 0;
//         }
//         windowIndex = (windowIndex + 1) % WINDOW_SIZE;

//         // If accuracy is very low, mark as live
//         float acc = getRecentAccuracy();
//         if (windowCount == WINDOW_SIZE && acc < 0.5f) { 
//             isLiveRegion = true;
//             totalLiveRegions++;
//         }
//     }
// }
// bool GenericCache::RegionStats::canPredict() const {
//     float acc = getRecentAccuracy();

//     // Dynamic threshold: tighter for good accuracy, looser for bad
//     float dynamicThreshold = 0.6f + (acc * 0.2f); // range: 0.6 → 0.8
//     return !isLiveRegion && confidenceScore > dynamicThreshold;
// }
float GenericCache::RegionStats::getRecentAccuracy() const {
    if (windowCount == 0) return 0.0f;
    return static_cast<float>(correctInWindow) / windowCount;
}
void GenericCache :: predictionAccuracy(uint64_t region)
{
   //std::cout << "\n===== Region Stats Snapshot =====\n";
    //for ( auto& entry : regionMap) {
    auto entry = regionMap.find(region);
if (entry != regionMap.end()) {
    auto regionId = entry->first;                // use -> for iterator
    const auto& stats = entry->second.first;     // const reference to avoid copy

    std::cout << "=================================\n";
    std::cout << "Region " << regionId << " "
              << " | Confidence: " << static_cast<int>(stats.confidenceCounter) << " "
              << " | MisPred: " << stats.misPredictionCount << " "
              << " | CorrectDead: " << stats.correctDeadPredictionCount << " "
              // << " | missRate: " << stat << " "
              << " | IsLive: " << (stats.isLiveRegion ? "Yes" : "No") << "\n";
    std::cout << "---------------------------------\n\n";
} else {
    std::cout << "Region 234 not found in regionMap.\n";
}

}
bool GenericCache:: isRegionPresent(uint64_t address) {
    return std::find(EvictedVectorMap.begin(), EvictedVectorMap.end(), address) != EvictedVectorMap.end();
}
}  // namespace ICL

}  // namespace SimpleSSD
