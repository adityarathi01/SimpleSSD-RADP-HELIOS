# PHFTL Integration - Complete Guide

## Files Created (7 new files)

1. ✅ `simplessd/ftl/phftl_model.hh` - GRU model header
2. ✅ `simplessd/ftl/phftl_model.cc` - GRU implementation  
3. ✅ `simplessd/ftl/phftl_trainer.hh` - Online trainer header
4. ✅ `simplessd/ftl/phftl_trainer.cc` - Training implementation
5. ✅ `simplessd/ftl/phftl_threshold.hh` - Threshold adjuster header
6. ✅ `simplessd/ftl/phftl_threshold.cc` - Threshold implementation
7. ✅ `simplessd/ftl/phftl_metadata.hh` - Metadata management

All files are created in: `/home/aditya/WaqarsCopy/simplessd/ftl/`

## Required Manual Changes

### File 1: `page_mapping.hh`

Add these includes after existing includes:
```cpp
#include "ftl/phftl_model.hh"
#include "ftl/phftl_trainer.hh"
#include "ftl/phftl_threshold.hh"
#include "ftl/phftl_metadata.hh"
```

Add these member variables in private section:
```cpp
// PHFTL components
bool enablePHFTL;
GRUModel gru_model;
PHFTLTrainer *trainer;
ThresholdAdjuster *threshold_adjuster;
MetadataManager metadata_manager;
uint64_t global_write_counter;
uint64_t global_read_counter;
std::vector<uint32_t> short_living_blocks;
std::vector<uint32_t> long_living_blocks;

// Helper functions
FeatureVector extractFeatures(uint64_t lpn, const Request &req);
uint32_t getShortLivingBlock(Bitset &iomap);
uint32_t getLongLivingBlock(Bitset &iomap);
```

### File 2: `page_mapping.cc`

1. **Constructor**: Initialize PHFTL variables
2. **initialize()**: Setup PHFTL pools after warmup
3. **writeInternal()**: Add prediction and training logic
4. **Add helper functions**: extractFeatures, getShortLivingBlock, etc.

See detailed code in artifact files for exact implementation.

## Compilation

Add to CMakeLists.txt:
```cmake
simplessd/ftl/phftl_model.cc
simplessd/ftl/phftl_trainer.cc
simplessd/ftl/phftl_threshold.cc
```

## Testing

Run simulation and look for:
```
=== Initializing PHFTL ===
[PHFTL] Training at write 51200
[PHFTL Trainer] Training complete. Accuracy: 87.5%
```
