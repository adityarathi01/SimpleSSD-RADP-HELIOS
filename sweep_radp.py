#!/usr/bin/env python3

import os
import subprocess
import re
import time
from multiprocessing import Pool

# --- Configuration ---
# Parallelism: How many simulations to run at once
MAX_PARALLEL_SIIMS = 20  # Tweak this based on your server's CPU/RAM

# Parameters to sweep
CONFIDENCE_VALUES = [1, 2, 3]
RST_CAPACITIES = [1024, 2048, 4096]

# Paths
BASE_DIR = "/home/aditya/WaqarsCopy"
METADATA_HH = os.path.join(BASE_DIR, "simplessd/ftl/radp_metadata.hh")
SIM_BIN = os.path.join(BASE_DIR, "simplessd-standalone")
SIM_CFG = os.path.join(BASE_DIR, "config/sample.cfg")
SSD_CFG = os.path.join(BASE_DIR, "simplessd/config/sample.cfg")
TRACE_DIR = "/home/aditya/simulator/traces"
RESULTS_ROOT = os.path.join(BASE_DIR, "sweep_results_RADP")

# --- Helpers ---

def update_metadata(confidence, capacity):
    print(f"\n>>> Updating radp_metadata.hh: Confidence={confidence}, Capacity={capacity}")
    with open(METADATA_HH, 'r') as f:
        content = f.read()
    
    # regex for static constexpr uint32_t RADP_RST_CAPACITY = ...;
    content = re.sub(r'(static constexpr uint32_t RADP_RST_CAPACITY = )\d+;', rf'\g<1>{capacity};', content)
    # regex for static constexpr int8_t RADP_LOW_CONFIDENCE_THRESHOLD = ...;
    content = re.sub(r'(static constexpr int8_t RADP_LOW_CONFIDENCE_THRESHOLD = )\d+;', rf'\g<1>{confidence};', content)
    
    with open(METADATA_HH, 'w') as f:
        f.write(content)

def build_simulator():
    print(">>> Recompiling simulator...")
    result = subprocess.run(["make"], cwd=BASE_DIR, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if result.returncode != 0:
        print("!!! Build failed!")
        print(result.stderr.decode())
        exit(1)

def run_single_trace(args):
    trace_path, out_dir, core_id = args
    trace_name = os.path.basename(trace_path)
    os.makedirs(out_dir, exist_ok=True)
    
    temp_cfg = os.path.join(out_dir, "temp.cfg")
    run_log = os.path.join(out_dir, "run.log")
    stats_log = os.path.join(out_dir, "stats.log")
    
    # Create temp config
    with open(SIM_CFG, 'r') as f:
        cfg_content = f.read()
    cfg_content = cfg_content.replace("TRACE_FILE_PATH", trace_path)
    cfg_content = cfg_content.replace("LOG_FILE_PATH", stats_log)
    with open(temp_cfg, 'w') as f:
        f.write(cfg_content)
    
    # Run command
    cmd = [
        "taskset", "-c", str(core_id),
        SIM_BIN, temp_cfg, SSD_CFG, out_dir
    ]
    
    print(f"    [Start] {trace_name} on Core {core_id}")
    with open(run_log, 'w') as log_f:
        subprocess.run(cmd, stdout=log_f, stderr=subprocess.STDOUT)
    print(f"    [Done]  {trace_name}")

# --- Main Sweep ---

def main():
    os.makedirs(RESULTS_ROOT, exist_ok=True)
    
    all_traces = [os.path.join(TRACE_DIR, f) for f in os.listdir(TRACE_DIR) if f.endswith(".txt")]
    all_traces.sort()
    
    for conf in CONFIDENCE_VALUES:
        for rst in RST_CAPACITIES:
            config_label = f"C{conf}_R{rst}"
            config_out_dir = os.path.join(RESULTS_ROOT, config_label)
            
            print(f"\n========================================================")
            print(f" CONFIGURATION: {config_label}")
            print(f"========================================================")
            
            # 1. Update and Build
            update_metadata(conf, rst)
            build_simulator()
            
            # 2. Prepare Jobs
            jobs = []
            for i, trace_path in enumerate(all_traces):
                trace_name = os.path.basename(trace_path)
                trace_out_dir = os.path.join(config_out_dir, trace_name)
                core_id = i % os.cpu_count()
                jobs.append((trace_path, trace_out_dir, core_id))
            
            # 3. Launch Batch
            print(f">>> Launching batch of {len(jobs)} traces with concurrency {MAX_PARALLEL_SIIMS}...")
            with Pool(processes=MAX_PARALLEL_SIIMS) as pool:
                pool.map(run_single_trace, jobs)
            
            print(f"\n>>> Finished configuration {config_label}")

if __name__ == "__main__":
    main()
