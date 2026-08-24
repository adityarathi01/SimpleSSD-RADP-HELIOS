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

#include "icl/icl.hh"
#include "decisionTree.cc"

#include <cstdint>
#include <fstream>
#include <unordered_set>

#include "cpu/def.hh"
#include "dram/simple.hh"
#include "ftl/config.hh"
#include "icl/generic_cache.hh"
#include "icl/global_point.hh"
#include "util/algorithm.hh"
#include "util/def.hh"
namespace SimpleSSD {

namespace ICL {

ICL::ICL(ConfigReader &c) : conf(c) {
  switch (conf.readInt(CONFIG_DRAM, DRAM::DRAM_MODEL)) {
    case DRAM::SIMPLE_MODEL:
      pDRAM = new DRAM::SimpleDRAM(conf);

      break;
    default:
      panic("Undefined DRAM model");

      break;
      ;
      ;
  }

  pFTL = new FTL::FTL(conf, pDRAM);

  FTL::Parameter *param = pFTL->getInfo();
  ;

  if (conf.readBoolean(CONFIG_FTL, FTL::FTL_USE_RANDOM_IO_TWEAK)) {
    totalLogicalPages =
        param->totalLogicalBlocks * param->pagesInBlock * param->ioUnitInPage;
    logicalPageSize = param->pageSize / param->ioUnitInPage;
  }
  else {
    totalLogicalPages = param->totalLogicalBlocks * param->pagesInBlock;
    logicalPageSize = param->pageSize;
  }
  // std::unordered_map<uint64_t, FeatureSet> addressDistanceMapForReuse;
  pCache = new GenericCache(conf, pFTL, pDRAM);
  globalCache = pCache;
  globalCache->tester();
  InitializeTrainingFilePath(externalFileName);
  //score("/home/waqar/MLCache/ESL/trainingFiles/newTraining/trainingFile.txt");
  memset(&deadpagePredictions, 0, sizeof(deadpagePredictions));

}

ICL::~ICL() {
  delete pCache;
  delete pFTL;
  delete pDRAM;
}

void ICL::read(Request &req, uint64_t &tick) {
  //accessCountBucket[req.range.slpn]++;

  //addressHistory.push_back(req.range.slpn);
  // if(myIoCount == 1 && !isTraining)
  // {

  //     score("/home/waqar/MLCache/ESL/trainingFiles/newTraining/trainingFile.txt");
  // }
  uint64_t beginAt;
  uint64_t finishedAt = tick;
  uint64_t reqRemain = req.length;
  Request reqInternal;
  reqInternal.reqID = req.reqID;
  reqInternal.offset = req.offset;
  uint64_t startReadTime = tick;  // begining of the time
  globalBypassFlag = false;
 // ReuseDistanceMap[computeReuseDistance(req.range.slpn, myIoCount)]++;
  // globalBypassFlag = (extractFeatures(req.range.slpn,req.range.nlp,false) &&
  // true);
  // ApplicationLevelAccessMap[req.range.slpn].accessCount++;
  // ApplicationLevelAccessMap[req.range.slpn].accessSize += (4096 * req.range.nlp);
  // if(ApplicationLevelAccessMap[req.range.slpn].accessCount == 1)
  // {
  //   ApplicationLevelAccessMap[req.range.slpn].firstTimeSize = (4096 * req.range.nlp);
  // }
   //FeatureEngineeringAndTraining(req.range.slpn,req.range.nlp,false,myIoCount);
//    if (isTraining) {
//     TrainFeatureToFile(req.range.slpn, req.range.nlp, false, myIoCount);
// } else {
//     TestPrediction(req.range.slpn, req.range.nlp, false, myIoCount);
// }
//TrainFeatureToFile(req.range.slpn, req.range.nlp, false, myIoCount);
  for (uint64_t i = 0; i < req.range.nlp; i++) {
    beginAt = tick;

    reqInternal.reqSubID = i + 1;
    reqInternal.range.slpn = req.range.slpn + i;
    reqInternal.length = MIN(reqRemain, logicalPageSize - reqInternal.offset);
    iclCount++;
    iclRequests++;
    accessCountBucket[req.range.slpn]++;
    if (victimSelectionPolicy == 4) {
      // pCache->readForCachedGc(reqInternal,beginAt);
      pCache->read(reqInternal, beginAt);// caching layer
    }
    else {
      pCache->read(reqInternal, beginAt);
    }
    reqRemain -= reqInternal.length;
    reqInternal.offset = 0;

    finishedAt = MAX(finishedAt, beginAt);

    // printf("In ReadValue of BeginAt %lu Tick %lu i %lu\n",beginAt,tick,i);
  }

  debugprint(LOG_ICL,
             "READ  | LCA %" PRIu64 " + %" PRIu64 " | %" PRIu64 " - %" PRIu64
             " (%" PRIu64 ")",
             req.range.slpn, req.range.nlp, tick, finishedAt,
             finishedAt - tick);

  tick = finishedAt;
  tick += applyLatency(CPU::ICL, CPU::READ);
  // printf("ICLReadEntry %lu ExitTick %lu\n",startReadTime,tick);

  if (tick < readLastBusyValue) {
    myBusyArray[0]++;
    return;
  }
  if (startReadTime < readLastBusyValue) {
    totalReadTime += tick - readLastBusyValue;
  }
  else {
    totalReadTime += tick - startReadTime;
  }

  readLastBusyValue = tick;
}

uint32_t ICL::getlpnFrequency(uint64_t address) {
  accessQueueSlidingWindow.push_back(address);
  lpnFrequency[address]++;

  // If the queue size exceeds the window, remove the oldest entry
  if (accessQueueSlidingWindow.size() > queueSize) {
    uint64_t oldestAddress = accessQueueSlidingWindow.front();
    accessQueueSlidingWindow.pop_front();
    lpnFrequency[oldestAddress]--;

    // If the frequency of the oldest address drops to 0, remove it from the
    // hashmap
    if (lpnFrequency[oldestAddress] == 0) {
      lpnFrequency.erase(oldestAddress);
    }
  }
  return lpnFrequency[address];
}
float ICL ::getPeriodValue(uint32_t frequency, uint32_t recency) {
  if ((frequency == 0) || (recency == 0)) {
    return 0;
  }
  else {
    return (float)recency /
           frequency;  // ratio of recency to the value of frquency in that
                       // period // CCache paper
  }
}
bool ICL::extractFeatures(uint64_t lpn, uint64_t size, bool flag) {
  iofeatures iorequest;
  uniqueAddress.insert(lpn);
  if (iofeatureMap.find(lpn) != iofeatureMap.end())

  {
    iofeatureMap[lpn].distance =
        uniqueAddress.size() - iofeatureMap[lpn].lastDistance;  // last accessed
    iofeatureMap[lpn].recency = myIoCount - iofeatureMap[lpn].recency;
    iofeatureMap[lpn].frequency = getlpnFrequency(lpn);
    iofeatureMap[lpn].periodValue =
        getPeriodValue(iofeatureMap[lpn].frequency, iofeatureMap[lpn].recency);
    iofeatureMap[lpn].AccessSize = size;
    iofeatureMap[lpn].lastDistance = uniqueAddress.size();
    // iofeatureMap[req.range.slpn].label = getLabel(req.range.slpn,
    // iofeatureMap[req.range.slpn].accessCount);
    iofeatureMap[lpn].accessCount++;
    // iofeatureMap[req.range.slpn].accessCount=
    // iofeatureMap[req.range.slpn].label;

    iorequest.lpa = lpn;
    iorequest.distance = iofeatureMap[lpn].distance;
    iorequest.recency = iofeatureMap[lpn].recency;
    iorequest.frequency = iofeatureMap[lpn].frequency;
    iorequest.periodValue = iofeatureMap[lpn].periodValue;
    iorequest.label = iofeatureMap[lpn].label;
    iorequest.AccessSize = iofeatureMap[lpn].AccessSize;
    iorequest.accessCount = iofeatureMap[lpn].accessCount;
    iorequest.flagReadWrite = flag;
    iorequest.lastDistance = iofeatureMap[lpn].lastDistance;
    labeledRequestQueue.push(iorequest);
    /// printf("Read If LPN %lu IOMapSize %ld ICL %lu Dis %u Rec %u Freq
    /// %u\n",req.range.slpn,iofeatureMap.size(),iclCount,iorequest.distance,iorequest.recency,iorequest.frequency);
  }
  else {
    iofeatureMap[lpn].distance = 0;
    iofeatureMap[lpn].recency = 0;
    iofeatureMap[lpn].frequency = 0;
    iofeatureMap[lpn].periodValue = 0;
    iofeatureMap[lpn].AccessSize = size;
    iofeatureMap[lpn].lastDistance = 0;
    // iofeatureMap[req.range.slpn].accessCount=
    // iofeatureMap[req.range.slpn].label;
    iofeatureMap[lpn].accessCount++;
    iorequest.lpa = lpn;
    iorequest.distance = iofeatureMap[lpn].distance;
    iorequest.recency = iofeatureMap[lpn].recency;
    iorequest.frequency = iofeatureMap[lpn].frequency;
    iorequest.periodValue = iofeatureMap[lpn].periodValue;
    iorequest.flagReadWrite = flag;
    iorequest.AccessSize = size;
    iorequest.lastDistance = iofeatureMap[lpn].lastDistance;
    iorequest.accessCount = iofeatureMap[lpn].accessCount;
    labeledRequestQueue.push(iorequest);
  }

  if ((labeledRequestQueue.size() % queueSize) == 0) {
    // std::exit(0);
    // handleMLCodeGeneration();

    labeledRequestQueue = std::queue<iofeatures>();
  }
  // printStatsML(iorequest);
  //  if((myIoCount % 5000) == 0)
  //  {
  //      std::cout  << ", Proportion: " <<
  //      (float)uniqueAddress.size()/myIoCount<<"\n";
  //  }
  // updateReuseDistance(iorequest);
  return processAddress(iorequest);
}
void ICL::updateReuseDistance(iofeatures req) {
  if (req.distance < 1) {
    ReuseDistanceMap[0]++;
  }
  else if (req.distance >= 1 && req.distance < 10) {
    ReuseDistanceMap[10]++;
  }
  else if (req.distance >= 10 && req.distance < 50) {
    ReuseDistanceMap[50]++;
  }
  else if (req.distance >= 50 && req.distance < 100) {
    ReuseDistanceMap[100]++;
  }
  else if (req.distance >= 100 && req.distance < 200) {
    ReuseDistanceMap[200]++;
  }
  else if (req.distance >= 200 && req.distance < 500) {
    ReuseDistanceMap[500]++;
  }
  else if (req.distance >= 500 && req.distance <= 1000) {
    ReuseDistanceMap[1000]++;
  }
  else {  // For more than 1000
    ReuseDistanceMap[10000]++;
  }
  //score();
}
size_t ICL::optimalDeadCheck(uint64_t address) {
  auto it = optimalMap.find(address);
  //printf("OptimalMapSize %ld \n", optimalMap.size());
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
  
}
//void ICL::FeatureEngineeringAndTraining(uint64_t address, uint64_t size, bool isWrite, uint64_t requestCounter) {

//   std::vector<float> featureVec = extractFeatureVector(address, size*4096, isWrite, requestCounter);

// // Step 2: Store feature vector and frequency
// addressToFeatureMap[address] = featureVec;
// addressFrequencyMap[address]++;
// // Convert std::vector<float> to double array
// std::vector<double> inputFeatures(featureVec.begin(), featureVec.end());

// // Call the prediction function (assumes you're using Decision Tree)
// PredictionStats.totalRequests = PredictionStats.totalRequests + size;

// if(globalBypassFlag)
// {
// // size_t prediction = predict(dt, inputFeatures.data(), inputFeatures.size());;
// //size_t prediction = predictHt(ht, inputFeatures.data(), inputFeatures.size());
// //printf("ModelPrediction %ld\n",prediction);
//    size_t actual = optimalDeadCheck(address);  // 1: dead, 0: live
//    //printf("ModelPrediction %ld Optimal Prediction %ld\n",prediction,actual);
//     // if (prediction == actual) {  // both ooptimal and prediction are same 00 11 
//     //     PredictionStats.predictionHits++;
//     //     if ((prediction == 1)  )
//     //         PredictionStats.truePositives++;// 
//     //     else
//     //        PredictionStats.trueNegatives++;
//     // } else {
//     //     PredictionStats.predictionMisses++;
//     //     if (prediction == 1)
//     //         PredictionStats.falsePositives++;  // predicted dead, actually live
//     //     else
//     //         PredictionStats.falseNegatives++;  // predicted live, actually dead
//     // }
//     if (prediction == actual) {
//     PredictionStats.predictionHits += size;
//     if (prediction == 1)
//         PredictionStats.truePositives += size;
//     else
//         PredictionStats.trueNegatives += size;
// } else {
//     PredictionStats.predictionMisses += size;
//     if (prediction == 1)
//         PredictionStats.falsePositives += size;
//     else
//         PredictionStats.falseNegatives += size;
// }
//   }
// //tep 3: Increment counters

 

//     std::ofstream outFile(trainingFilePath); 
    

//     for (const auto& entry : addressToFeatureMap) {
//         uint64_t addr = entry.first;
//         const auto& vec = entry.second;
//         int freq = addressFrequencyMap[addr];
//         int label = (freq == 1) ? 1 : 0;
//        // outFile << addr << ",";
//         // Write feature vector
//         for (float val : vec) {
//             outFile << val << ",";
//         }

//         // Write label
//         outFile << label << "\n";
//     }

//     outFile.close();
//         std::cout << "===== Prediction Stats =====\n";
// std::cout << "Prediction Hits    : " << PredictionStats.predictionHits << "\n";
// std::cout << "Prediction Misses  : " << PredictionStats.predictionMisses << "\n";
// std::cout << "True Positives      : " << PredictionStats.truePositives << "\n";
// std::cout << "True Negatives      : " << PredictionStats.trueNegatives << "\n";
// std::cout << "False Positives     : " << PredictionStats.falsePositives << "\n";
// std::cout << "False Negatives     : " << PredictionStats.falseNegatives << "\n";
// double accuracy = 0.0, precision = 0.0, recall = 0.0;

// size_t TP = PredictionStats.truePositives;
// size_t TN = PredictionStats.trueNegatives;
// size_t FP = PredictionStats.falsePositives;
// size_t FN = PredictionStats.falseNegatives;

// size_t total = TP + TN + FP + FN;

// if (total > 0)
//     accuracy = (double)(TP + TN) / total * 100.0;

// if ((TP + FP) > 0)
//     precision = (double)TP / (TP + FP) * 100.0;

// if ((TP + FN) > 0)
//     recall = (double)TP / (TP + FN) * 100.0;

// std::cout << " Prediction After Requests "<<requestCounter<<" iclRequsts " <<iclRequests<<" NewICLREq "<<PredictionStats.totalRequests <<"\n";
// std::cout << "Prediction Hits    : " << PredictionStats.predictionHits << "\n";
// std::cout << "Prediction Misses  : " << PredictionStats.predictionMisses << "\n";
// std::cout << "True Positives     : " << TP << "\n";
// std::cout << "True Negatives     : " << TN << "\n";
// std::cout << "False Positives    : " << FP << "\n";
// std::cout << "False Negatives    : " << FN << "\n";
// std::cout << "Accuracy           : " << accuracy << " %\n";
// std::cout << "Precision          : " << precision << " %\n";
// std::cout << "Recall             : " << recall << " %\n";
  

// score(fullFilePath);
//     // Reset for next window

//     addressToFeatureMap.clear();
//     addressFrequencyMap.clear();
//     //std::exit(0);
    
// }
//}
void ICL :: updateSlidingFrequency(uint64_t address) {
    static const size_t windowSize = 65536;
    // static std::unordered_map<uint64_t, std::pair<int, std::list<uint64_t>::iterator>> addressFreqMap;
    // static std::list<uint64_t> recencyList;

    if (addressFreqMap.find(address) != addressFreqMap.end()) {
        recencyList.erase(addressFreqMap[address].second);
        recencyList.push_front(address);
        addressFreqMap[address].second = recencyList.begin();
        addressFreqMap[address].first++;
    } else {
        if (recencyList.size() >= windowSize) {
            uint64_t oldAddress = recencyList.back();
            recencyList.pop_back();
            addressFreqMap.erase(oldAddress);
        }
        recencyList.push_front(address);
        addressFreqMap[address] = {1, recencyList.begin()};
    }
}
void ICL::TrainFeatureToFile(uint64_t address, uint64_t size, bool isWrite, uint64_t requestCounter) {
    std::vector<float> featureVec = extractFeatureVector(address, (size * 4096), isWrite, requestCounter);

    addressToFeatureMap[address] = featureVec;
    PredictionStats.totalRequests += size;
 std::vector<double> inputFeatures(featureVec.begin(), featureVec.end());
   
          
          if(isTraining)
          {
            auto it = addressFreqMap.find(address);
           int freq = (it != addressFreqMap.end()) ? it->second.first : 0;
          historyAccessCount = freq;
          if(freq == 0)
          {
            deadpagePredictions.totalHistoryBasedTruePredictions++;
              // size_t prediction = predict(dt, inputFeatures.data(), inputFeatures.size());// ML prediction
         deadpagePredictions.totalRequestedPredictions++;
              // if(prediction == 1)
              //   {
              //     deadpagePredictions.totalTruePredictions++;
              //    // std::cout<<" Dead Address "<< address<<" oracle "<<optimalDeadCheck(address)<<"\n";
              //     //globalBypassFlag = true;
              //   }
          }
         
          
          //if((freq == 0) && (prediction == 1))
          
          
           //if( (freq == 0) && (optimalDeadCheck(address) == 1))
          //  if( freq == 0)
          // {
          //   deadpagePredictions.totalHistoryBasedTruePredictions++;
          //   //globalBypassFlag = true;
          // }
         
         }
           updateSlidingFrequency(address);// manages the history

    // if( requestCounter % 200000 == 0)
    // {
    //     FlushFeatureMapToFile();
    //     //PrintPredictionStats();
        
    // }
    

}
void ICL::evaluateModelOnSingleFile(const std::string& filePath) {
    std::ifstream infile(filePath);
    if (!infile.is_open()) {
        std::cerr << "Failed to open file: " << filePath << "\n";
        return;
    }

   // Metrics stats;
    std::string line;
     size_t TP = 0, TN = 0, FP = 0, FN = 0;
    // size_t TP_opt = 0, TN_opt = 0, FP_opt = 0, FN_opt = 0;

   
    while (std::getline(infile, line)) {
        std::stringstream ss(line);
        std::vector<double> features;
        std::string token;

        while (std::getline(ss, token, ',')) {
            features.push_back(std::stod(token));
        }

        if (features.size() < 2) continue;

        size_t actual = static_cast<size_t>(features.back());
        features.pop_back();  // Remove the label from feature vector
//std::vector<double> inputFeatures(features.begin(), features.end());
//std::cout<<" FeatureSize "<<features.size()<<"\n";
        size_t prediction = 0;
        //size_t prediction =  predictHt(ht, features.data(), features.size());
        //size_t actualOptimal = optimalDeadCheck(address);
        //totalPredictions++;
        if (prediction == 1 && actual == 1) TP++;
        else if (prediction == 0 && actual == 0) TN++;
        else if (prediction == 1 && actual == 0) FP++;
        else if (prediction == 0 && actual == 1) FN++;
       // stats.update(prediction, actual);
    }
    
//std::cout<<" totalPredictins "<<totalPredictions<<" Correct Predictions "<<totalPredictionsCorrect<<" Accuray "<< (float)totalPredictionsCorrect/totalPredictions<<"\n";
    infile.close();
    //std::exit(0);
   // stats.print(filePath);
    // Compute metrics
    size_t total = TP + TN + FP + FN;
    double accuracy  = total ? (100.0 * (TP + TN)) / total : 0.0;
    double precision = (TP + FP) ? (100.0 * TP) / (TP + FP) : 0.0;
    double recall    = (TP + FN) ? (100.0 * TP) / (TP + FN) : 0.0;
    double f1        = (precision + recall) ? (2 * precision * recall) / (precision + recall) : 0.0;

    // Print metrics
   // std::cout << std::fixed << std::setprecision(2);
    std::cout << "\n=== MainResults At requests "<<myIoCount<<"\n";
    std::cout << "File         : " << filePath << "\n";
    std::cout << "Total Samples: " << total << "\n";
    std::cout << "TP: " << TP << "  FP: " << FP << "  FN: " << FN << "  TN: " << TN << "\n";
    std::cout << "Accuracy     : " << accuracy << "%\n";
    std::cout << "Precision    : " << precision << "%\n";
    std::cout << "Recall       : " << recall << "%\n";
    std::cout << "F1 Score     : " << f1 << "%\n";
}
void ICL::FlushFeatureMapToFile() {
    std::string filename = externalFileName;

    // Strip path
    size_t lastSlash = filename.find_last_of("/\\");
    if (lastSlash != std::string::npos) {
        filename = filename.substr(lastSlash + 1);
    }

    // Construct full training file path
    trainingFilePath = "/home/waqar/MLCache/ESL/trainingFiles/onlineTrainingBasedFeatures/" + filename;
    
    std::remove(trainingFilePath.c_str());
    // Open output file
    std::ofstream outFile(trainingFilePath, std::ios::app);
    if (!outFile.is_open()) {
        std::cerr << "Error: Unable to open training file: " << trainingFilePath << "\n";
        return;
    }

    // Write features and labels for all stored addresses
    for (const auto& iter : addressToFeatureMap) {
        uint64_t addr = iter.first;
        const std::vector<float>& vec = iter.second;
        //size_t label = optimalDeadCheck(addr))? 1 : 0;
        //size_t label = (addressFrequencyMap[addr] == 1) ? 1 : 0;
        //outFile << addr << ",";
       auto it = addressFreqMap.find(addr);
        int freq = (it != addressFreqMap.end()) ? it->second.first : 0;
        size_t label = (freq==1) ? 1: 0;
        //std::cout<<"Label "<< label<<" Freq "<<freq<<"\n";
        for (float val : vec) {
            outFile << val << ",";
        }
        outFile << label << "\n";
    }

    outFile.close(); //after saving the data into the model
    if(isTraining)
    {
      //evaluateOnoptimalResults();
      evaluateModelOnSingleFile(trainingFilePath); // function is to evaluate the model before it is reset
    }
    isTraining = true;
   // score(trainingFilePath);// train the model
  
    // this code acutall does the training of the model
    addressToFeatureMap.clear();
    //addressFrequencyMap.clear();
}
void ICL:: evaluateOnoptimalResults() {
    size_t TP = 0, TN = 0, FP = 0, FN = 0;

    for (const auto& entry : addressToFeatureMap) {
        uint64_t addr = entry.first;
        const std::vector<float>& vec = entry.second;

        // Get label
       
        size_t label = (optimalDeadCheck(addr) == 1) ? 1 : 0;

        // Prepare input features (convert float to double)
        std::vector<double> input(vec.begin(), vec.end());

        // Predict
        size_t prediction = 0;
        //size_t prediction = predictHt(ht, input.data(), input.size());
        // Update stats
        if (prediction == 1 && label == 1) TP++;
        else if (prediction == 0 && label == 0) TN++;
        else if (prediction == 1 && label == 0) FP++;
        else if (prediction == 0 && label == 1) FN++;
    }

    // Compute and display metrics
    size_t total = TP + TN + FP + FN;
    double accuracy  = total ? (100.0 * (TP + TN)) / total : 0.0;
    double precision = (TP + FP) ? (100.0 * TP) / (TP + FP) : 0.0;
    double recall    = (TP + FN) ? (100.0 * TP) / (TP + FN) : 0.0;
    double f1        = (precision + recall) ? (2 * precision * recall) / (precision + recall) : 0.0;

    std::cout << "\n=== Epoch Prediction Evaluation on optimal At requests "<<myIoCount<<"\n";
    std::cout << "Total Samples: " << total << "\n";
    std::cout << "TP: " << TP << "  FP: " << FP << "  FN: " << FN << "  TN: " << TN << "\n";
   // std::cout << std::fixed << std::setprecision(2);
    std::cout << "Accuracy : " << accuracy << "%\n";
    std::cout << "Precision: " << precision << "%\n";
    std::cout << "Recall   : " << recall << "%\n";
    std::cout << "F1 Score : " << f1 << "%\n";
}
void ICL::TestPrediction(uint64_t address, uint64_t size, bool isWrite, uint64_t requestCounter) {
    std::vector<float> featureVec = extractFeatureVector(address, (size * 4096), isWrite, requestCounter);
    // this statement has to be changed
    std::vector<double> inputFeatures(featureVec.begin(), featureVec.end());
    //  std::cout << "[ "<<address<<",";
    // for (size_t i = 0; i < inputFeatures.size(); ++i) {
    //     std::cout << inputFeatures[i];
    //     if (i != inputFeatures.size() - 1) {
    //         std::cout << ", ";q
    //     }
    // }
    // std::cout << " ] "  ;

    PredictionStats.totalRequests += size;
//double output[2] = {0.0, 0.0};
//predictedScoreByDT(inputFeatures.data(), output);
    // if (!globalBypassFlag)
    //     return;
// if(requestCounter % 100000 == 0)
// {
//   PrintPredictionStats();
// }
//predict(dt, inputFeatures.data(), inputFeatures.size());
    size_t prediction = 0;
    //size_t prediction = predictHt(ht, inputFeatures.data(), inputFeatures.size());
   // size_t prediction=(output[1] > output[0]) ? 1 : 0;
        //size_t actual = optimalDeadCheck(address); // 1: dead, 0: live
        int freq = addressFrequencyMap[address];
    
          size_t actual =  (freq == 1) ? 1 : 0;
           addressFrequencyMap[address]++;
    //std::cout<<" output [1] "<< " "<<output[1]<<" ouput [0] "<< " "<<output[0]<<"  Prediction dt  "<<" "<<prediction<<"  Prediction mp  "<<prediction1<<" opt "<<actual<<"\n";
     
   // size_t actual = optimalDeadCheck(address); // 1: dead, 0: live

    if (prediction == actual) {
        PredictionStats.predictionHits += size;
        if (prediction == 1)
            PredictionStats.truePositives += size;
        else
            PredictionStats.trueNegatives += size;
    } else {
        PredictionStats.predictionMisses += size;
        if (prediction == 1)
            PredictionStats.falsePositives += size;
        else
            PredictionStats.falseNegatives += size;
    }
}
void ICL::PrintPredictionStats() {
    size_t TP = PredictionStats.truePositives;
    size_t TN = PredictionStats.trueNegatives;
    size_t FP = PredictionStats.falsePositives;
    size_t FN = PredictionStats.falseNegatives;

    double accuracy = 0.0, precision = 0.0, recall = 0.0;
    size_t total = TP + TN + FP + FN;

    if (total > 0)
        accuracy = static_cast<double>(TP + TN) / total * 100.0;

    if ((TP + FP) > 0)
        precision = static_cast<double>(TP) / (TP + FP) * 100.0;

    if ((TP + FN) > 0)
        recall = static_cast<double>(TP) / (TP + FN) * 100.0;

    std::cout << "===== Prediction Statistics =====\n";
    std::cout << "Total Requests      : " << PredictionStats.totalRequests << "\n";
    std::cout << "Prediction Hits     : " << PredictionStats.predictionHits << "\n";
    std::cout << "Prediction Misses   : " << PredictionStats.predictionMisses << "\n";
    std::cout << "True Positives      : " << TP << "\n";
    std::cout << "True Negatives      : " << TN << "\n";
    std::cout << "False Positives     : " << FP << "\n";
    std::cout << "False Negatives     : " << FN << "\n";
    std::cout << "Accuracy            : " << accuracy << " %\n";
    std::cout << "Precision           : " << precision << " %\n";
    std::cout << "Recall              : " << recall << " %\n";
}
void ICL::InitializeTrainingFilePath(const std::string& externalFileName) {
    std::string filename = externalFileName;
    std::cout<<" externalFile "<< externalFileName<<"\n";
    size_t lastSlash = filename.find_last_of("/\\");
    if (lastSlash != std::string::npos) {
        filename = filename.substr(lastSlash + 1);
    }

    // Optional: Change extension to .csv (uncomment if needed)
    // size_t lastDot = filename.find_last_of('.');
    // if (lastDot != std::string::npos) {
    //     filename = filename.substr(0, lastDot) + ".csv";
    // } else {
    //     filename += ".csv";
    // }

    trainingFilePath = "/home/waqar/MLCache/ESL/trainingFiles/newTraining/" + filename;
    std::cout<<" TrainingPath "<< trainingFilePath<<"\n";
    //std::exit(0);
}

std::vector<float> ICL::extractFeatureVector(uint64_t address, uint64_t size, bool isWrite, uint64_t requestCounter) {
    std::vector<float> features;

    uint64_t page_offset = address % 4096;
    uint64_t page_index = address / 4096;
    uint64_t extended_page_index = address / (4096 * 4096);
    uint64_t mod_256 = address % 256;
    uint64_t size_in_pages = (size + 4095) / 4096;
    uint64_t access_type = isWrite ? 1 : 0;

    // Bit entropy (count of 1s in binary)
    uint64_t bit_entropy = __builtin_popcountll(address);
    uint64_t bit_parity = bit_entropy % 2;

    // Neighbor access density
    int neighbor_range = 2;
    int neighbor_access_density = 0;
    for (const auto &recent_addr : accessQueueSlidingWindow) {
        uint64_t recent_page = recent_addr / 4096;
        if (std::abs((int64_t)recent_page - (int64_t)page_index) <= neighbor_range) {
            neighbor_access_density++;
        }
    }

    // Distance to last similar mod256 access
    int64_t distance_to_similar = -1;
    if (lastAccessDP.count(mod_256)) {
        distance_to_similar = requestCounter - lastAccessDP[mod_256];
    }
    lastAccessDP[mod_256] = requestCounter;

    // Maintain sliding window
    accessQueueSlidingWindow.push_back(address);
    if (accessQueueSlidingWindow.size() > 500)
        accessQueueSlidingWindow.pop_front();

  
      //  auto it = addressFreqMap.find(address);
      //   int freq = (it != addressFreqMap.end()) ? it->second.first : 0;
    features.push_back(static_cast<float>(mod_256));                // address_mod_256
    features.push_back(static_cast<float>(page_offset));            // address_page_offset
    features.push_back(static_cast<float>(page_index));             // address_page_index
    features.push_back(static_cast<float>(extended_page_index));    // extended_address_page_index
    features.push_back(static_cast<float>(bit_entropy));            // bit_entropy
    features.push_back(static_cast<float>(bit_parity));             // bit_parity
    features.push_back(static_cast<float>(access_type));            // access_type
    features.push_back(static_cast<float>(neighbor_access_density));// neighbor_access_density
    features.push_back(static_cast<float>(distance_to_similar));    // distance_to_similar_mod256
    features.push_back(static_cast<float>(size));                   // request_size
    features.push_back(static_cast<float>(size_in_pages));    
    //features.push_back(static_cast<float>(freq));      // request_size_in_pages

    return features;
}
void printAccessCountStats() {
    size_t totalAddresses = ApplicationLevelAccessMap.size();
    size_t singleAccessCount = 0;

    for (const auto& entry : ApplicationLevelAccessMap) {
        if (entry.second.accessCount == 1) {
            ++singleAccessCount;
        }
    }

    std::cout << "TotalApplicatioinaddresses: " << totalAddresses << std::endl;
    std::cout << "ApplicationDeadPage: " << singleAccessCount << std::endl;
}
void ICL::printStatsML(iofeatures iorequest) {
  std::cout << "LPA: " << iorequest.lpa << ", Freq: " << iorequest.frequency
            << ", Dist: " << iorequest.distance
            << ",LastDist: " << iorequest.lastDistance
            << ", Rec: " << iorequest.recency
            << ", Per: " << iorequest.periodValue
            << ", Size: " << (iorequest.AccessSize)
            << ", Unique: " << uniqueAddress.size()
            << ", Proportion: " << (float)uniqueAddress.size() / myIoCount
            << ", IOSeq: " << myIoCount << ", Opcode "
            << (iorequest.flagReadWrite ? "Write" : "Read")
            << ", AccCount: " << iorequest.accessCount << "\n";
}
void ICL ::handleMLCodeGeneration() {
  // Step 1: Call the Python script to generate the C code
  // Open a file for writing
  std::string filename = externalFileName;
  size_t lastSlash = filename.find_last_of("/\\");
  if (lastSlash != std::string::npos) {
    filename = filename.substr(lastSlash + 1);  // Extract filename
  }
  std::string fullFilePath = "/home/waqar/MLCache/HILProfiling/";
  //  std::string IntermediateFile =
  //  "/home/waqar/MLCache/HM_intermediateFiles/";
  fullFilePath += filename;
  //  IntermediateFile += std::to_string(caching.fileIndex++) + "_" + filename;;

  std::cout << "\n Handling the IO" << endl;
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
  printf("QueueSize %ld \n", labeledRequestQueue.size());
  std::queue<iofeatures> tempQueue = labeledRequestQueue;

  // Iterate through the temporary queue
  while (!tempQueue.empty()) {
    iofeatures features = tempQueue.front();
    tempQueue.pop();

    // Write the fields to the fileq
    outFile << features.lpa << "," << features.frequency << ","
            << features.recency << "," << features.periodValue << ","
            << features.distance << "," << features.accessCount << ","
            << features.AccessSize << "," << features.label << std::endl;

    std::cout << features.lpa << "," << features.frequency << ","
              << features.recency << "," << features.periodValue << ","
              << features.distance << "," << features.accessCount << ","
              << features.AccessSize << "," << features.label << std::endl;
  }

  // Close the file
  outFile.close();
  // intermeidateFilePointer.close();
  //std::exit(0);
}
void ICL::write(Request &req, uint64_t &tick) {
 // accessCountBucket[req.range.slpn]++;
 //addressHistory.push_back(req.range.slpn);
  // if(myIoCount == 1 && !isTraining)
  // {
  //     score("/home/waqar/MLCache/ESL/trainingFiles/newTraining/trainingFile.txt");
  // }
  uint64_t beginAt;
  uint64_t finishedAt = tick;
  uint64_t reqRemain = req.length;
  Request reqInternal;
  reqInternal.reqID = req.reqID;
  reqInternal.offset = req.offset;
  uint64_t startWriteTime = tick;
  // std::cout<<" Length "<< req.length<<" nlp "<<req.range.nlp<<"\n";
  globalBypassFlag = false;
    // FeatureEngineeringAndTraining(req.range.slpn,req.range.nlp,true,myIoCount);


 // ReuseDistanceMap[computeReuseDistance(req.range.slpn, myIoCount)]++;
  // globalBypassFlag =  (extractFeatures(req.range.slpn,req.range.nlp, true) &&
  // false);
// ApplicationLevelAccessMap[req.range.slpn].accessCount++;
//   ApplicationLevelAccessMap[req.range.slpn].accessSize += (4096 * req.range.nlp);
//   if(ApplicationLevelAccessMap[req.range.slpn].accessCount == 1)
//   {
//     ApplicationLevelAccessMap[req.range.slpn].firstTimeSize = (4096 * req.range.nlp);
//   }
//  if (isTraining) {
//     TrainFeatureToFile(req.range.slpn, req.range.nlp, true, myIoCount);
// } else {
//     TestPrediction(req.range.slpn, req.range.nlp, true, myIoCount);
// }
//TrainFeatureToFile(req.range.slpn, req.range.nlp, true, myIoCount);
  for (uint64_t i = 0; i < req.range.nlp;
       i++) {  // iteratively break each IO requests in small parts of each page
               // size
    beginAt = tick;

    reqInternal.reqSubID = i + 1;
    reqInternal.range.slpn = req.range.slpn + i;
    reqInternal.length = MIN(reqRemain, logicalPageSize - reqInternal.offset);
    iclRequests++;
    iclCount++;
        accessCountBucket[req.range.slpn]++;
    if (victimSelectionPolicy == 4) {
      // pCache->writeForCachedGC(reqInternal,beginAt);q
      if (useGhostCache) {
        // pCache->writeForCachedGC(reqInternal,beginAt);
        pCache->write(reqInternal, beginAt);
      }
      else {
        pCache->write(reqInternal, beginAt);
      }
    }
    else {
      pCache->write(reqInternal, beginAt);
    }

    if (movePagesToCache.size()) {
      // printf("Here i am checking the actual Size gc %d\n",gcCounter);
      // printf("GCNumber %d Array Size %ld
      // \t",gcCounter,movePagesToCache.size());
      writeToCacheMimic(beginAt);
    }
    reqRemain -= reqInternal.length;
    reqInternal.offset = 0;

    finishedAt = MAX(finishedAt, beginAt);

    // printf("In WriteValue of BeginAt %lu Tick %lu i %lu\n",beginAt,tick,i);
  }

  debugprint(LOG_ICL,
             "WRITE | LCA %" PRIu64 " + %" PRIu64 " | %" PRIu64 " - %" PRIu64
             " (%" PRIu64 ")",
             req.range.slpn, req.range.nlp, tick, finishedAt,
             finishedAt - tick);
  tick = finishedAt;
  tick += applyLatency(CPU::ICL, CPU::WRITE);
  // printf("ICLWriteEntry %lu ExitTick %lu\n",startWriteTime,tick);
  if (tick < writeLastBusyValue) {
    myBusyArray[1]++;
    return;
  }
  if (startWriteTime < writeLastBusyValue) {
    totalWriteTime += tick - writeLastBusyValue;
  }
  else {
    totalWriteTime += tick - startWriteTime;
  }

  writeLastBusyValue = tick;
}

void ICL::flush(LPNRange &range, uint64_t &tick) {
  uint64_t beginAt = tick;

  pCache->flush(range, tick);

  debugprint(LOG_ICL,
             "FLUSH | LCA %" PRIu64 " + %" PRIu64 " | %" PRIu64 " - %" PRIu64
             " (%" PRIu64 ")",
             range.slpn, range.nlp, beginAt, tick, tick - beginAt);

  tick += applyLatency(CPU::ICL, CPU::FLUSH);
}

void ICL::trim(LPNRange &range, uint64_t &tick) {
  uint64_t beginAt = tick;

  pCache->trim(range, tick);

  debugprint(LOG_ICL,
             "TRIM  | LCA %" PRIu64 " + %" PRIu64 " | %" PRIu64 " - %" PRIu64
             " (%" PRIu64 ")",
             range.slpn, range.nlp, beginAt, tick, tick - beginAt);

  tick += applyLatency(CPU::ICL, CPU::TRIM);
}

void ICL::format(LPNRange &range, uint64_t &tick) {
  uint64_t beginAt = tick;

  pCache->format(range, tick);

  debugprint(LOG_ICL,
             "FORMAT| LCA %" PRIu64 " + %" PRIu64 " | %" PRIu64 " - %" PRIu64
             " (%" PRIu64 ")",
             range.slpn, range.nlp, beginAt, tick, tick - beginAt);

  tick += applyLatency(CPU::ICL, CPU::FORMAT);
}
long long ICL ::computeReuseDistance(uint64_t address,
                                     uint64_t sequenceNumber) {
  long long int reuseDistance = -1;  // Default if first access

  if (lastAccess.find(address) != lastAccess.end()) {  // If seen before
    uint64_t prevIndex = lastAccess[address];

    // Count unique addresses between accesses
    unordered_set<uint64_t> tempSet;
    for (auto it = lastAccess.begin(); it != lastAccess.end(); it++) {
      if (it->second > prevIndex && it->second < sequenceNumber) {
        tempSet.insert(it->first);
      }
    }
    reuseDistance = tempSet.size();
  }

  // Update last access index
  lastAccess[address] = sequenceNumber;
  // printf("ReuseDistance %lld Req %lu\n",reuseDistance,iclRequests);
  return reuseDistance;  // Returns -1 if first access, otherwise reuse distance
}

long long ICL ::getNewReuseDistance(uint64_t address, uint64_t sequenceNumber) {
  std::vector<uint64_t> elementsBetween;
  bool firstimAccess = false;
  if (addressMap.find(address) != addressMap.end()) {
    // Address found: fetch the previous sequence number

    uint64_t previousSequence = addressMap[address]->second;

    // Collect elements between previous and current sequence numbers
    for (auto it = sequenceList.begin(); it != sequenceList.end(); ++it) {
      if (it->second > previousSequence && it->second < sequenceNumber) {
        elementsBetween.push_back(it->first);  // Collect addresses in range
      }
    }

    // Update the sequence number in the list and map
    sequenceList.erase(addressMap[address]);
    addressMap[address] =
        sequenceList.emplace(sequenceList.end(), address, sequenceNumber);
  }
  else {
    // Address not found: insert new address
    firstimAccess = true;
    addressMap[address] =
        sequenceList.emplace(sequenceList.end(), address, sequenceNumber);
  }
  // for(int address:elementsBetween)
  // {
  //     std::cout << address << " ";
  // }
  // printf("\n");
  if (firstimAccess) {
    return -1;
  }
  else {
    return elementsBetween.size();
  }
}
void ICL::writeToCacheMimic(uint64_t &tick)  // here i am write the request from
                                             // the block to the cache..
{
  uint64_t beginAt;
  uint64_t finishedAt = tick;
  uint64_t i = 0;
  uint64_t t = tick;
  SimpleSSD::ICL::Request request;
  // printf("Before the Loop IclCount %lu Tick %lu\n\n",iclCount,tick);
  gcinformation.nandWrite = movePagesToCache.size();
  gcInProgress = true;
  // printf("pages moved to Cache %ld GC Count %d
  // Beofre\n",movePagesToCache.size(),gcCounter);
  if (movePagesToCache.size() > maxpageMovedInGC) {
    maxpageMovedInGC = movePagesToCache.size();
  }
  int pagesMovedInOneGC = 0;
  while (!movePagesToCache.empty()) {
    beginAt = tick;
    uint64_t element = movePagesToCache.front();  // Get the front element
    movePagesToCache.erase(
        movePagesToCache.begin());  // Remove the front element
    request.reqSubID = i++;
    request.range.slpn = element;  // Change is done
    request.length = logicalPageSize;
    request.offset = 0;
    request.BlockId = victimBlockNumber;
    request.loadedFromBlock = true;
    // printf("Writing %lu and SizeOfBlocksPages
    // %ld\n",element,movePagesToCache.size());
    // pCache->writeBlockToCache(request, beginAt);// assigning the request to
    // theDRAM// new pCache->write(request, beginAt);
    if (useGhostCache) {
      pCache->writeBlockToCache(request,
                                beginAt);  // code for handling ghost cache
    }
    else {
      pCache->writeVictimPagesToCache(request,
                                      beginAt);  // code for handiling CAGC
      // pCache->write(request,beginAt);
    }
    // pCache->writeVictimPagesToCache(request,beginAt);
    pagesMovedInOneGC++;
    finishedAt = MAX(finishedAt, beginAt);
    tick = finishedAt;
    tick += applyLatency(CPU::ICL, CPU::WRITE);
  }
  // printf("After the Loop IclCount %lu Tick %lu\n\n",iclCount,tick);
  // printf(" Pages Moved %d GCNumb %d\n",pagesMovedInOneGC, gcCounter);
  if (movePagesToCache.size() == 0) {
    putPagesInCache = false;
    gcInProgress = false;
    // return;
  }
  // tick = finishedAt;
  // tick += applyLatency(CPU::ICL, CPU::WRITE);
  gcinformation.dramWriteTime = tick - t;

  gcInvocationBucket[gcCounter] = gcinformation;
  CachedGcCompleted++;
  gcInProgress = false;
  // printf("pages moved to Cache %ld GC Count %d
  // After\n",movePagesToCache.size(),gcCounter);

  return;
}
void ICL::computerCDF() {
  long long totalReusedAccesses = 0;
  std::map<uint64_t, long long> reuseBins;  // Stores reuse distance bins
    uint32_t totalEntries = 0;
    uint32_t oneTimeReuse = 0;
  // Predefined bins
  std::vector<long long> binRanges = {
      10, 20, 50, 100, 200, 500, 2000, 10000, 20000, 50000, 100000, INT_MAX};

  // Collect reuse distances into bins (ignore -1)
  for (const auto &entry : ReuseDistanceMap) {
    totalEntries++;
    if (entry.first != -1LL) {  // Exclude first-time accesses
      totalReusedAccesses += entry.second;
      for (long long bin : binRanges) {
        if (entry.first <= bin) {
          reuseBins[bin] += entry.second;
          break;
        }
      }
    }
    else{
      oneTimeReuse++;
    }
  }

  // Compute and print CDF
  long long cumulativeSum = 0;
  printf("AllRequests %u OneTime %u\n",totalEntries,oneTimeReuse);
  std::cout << "\n=== Cumulative Distribution Function (CDF) ===\n";
  for (int bin : binRanges) {
    cumulativeSum += reuseBins[bin];
    double cdf = (double)cumulativeSum / totalReusedAccesses;
    std::cout << "Reuse Distance ≤ " << bin << " -> CDF: " << cdf << std::endl;
  }
}
void ICL::precessBucketStats(uint32_t currentBucket, uint64_t lpn) {
  if (lastAccessBucket.find(lpn) != lastAccessBucket.end()) {
    uint32_t previousBucket = lastAccessBucket[lpn];
    if (currentBucket == previousBucket) {
      // Address remained in the same bucket
      bucketTransitionCount["same"]++;
    }
    else if (currentBucket > previousBucket) {
      // Address moved to a higher bucket
      bucketTransitionCount["higher"]++;
    }
    else {
      // Address moved to a lower bucket
      bucketTransitionCount["lower"]++;
    }
  }
  else {
    // First-time access for this address
    bucketTransitionCount["firstTime"]++;
  }
}
bool ICL::processAddress(iofeatures req) {
  long long reuseDistance =
      getNewReuseDistance(req.lpa, myIoCount);  // this gives us reuse distance
  bool bypassLabel = false;
  FeatureSet f1;
  ReuseFeatureSet r1;

  uint32_t currentBucket = 0;
  long long int cacheWaySizeLL =
      static_cast<long long int>(67108864 / 4096);  // Cast once

  if (reuseDistance < 1) {  // put the reuseDistance in buckets
    currentBucket = 0;
    if (reuseDistance == 0) {
      ReuseDistanceMap[0]++;
    }
    else {
      ReuseDistanceMap[999]++;
    }
  }
  else if ((reuseDistance >= 1) && (reuseDistance < (cacheWaySizeLL / 8))) {
    currentBucket = cacheWaySizeLL / 8;
    ReuseDistanceMap[currentBucket]++;
  }
  else if ((reuseDistance >= (cacheWaySizeLL / 8)) &&
           (reuseDistance < (cacheWaySizeLL / 4))) {
    currentBucket = cacheWaySizeLL / 4;
    ReuseDistanceMap[currentBucket]++;
  }
  else if ((reuseDistance >= (cacheWaySizeLL / 4)) &&
           (reuseDistance < (cacheWaySizeLL / 2))) {
    currentBucket = cacheWaySizeLL / 2;
    ReuseDistanceMap[currentBucket]++;
  }
  else if ((reuseDistance >= (cacheWaySizeLL / 2)) &&
           (reuseDistance < cacheWaySizeLL)) {
    currentBucket = cacheWaySizeLL;
    ReuseDistanceMap[currentBucket]++;
  }
  else if ((reuseDistance >= cacheWaySizeLL) &&
           (reuseDistance < (cacheWaySizeLL * 2))) {
    currentBucket = cacheWaySizeLL * 2;
    ReuseDistanceMap[currentBucket]++;
  }
  else if ((reuseDistance >= (cacheWaySizeLL * 2)) &&
           (reuseDistance <= (cacheWaySizeLL * 4))) {
    currentBucket = cacheWaySizeLL * 4;
    ReuseDistanceMap[currentBucket]++;
  }
  else if ((reuseDistance >= (cacheWaySizeLL * 4)) &&
           (reuseDistance <= (cacheWaySizeLL * 8))) {
    currentBucket = cacheWaySizeLL * 8;
    ReuseDistanceMap[currentBucket]++;
  }
  else {
    currentBucket = cacheWaySizeLL * 16;
    ReuseDistanceMap[currentBucket]++;
  }
  //*******************************************************************

  precessBucketStats(
      currentBucket,
      req.lpa);  // this function gives you information about which address
                 // belong to same bucket after re access
  lastAccessBucket[req.lpa] = currentBucket;

  f1.frequency = req.frequency;
  f1.recency = req.recency;
  f1.period = req.periodValue;
  f1.reuseDistance = reuseDistance;
  f1.accessCount = req.accessCount;
  f1.size = req.AccessSize;
  f1.ReadWriteFlag = req.flagReadWrite;
  f1.CurrentRequest = myIoCount;
  f1.CurrentICL = iclCount;
  // lastAccessPosition[req.lpa] = uniqueAddress.size();
  if ((f1.frequency == 0) && (f1.reuseDistance == -1) && (!f1.ReadWriteFlag)) {
    requestClassificationCount[6]++;
  }
  requestClassificationCount[0]++;
  if ((f1.reuseDistance == -1) &&
      (!f1.ReadWriteFlag))  // dead on arrival ///&& (f1.size > 1) // a&&
                            // (f1.size > 1) all firstTime access to the flash
  {
    bypassLabel = true;
    requestClassificationCount[1]++;  // firsttimeer
    // std::cout<< " ### LPN ### "<<req.lpa <<" reuseDistance
    // "<<f1.reuseDistance<<" frequency "<<f1.frequency<<(f1.ReadWriteFlag ? " W
    // " : " R ")<<std::endl;
  }
  else if ((f1.reuseDistance > reuseDistanceClassification) &&
           (!f1.ReadWriteFlag))  // more than  cache size;
  {
    bypassLabel = true;
    requestClassificationCount[2]++;  // more reuseDistace
    // std::cout<< " *****LPN **** "<<req.lpa <<" reuseDistance
    // "<<f1.reuseDistance<<" frequency "<<f1.frequency<<(f1.ReadWriteFlag ? " W
    // " : " R ")<<std::endl;
  }
  else {
    bypassLabel = false;
    requestClassificationCount[3]++;
    // std::cout<< " $$$$ LPN $$$ "<<req.lpa <<" reuseDistance
    // "<<f1.reuseDistance<<" frequency "<<f1.frequency<< (f1.ReadWriteFlag ? "
    // W " : " R ")<<std::endl;
  }
  f1.label = bypassLabel;
  addressFeatures[req.lpa].push_back(f1);
  //******************************************************
  r1.reuseDistance = f1.reuseDistance;
  r1.frequency = f1.frequency;
  r1.recency = f1.recency;
  r1.period = f1.period;
  r1.size = f1.size;
  r1.accessCount = f1.accessCount;
  r1.CurrentRequest = f1.CurrentRequest;
  r1.ReadWriteFlag = f1.ReadWriteFlag;
  r1.label = f1.label;
  r1.CurrentICL = f1.CurrentICL;
  r1.bucket = currentBucket;
  //******************************************** */ */

  if (req.flagReadWrite) {  // Write request
    WriteCountPerBucket[currentBucket]++;
  }
  else {  // Read request
    ReadCountPerBucket[currentBucket]++;
  }
  for (uint64_t i = 0; i < r1.size; i++) {
    addressDistanceMapForReuse[req.lpa + i] = r1;
  }

  return bypassLabel;
}

void ICL::printReuseDistanceStats() {
  std::cout << "\nReuse Distance buckets before Entring the Cache\n";
  uint64_t bucketSum = 0;
  uint64_t readCount = 0;
  uint64_t writeCount = 0;
  printf("Tpredictions %u TrueDeadPagePred %u truePredPercentage %f HistoryBasedDead %u\n", deadpagePredictions.totalRequestedPredictions,deadpagePredictions.totalTruePredictions, (float)deadpagePredictions.totalTruePredictions/deadpagePredictions.totalRequestedPredictions,deadpagePredictions.totalHistoryBasedTruePredictions);

  for (const auto &bucket : ReuseDistanceMap) {
    readCount = writeCount = 0;
    auto readIter = ReadCountPerBucket.find(bucket.first);
    if (readIter != ReadCountPerBucket.end()) {
      readCount = readIter->second;
    }
    auto writeIter = WriteCountPerBucket.find(bucket.first);
    if (writeIter != WriteCountPerBucket.end()) {
      writeCount = writeIter->second;
    }
    std::cout << "Bucket: " << bucket.first << ", Count: " << bucket.second
              << ", readS: " << readCount << ", writes: " << writeCount << "\n";
    bucketSum += bucket.second;
  }
  std::cout << "TotalBucketSum  " << bucketSum << "\n";
  bucketSum = 0;

  std::cout << "Requests: " << requestClassificationCount[0]
            << ", DeadOnArrival: " << requestClassificationCount[1]
            << ", DeadOnArrivalConfirm: " << requestClassificationCount[6]
            << ", bypassed: " << requestClassificationCount[2]
            << ",NoBypass: " << requestClassificationCount[3] << "\n";
  std::cout << "Bypass %: "
            << float(requestClassificationCount[1] +
                     requestClassificationCount[2]) /
                   requestClassificationCount[0]
            << "\n";
  uint32_t totalReaccesses = bucketTransitionCount["same"] +
                             bucketTransitionCount["higher"] +
                             bucketTransitionCount["lower"];
  double percentageSame =
      (bucketTransitionCount["same"] / (double)totalReaccesses) * 100.0;
  double percentageHigher =
      (bucketTransitionCount["higher"] / (double)totalReaccesses) * 100.0;
  double percentageLower =
      (bucketTransitionCount["lower"] / (double)totalReaccesses) * 100.0;

  std::cout << "Percentage same bucket: " << percentageSame << "%" << std::endl;
  std::cout << "Percentage higher bucket: " << percentageHigher << "%"
            << std::endl;
  std::cout << "Percentage lower bucket: " << percentageLower << "%"
            << std::endl;
//             std::string filename = externalFileName;

//     // Strip path
//     size_t lastSlash = filename.find_last_of("/\\");
//     if (lastSlash != std::string::npos) {
//         filename = filename.substr(lastSlash + 1);
//     }

//     // Construct full training file path
//     std::string NewtrainingFilePath = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICL/" + filename;
//           std::ofstream outFile(NewtrainingFilePath);
    
//     if (!outFile.is_open()) {
//         std::cerr << "Error: Could not open file " << filename << " for writing.\n";
//         return;
//     }

//     // for (const auto& iter : accessCountBucket) {
//     //     outFile << iter.first << "," << iter.second << "\n";
//     // }
// for (const auto& addr : addressHistory) {
//         outFile << addr << "\n";
//     }
//     outFile.close();
  // std::cout << "\nAddress Features:\n";
  // for (const auto& entry : addressFeatures) {
  //     uint64_t lpn = entry.first;
  //     std::cout << "LPN: " << lpn << " -> ";
  //     for (const auto& features : entry.second) {
  //         std::cout << "[ " << features.frequency
  //                   << ",  " << features.reuseDistance
  //                   << ",  " << features.recency
  //                   << ", " << features.period
  //                   << ",  " << features.accessCount
  //                   << ",  " << features.size
  //                   << ", " << (features.ReadWriteFlag ? "W" : "R")
  //                   << ",  " << features.CurrentRequest
  //                    << ",  " << features.CurrentICL
  //                   << ", " << (features.label ? "1" : "0")
  //                   << "] ";
  //     }
  //     std::cout << "\n";
  // }
}

void ICL::getLPNInfo(uint64_t &t, uint32_t &s) {
  t = totalLogicalPages;
  s = logicalPageSize;
}

uint64_t ICL::getUsedPageCount(uint64_t lcaBegin, uint64_t lcaEnd) {
  uint32_t ratio = pFTL->getInfo()->ioUnitInPage;

  return pFTL->getUsedPageCount(lcaBegin / ratio, lcaEnd / ratio) * ratio;
}

void ICL::getStatList(std::vector<Stats> &list, std::string prefix) {
  pCache->getStatList(list, prefix + "icl.");
  pDRAM->getStatList(list, prefix + "dram.");
  pFTL->getStatList(list, prefix);
}

void ICL::getStatValues(std::vector<double> &values) {
  /// printReuseDistanceMap();
  //FlushFeatureMapToFile();
  printReuseDistanceStats();
  PrintPredictionStats();
 // computerCDF();
 printAccessCountStats();
  pCache->getStatValues(values);
  pDRAM->getStatValues(values);
  pFTL->getStatValues(values);
  pCache->genericCacheStats();
}
void ICL::printReuseDistanceMap() {
  for (auto i : ReuseDistanceMap) {
    std::cout << i.first << " , " << i.second << endl;
  }
}
void ICL::resetStatValues() {
  pCache->resetStatValues();
  pDRAM->resetStatValues();
  pFTL->resetStatValues();
}

}  // namespace ICL

}  // namespace SimpleSSD
