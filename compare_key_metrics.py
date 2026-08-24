#!/usr/bin/env python3
import os
import re
from pathlib import Path
import sys

def extract_metrics(trace_dir):
    run_log = trace_dir / 'run.log'
    stats_log = trace_dir / 'stats.log'
    
    metrics = {
        'gc_count': None,
        'gc_page_copies': None,
        'erase_count': None,
        'total_energy': None,
        'latency_stddev': None,
        'wa': None,
        'host_writes': None,
        'sim_tick': None,
        'overall_latency': None
    }
    
    if run_log.exists():
        with open(run_log, 'r', encoding='utf-8', errors='ignore') as f:
            for line in f:
                if 'Latency (us):' in line:
                    m = re.search(r'stdev=([\d\.]+)', line)
                    if m: metrics['latency_stddev'] = float(m.group(1))
                if 'Overall Latency' in line:
                    m = re.search(r'Overall Latency\s+(\d+)', line)
                    if m: metrics['overall_latency'] = int(m.group(1))
                if 'Simulation Tick' in line:
                    m = re.search(r'Simulation Tick \(ps\):\s*(\d+)', line)
                    if m: metrics['sim_tick'] = int(m.group(1))

    if stats_log.exists():
        host_writes = 0
        gc_copies = 0
        with open(stats_log, 'r', encoding='utf-8', errors='ignore') as f:
            for line in f:
                if 'ftl.page_mapping.gc.count' in line:
                    m = re.search(r'ftl\.page_mapping\.gc\.count\s+([\d\.]+)', line)
                    if m: metrics['gc_count'] = float(m.group(1))
                if 'ftl.page_mapping.gc.page_copies' in line:
                    m = re.search(r'ftl\.page_mapping\.gc\.page_copies\s+([\d\.]+)', line)
                    if m: 
                        gc_copies = float(m.group(1))
                        metrics['gc_page_copies'] = gc_copies
                if 'pal.erase.count' in line:
                    m = re.search(r'pal\.erase\.count\s+([\d\.]+)', line)
                    if m: metrics['erase_count'] = float(m.group(1))
                if 'pal.energy.total' in line:
                    m = re.search(r'pal\.energy\.total\s+([\d\.]+)', line)
                    if m: metrics['total_energy'] = float(m.group(1)) / 1e6 # Convert uJ to J
                if 'write.request_count' in line and 'icl' not in line and 'dram' not in line:
                    m = re.search(r'write\.request_count\s+([\d\.]+)', line)
                    if m: 
                        host_writes = float(m.group(1))
                        metrics['host_writes'] = host_writes
        
        if host_writes > 0:
            metrics['wa'] = (host_writes + gc_copies) / host_writes
            
    return metrics

def process_directory(root_dir):
    root_path = Path(root_dir)
    results = {}
    if not root_path.exists(): return results
    for item in sorted(root_path.iterdir()):
        if item.is_dir():
            m = extract_metrics(item)
            if m['wa'] is not None:
                results[item.name] = m
    return results

def main():
    if len(sys.argv) != 3:
        print("Usage: python3 compare_key_metrics.py <dir1> <dir2>")
        sys.exit(1)
    
    dir1, dir2 = sys.argv[1], sys.argv[2]
    res1 = process_directory(dir1)
    res2 = process_directory(dir2)
    
    common_traces = sorted(set(res1.keys()) & set(res2.keys()))
    
    metrics_to_compare = [
        ('wa', 'Write Amplification', '.3f'),
        ('erase_count', 'Erase Count', '.0f'),
        ('gc_page_copies', 'GC Page Copies', '.0f'),
        ('total_energy', 'NAND Energy (J)', '.2f'),
        ('latency_stddev', 'Latency StdDev', '.2f'),
        ('sim_tick', 'Simulation Tick (ps)', '.0f'),
        ('overall_latency', 'Overall Latency', '.0f')
    ]
    
    for key, label, fmt in metrics_to_compare:
        print(f"\n--- {label} ---")
        print(f"{'Trace':<30} {'Baseline':>15} {'ML':>15} {'Ratio (ML/Base)':>18}")
        v1_list, v2_list = [], []
        for trace in common_traces:
            v1 = res1[trace].get(key)
            v2 = res2[trace].get(key)
            if v1 is not None and v2 is not None:
                ratio = v2 / v1 if v1 != 0 else 0
                print(f"{trace:<30} {v1:15{fmt}} {v2:15{fmt}} {ratio:18.2f}")
                v1_list.append(v1)
                v2_list.append(v2)
        
        if v1_list and v2_list:
            avg1 = sum(v1_list) / len(v1_list)
            avg2 = sum(v2_list) / len(v2_list)
            ratio = avg2 / avg1 if avg1 != 0 else 0
            print("-" * 81)
            print(f"{'AVERAGE':<30} {avg1:15{fmt}} {avg2:15{fmt}} {ratio:18.2f}")

if __name__ == "__main__":
    main()
