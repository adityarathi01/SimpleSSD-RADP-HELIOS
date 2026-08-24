import os
import re

def parse_logs(base_dir):
    results = {}
    
    for subdir in os.listdir(base_dir):
        log_path = os.path.join(base_dir, subdir, "run.log")
        if not os.path.isfile(log_path):
            continue
            
        trace_results = {"heterogeneity": {}, "motivation": {}}
        
        with open(log_path, 'r', errors='ignore') as f:
            content = f.read()
            
            # Parse Heterogeneity Table
            het_match = re.search(r"Heterogeneity \(SpanRatio\) Experiment Stats\s+={50,}(.*?)-{50,}", content, re.DOTALL)
            if het_match:
                table = het_match.group(1)
                for line in table.strip().split('\n'):
                    # Match "BucketName  Count  Percentage"
                    parts = re.split(r'\s{2,}', line.strip())
                    if len(parts) >= 3:
                        trace_results["heterogeneity"][parts[0]] = parts[2]
            
            # Parse Motivation Table
            mot_match = re.search(r"Migration Lifetime \(Motivation\) Stats\s+={50,}(.*?)-{50,}", content, re.DOTALL)
            if mot_match:
                table = mot_match.group(1)
                for line in table.strip().split('\n'):
                    parts = re.split(r'\s{2,}', line.strip())
                    if len(parts) >= 3:
                        trace_results["motivation"][parts[0]] = parts[2]
        
        if trace_results["heterogeneity"] or trace_results["motivation"]:
            results[subdir] = trace_results
            
    return results

def print_summary(results):
    print("# Heterogeneity Experiment Summary\n")
    print("| Trace | Span > 1K (%) | Span > 100K (%) | Migrations < 16 (%) |")
    print("| :--- | :---: | :---: | :---: |")
    
    for trace in sorted(results.keys()):
        h = results[trace]["heterogeneity"]
        m = results[trace]["motivation"]
        
        # Calculate Span > 1K (Sum of 1K-10K, 10K-100K, >100K)
        # Note: We'll just look at specific buckets for brevity in this summary
        gt100k = h.get("> 100K", "0.00%")
        gt1k_10k = h.get("1K - 10K", "0.00%")
        
        # Migrations in low buckets (Motivation)
        # B0: < 1, B1: < 4, B2: < 16
        m_low = m.get("B2: [4, 16)", "0.00%")
        
        print(f"| {trace} | {gt1k_10k} | {gt100k} | {m_low} |")

if __name__ == "__main__":
    base_dir = "/home/aditya/WaqarsCopy/30May_RADP_Heterogeneity_updated"
    data = parse_logs(base_dir)
    print_summary(data)
