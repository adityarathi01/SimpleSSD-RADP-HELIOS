import os
import re

directory = "/home/aditya/WaqarsCopy/18May_RADP_Motivation_updated"
buckets = ["0-3", "4-15", "16-63", "64-255", "256-1023", "1024-4095", "4096-16383", "16384-65535", "65536-262143", "262144-1M", "1M-4M", "4M+"]

print("| Trace | " + " | ".join(buckets) + " | Total |")
print("| :--- | " + " | ".join(["---"] * len(buckets)) + " | :--- |")

for trace in sorted(os.listdir(directory)):
    log_path = os.path.join(directory, trace, "run.log")
    if os.path.isfile(log_path):
        with open(log_path, 'r') as f:
            lines = f.readlines()
            
            in_block = False
            data = {b: "0.00%" for b in buckets}
            total = "0"
            
            for line in lines:
                if "GC-Aware Motivation Tracker Stats" in line:
                    in_block = True
                    continue
                if in_block and "Total Valid Pages Migrated:" in line:
                    total = line.split(":")[-1].strip()
                    in_block = False
                    break
                
                if in_block:
                    for b in buckets:
                        # Use a stricter match for the bucket label at the start of the line
                        if line.strip().startswith(b) and "%" in line:
                            # Percentage is usually the last word
                            data[b] = line.split()[-1]
            
            if total != "0":
                row = [trace] + [data[b] for b in buckets] + [total]
                print("| " + " | ".join(row) + " |")
