import sys
import os
import math
from collections import defaultdict
import glob

def classify_log_oracle(invalidation_time, num_log_segments=10):
    if invalidation_time == float('inf'):
        return num_log_segments - 1
    
    segment_number = 0
    threshold = 4
    while segment_number < num_log_segments - 2 and invalidation_time > threshold:
        threshold *= 4
        segment_number += 1
    return segment_number

def analyze_single_trace(file_path, region_size=256, num_log_segments=10):
    regions = defaultdict(lambda: defaultdict(int))
    try:
        with open(file_path, 'r') as f:
            for line in f:
                parts = line.split()
                if not parts: continue
                try:
                    lpn = int(parts[0])
                    req_ids = [int(p) for p in parts[1:]]
                except ValueError: continue
                
                region_id = lpn // region_size
                for i in range(len(req_ids)):
                    invalidation_time = (req_ids[i+1] - req_ids[i]) if i + 1 < len(req_ids) else float('inf')
                    segment = classify_log_oracle(invalidation_time, num_log_segments)
                    regions[region_id][segment] += 1
    except Exception as e:
        return None

    if not regions: return None

    total_regions = len(regions)
    purity_90 = 0
    purity_75 = 0
    
    for rid in regions:
        seg_counts = regions[rid]
        total_writes = sum(seg_counts.values())
        if total_writes == 0: continue
        major_seg = max(seg_counts, key=seg_counts.get)
        purity = (seg_counts[major_seg] / total_writes) * 100
        if purity >= 90: purity_90 += 1
        elif purity >= 75: purity_75 += 1

    return {
        "filename": os.path.basename(file_path),
        "total_regions": total_regions,
        "high_purity": purity_90,
        "mostly_pure": purity_75,
        "high_pwrc": (purity_90 / total_regions) * 100 if total_regions > 0 else 0,
        "mostly_pwrc": (purity_75 / total_regions) * 100 if total_regions > 0 else 0
    }

def run_batch(directory_path, region_size=256, num_log_segments=10):
    files = glob.glob(os.path.join(directory_path, "*_reqids.txt"))
    results = []
    
    print(f"Analyzing {len(files)} traces in {directory_path}...")
    for f in sorted(files):
        print(f"Processing {os.path.basename(f)}...")
        res = analyze_single_trace(f, region_size, num_log_segments)
        if res:
            results.append(res)
    
    output_file = "all_traces_purity_summary.md"
    with open(output_file, "w") as out:
        out.write(f"# Global Region Purity Analysis Summary\n\n")
        out.write(f"- **Region Size**: {region_size} LPNs\n")
        out.write(f"- **Segment Count**: {num_log_segments} (Base-4 Exponential)\n\n")
        out.write(f"| Trace File | Total Regions | Highly Pure (>=90%) | Mostly Pure (>=75%) | Mixed (<75%) |\n")
        out.write(f"| :--- | :--- | :--- | :--- | :--- |\n")
        
        for r in results:
            mixed_prc = 100 - r["high_pwrc"] - r["mostly_pwrc"]
            out.write(f"| {r['filename']} | {r['total_regions']} | {r['high_pwrc']:.1f}% | {r['mostly_pwrc']:.1f}% | {mixed_prc:.1f}% |\n")
            
    print(f"\nDone! Summary written to {output_file}")

if __name__ == "__main__":
    dir_path = sys.argv[1] if len(sys.argv) > 1 else "/home/aditya/WaqarsCopy/lpn_reqid_traces"
    run_batch(dir_path)
