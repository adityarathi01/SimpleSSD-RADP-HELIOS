import sys
import os
import math
from collections import defaultdict

def classify_log_oracle(invalidation_time, num_log_segments=10):
    """
    Implements the Base-4 Exponential Mapping logic from page_mapping.cc
    """
    if invalidation_time == float('inf'):
        return num_log_segments - 1
    
    segment_number = 0
    threshold = 4
    # Replicates: while (segmentNumber < numLogSegments - 2 && invalidationTime > threshold)
    while segment_number < num_log_segments - 2 and invalidation_time > threshold:
        threshold *= 4
        segment_number += 1
    return segment_number

def analyze_trace(file_path, region_size=256, num_log_segments=10):
    if not os.path.exists(file_path):
        print(f"Error: File {file_path} not found.")
        return

    print(f"==================================================")
    print(f"REGION PURITY ANALYSIS")
    print(f"==================================================")
    print(f"Trace File:  {os.path.basename(file_path)}")
    print(f"Region Size: {region_size} LPNs")
    print(f"Segments:    {num_log_segments}")
    print(f"Mapping:     Base-4 Exponential")
    print(f"==================================================\n")

    regions = defaultdict(lambda: defaultdict(int)) # region_id -> segment -> count

    # Read the trace file (format: lpn reqid1 reqid2 ...)
    try:
        with open(file_path, 'r') as f:
            for line in f:
                parts = line.split()
                if not parts: continue
                
                try:
                    lpn = int(parts[0])
                    req_ids = [int(p) for p in parts[1:]]
                except ValueError:
                    continue
                
                region_id = lpn // region_size
                
                for i in range(len(req_ids)):
                    if i + 1 < len(req_ids):
                        invalidation_time = req_ids[i+1] - req_ids[i]
                    else:
                        invalidation_time = float('inf')
                    
                    segment = classify_log_oracle(invalidation_time, num_log_segments)
                    regions[region_id][segment] += 1
    except Exception as e:
        print(f"Error reading file: {e}")
        return

    if not regions:
        print("No valid data found in trace.")
        return

    # Processing stats
    total_regions = len(regions)
    purity_99 = 0
    purity_90 = 0
    purity_75 = 0
    mixed = 0
    
    print(f"{'Region ID':<10} | {'Major Seg':<10} | {'Purity %':<10} | {'Distribution (Segment:Count)'}")
    print("-" * 80)
    
    # Sort regions by ID and show a sample
    sorted_rids = sorted(regions.keys())
    sample_size = 30
    
    for i, rid in enumerate(sorted_rids):
        seg_counts = regions[rid]
        total_writes = sum(seg_counts.values())
        if total_writes == 0: continue
        
        major_seg = max(seg_counts, key=seg_counts.get)
        purity = (seg_counts[major_seg] / total_writes) * 100
        
        if purity >= 99: purity_99 += 1
        if purity >= 90: purity_90 += 1
        elif purity >= 75: purity_75 += 1
        else: mixed += 1
        
        if i < sample_size: 
            dist_str = ", ".join([f"S{s}:{c}" for s,c in sorted(seg_counts.items())])
            print(f"{rid:<10} | {major_seg:<10} | {purity:8.1f}% | {dist_str}")
        elif i == sample_size:
            print("...")

    print("-" * 80)
    print(f"SUMMARY STATISTICS ({total_regions} regions analyzed)")
    print("-" * 80)
    print(f"Perfectly Pure (>=99%): {purity_99:5} ({purity_99/total_regions*100:5.1f}%)")
    print(f"Highly Pure (>=90%):    {purity_90:5} ({purity_90/total_regions*100:5.1f}%)")
    print(f"Mostly Pure (>=75%):    {purity_75:5} ({purity_75/total_regions*100:5.1f}%)")
    print(f"Mixed Regions (<75%):   {mixed:5} ({mixed/total_regions*100:5.1f}%)")
    print("-" * 80)
    
    if (purity_90 / total_regions) > 0.7:
        print("CONCLUSION: High spatial-temporal correlation found. RegionML is highly recommended.")
    elif (purity_75 / total_regions) > 0.5:
        print("CONCLUSION: Moderate correlation found. RegionML should be effective but may benefit from smaller regions.")
    else:
        print("CONCLUSION: Low correlation found. Region-based grouping may be blurring hot/cold differences.")

if __name__ == "__main__":
    # Default trace from global_point.cc logic
    default_dir = "/home/aditya/WaqarsCopy/lpn_reqid_traces"
    default_trace = "hm_0_reqids.txt"
    
    trace_path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(default_dir, default_trace)
    
    # Optional region size and segment count
    r_size = int(sys.argv[2]) if len(sys.argv) > 2 else 256
    s_count = int(sys.argv[3]) if len(sys.argv) > 3 else 10
    
    analyze_trace(trace_path, r_size, s_count)
