# Quick Guide: Adding PHFTL Global Knob

## Step 1: Add to global_point.hh

**Location**: `/home/aditya/WaqarsCopy/simplessd/icl/global_point.hh`

**Add this line** at the end, before `#endif // GLOBAL_CACHE_H` (around line 300):

```cpp
// PHFTL control knob
extern bool enablePHFTL;
```

So it looks like:
```cpp
extern int historyAccessCount ;
extern int regionOffSetSize;

// PHFTL control knob
extern bool enablePHFTL;

#endif // GLOBAL_CACHE_H
```

---

## Step 2: Add to global_point.cc

**Location**: `/home/aditya/WaqarsCopy/simplessd/icl/global_point.cc`

Find where all the global variables are defined (should be near the top), and add:

```cpp
// PHFTL control knob
bool enablePHFTL = true;  // Set to true to enable PHFTL, false for baseline
```

---

## Step 3: Use in page_mapping.cc

In your `page_mapping.cc` constructor, change:

```cpp
enablePHFTL(::enablePHFTL),  // Use global knob
```

This will read from the global variable.

---

## Quick Toggle

To switch between PHFTL and baseline:

**Enable PHFTL**:
```cpp
bool enablePHFTL = true;  // in global_point.cc
```

**Disable PHFTL (baseline)**:
```cpp
bool enablePHFTL = false;  // in global_point.cc
```

Then recompile and run!

---

## Alternative: Config File Based

If you want to read from config file instead:

In `global_point.cc`, after config is loaded:
```cpp
// Read from config
enablePHFTL = config.readBoolean(CONFIG_FTL, "ENABLE_PHFTL");
```

Then add to your config file:
```ini
[ftl]
EnablePHFTL = true
```
