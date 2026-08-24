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

def analyze_traces_sweep(directory_path, region_sizes=[8, 16, 32, 64, 128, 256, 512, 1024], num_log_segments=10):
    files = glob.glob(os.path.join(directory_path, "*_reqids.txt"))
    if not files:
        print(f"No traces found in {directory_path}")
        return

    # Results structure: {filename: {region_size: {high_pwrc, mostly_pwrc}}}
    final_results = defaultdict(dict)

    for f_path in sorted(files):
        fname = os.path.basename(f_path)
        print(f"Processing {fname}...")
        
        # Optimize to read once per file.
        regions_data = defaultdict(lambda: defaultdict(lambda: defaultdict(int))) # region_size -> region_id -> segment -> count
        
        try:
            with open(f_path, 'r') as f:
                for line in f:
                    parts = line.split()
                    if not parts: continue
                    try:
                        lpn = int(parts[0])
                        req_ids = [int(p) for p in parts[1:]]
                    except ValueError: continue
                    
                    for rs in region_sizes:
                        region_id = lpn // rs
                        for i in range(len(req_ids)):
                            invalidation_time = (req_ids[i+1] - req_ids[i]) if i + 1 < len(req_ids) else float('inf')
                            segment = classify_log_oracle(invalidation_time, num_log_segments)
                            regions_data[rs][region_id][segment] += 1
        except Exception as e:
            print(f"Error processing {fname}: {e}")
            continue

        for rs in region_sizes:
            rs_regions = regions_data[rs]
            total_regions = len(rs_regions)
            if total_regions == 0: continue
            
            purity_90 = 0
            for rid in rs_regions:
                seg_counts = rs_regions[rid]
                total_writes = sum(seg_counts.values())
                if total_writes == 0: continue
                major_seg = max(seg_counts, key=seg_counts.get)
                purity = (seg_counts[major_seg] / total_writes) * 100
                if purity >= 90: purity_90 += 1
            
            final_results[fname][rs] = {
                "high_pwrc": (purity_90 / total_regions) * 100
            }

    # Generate Markdown Report
    output_file = "region_size_sweep_summary.md"
    with open(output_file, "w") as out:
        out.write("# Region Size Sensitivity Sweep Report\n\n")
        out.write(f"This report compares the **Highly Pure (>=90%)** region percentages across different LPN region sizes.\n\n")
        out.write("| Trace File | 8 LPNs | 16 LPNs | 32 LPNs | 64 LPNs | 128 LPNs | 256 LPNs | 512 LPNs | 1024 LPNs |\n")
        out.write("| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |\n")
        
        for fname in sorted(final_results.keys()):
            row = f"| {fname} "
            for rs in region_sizes:
                val = final_results[fname].get(rs, {}).get("high_pwrc", 0)
                row += f"| {val:.1f}% "
            row += "|"
            out.write(row + "\n")
            
    print(f"\nSweep complete! Summary written to {output_file}")

if __name__ == "__main__":
    dir_path = sys.argv[1] if len(sys.argv) > 1 else "/home/aditya/WaqarsCopy/lpn_reqid_traces"
    analyze_traces_sweep(dir_path)
