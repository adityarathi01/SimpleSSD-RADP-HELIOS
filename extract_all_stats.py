import os

def extract_table(lines, start_idx):
    table = []
    # Find the start of data (after the dashed line)
     # header_idx = start_idx + 1
    # sep_idx = start_idx + 2
    
    # We look for the dashed line
    found_sep = False
    for i in range(start_idx, min(start_idx + 10, len(lines))):
        if "---" in lines[i]:
            data_start = i + 1
            found_sep = True
            break
    
    if not found_sep: return []
    
    for i in range(data_start, len(lines)):
        if "---" in lines[i] or "===" in lines[i] or "Total" in lines[i]:
            break
        table.append(lines[i].strip())
    return table

def process_logs(base_dir):
    all_results = {}
    
    for subdir in sorted(os.listdir(base_dir)):
        log_path = os.path.join(base_dir, subdir, "run.log")
        if not os.path.isfile(log_path): continue
        
        with open(log_path, 'r', errors='ignore') as f:
            lines = f.readlines()
            
            motivation_table = []
            heterogeneity_table = []
            total_migrated = "N/A"
            total_gc_blocks = "N/A"
            
            for i, line in enumerate(lines):
                if "GC-Aware Motivation Tracker Stats" in line:
                    motivation_table = extract_table(lines, i)
                if "Total Valid Pages Migrated:" in line:
                    total_migrated = line.split(":")[1].strip()
                
                if "Heterogeneity (SpanRatio) Experiment Stats" in line:
                    heterogeneity_table = extract_table(lines, i)
                if "Total GC Blocks Analyzed:" in line:
                    total_gc_blocks = line.split(":")[1].strip()
            
            if motivation_table or heterogeneity_table:
                all_results[subdir] = {
                    "motivation": motivation_table,
                    "mot_total": total_migrated,
                    "hetero": heterogeneity_table,
                    "het_total": total_gc_blocks
                }
    return all_results

def print_results(results):
    for trace, data in results.items():
        print(f"\n{'='*60}")
        print(f" WORKLOAD: {trace}")
        print(f"{'='*60}")
        
        print("\n[Motivation Tracker Stats]")
        print("Bucket         Migrated Pages      Percentage (%)")
        print("-" * 50)
        for row in data['motivation']:
            print(row)
        print("-" * 50)
        print(f"Total Valid Pages Migrated: {data['mot_total']}")
        
        print("\n[Heterogeneity (SpanRatio) Stats]")
        print("Span Ratio          Block Count    Percentage (%)")
        print("-" * 50)
        for row in data['hetero']:
            print(row)
        print("-" * 50)
        print(f"Total GC Blocks Analyzed: {data['het_total']}")

if __name__ == "__main__":
    import sys
    path = sys.argv[1] if len(sys.argv) > 1 else "/home/aditya/WaqarsCopy/30May_RADP_Heterogeneity_updated"
    data = process_logs(path)
    print_results(data)
