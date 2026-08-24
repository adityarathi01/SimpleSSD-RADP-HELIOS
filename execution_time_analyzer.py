#!/usr/bin/env python3
import os
import re
from pathlib import Path
import sys

def extract_execution_time(log_path):
    """Extract Host time duration (sec) from run.log."""
    if not os.path.exists(log_path):
        return None
    
    try:
        # Read file backwards or just search line by line
        with open(log_path, 'r', encoding='utf-8', errors='ignore') as f:
            for line in f:
                # Look for Host time duration (sec): 4788.498266
                # Improved regex to handle integer or float
                match = re.search(r'Host time duration \(sec\):\s*([\d\.]+)', line)
                if match:
                    return float(match.group(1))
    except Exception as e:
        print(f"Error reading {log_path}: {e}")
    return None

def extract_metrics(trace_dir):
    """Extract Host time, Simulation Tick, and WA from run.log and stats.log."""
    run_log = trace_dir / 'run.log'
    stats_log = trace_dir / 'stats.log'
    
    metrics = {
        'host_time': None,
        'sim_tick': None,
        'wa': None,
        'gc_count': None,
        'overall_latency': None,
        'avg_latency_us': None
    }
    
    if run_log.exists():
        with open(run_log, 'r', encoding='utf-8', errors='ignore') as f:
            for line in f:
                # Host time
                m = re.search(r'Host time duration \(sec\):\s*([\d\.]+)', line)
                if m: metrics['host_time'] = float(m.group(1))
                # Sim Tick
                m = re.search(r'Simulation Tick \(ps\):\s*(\d+)', line)
                if m: metrics['sim_tick'] = int(m.group(1))
                # Overall Latency
                if 'Overall Latency' in line:
                    m = re.search(r'Overall Latency\s+(\d+)', line)
                    if m: metrics['overall_latency'] = int(m.group(1))
                # Avg Latency (us)
                if 'Latency (us):' in line:
                    m = re.search(r'avg=([\d\.]+)', line)
                    if m: metrics['avg_latency_us'] = float(m.group(1))
    
    if stats_log.exists():
        host_writes = 0
        gc_copies = 0
        with open(stats_log, 'r', encoding='utf-8', errors='ignore') as f:
            for line in f:
                if 'write.request_count' in line and 'icl' not in line and 'dram' not in line:
                    m = re.search(r'write\.request_count\s+([\d\.]+)', line)
                    if m: host_writes = float(m.group(1))
                if 'ftl.page_mapping.gc.page_copies' in line:
                    m = re.search(r'ftl\.page_mapping\.gc\.page_copies\s+([\d\.]+)', line)
                    if m: gc_copies = float(m.group(1))
                if 'ftl.page_mapping.gc.count' in line:
                    m = re.search(r'ftl\.page_mapping\.gc\.count\s+([\d\.]+)', line)
                    if m: metrics['gc_count'] = float(m.group(1))
        
        if host_writes > 0:
            metrics['wa'] = (host_writes + gc_copies) / host_writes
            
    return metrics

def process_directory(root_dir):
    """Process all trace subdirectories in a root directory."""
    root_path = Path(root_dir)
    if not root_path.exists():
        print(f"Error: Directory '{root_dir}' does not exist")
        return {}
    
    results = {}
    for item in sorted(root_path.iterdir()):
        if item.is_dir():
            metrics = extract_metrics(item)
            if metrics['host_time'] is not None:
                results[item.name] = metrics
    
    return results

def main():
    if len(sys.argv) < 2:
        print("Usage: python3 execution_time_analyzer.py <dir1> [dir2] ...")
        sys.exit(1)
    
    all_results = {}
    for dir_path in sys.argv[1:]:
        print(f"Scanning directory: {os.path.abspath(dir_path)}")
        results = process_directory(dir_path)
        if results:
            all_results[dir_path] = results

    if not all_results:
        print("No results found.")
        return

    trace_names = sorted(set().union(*all_results.values()))

    # Print Table for Host Time
    print("\n" + "=" * 110)
    print(f"{'Trace File':<30} {'Baseline Host (s)':>20} {'ML Host (s)':>20} {'Ratio':>15}")
    print("-" * 110)
    
    dir_paths = list(all_results.keys())
    base_dir = dir_paths[0]
    ml_dir = dir_paths[1] if len(dir_paths) > 1 else None

    for trace in trace_names:
        row = f"{trace:<30}"
        t1 = all_results[base_dir].get(trace, {}).get('host_time')
        t2 = all_results[ml_dir].get(trace, {}).get('host_time') if ml_dir else None
        
        row += f"{t1:20.2f}" if t1 else f"{'N/A':>20}"
        row += f"{t2:20.2f}" if t2 else f"{'N/A':>20}"
        row += f"{(t2/t1):15.2f}" if t1 and t2 else f"{'-':>15}"
        print(row)
    print("=" * 110)
    # Print Table for Write Amplification
    print("\n" + "=" * 110)
    print(f"{'Trace File':<30} {'Baseline WA':>20} {'ML WA':>20} {'Improvement':>15}")
    print("-" * 110)
    for trace in trace_names:
        row = f"{trace:<30}"
        wa1 = all_results[base_dir].get(trace, {}).get('wa')
        wa2 = all_results[ml_dir].get(trace, {}).get('wa') if ml_dir else None
        
        row += f"{wa1:20.3f}" if wa1 else f"{'N/A':>20}"
        row += f"{wa2:20.3f}" if wa2 else f"{'N/A':>20}"
        imp = (wa1 - wa2) / (wa1 - 1.0) * 100 if wa1 and wa2 and wa1 > 1.0 else 0
        row += f"{imp:14.1f}%" if ml_dir else f"{'-':>15}"
        print(row)
    print("=" * 110)

    # Print Table for Overall Latency
    print("\n" + "=" * 125)
    print(f"{'Trace File':<30} {'Baseline Latency':>25} {'ML Latency':>25} {'Ratio':>15}")
    print("-" * 125)
    for trace in trace_names:
        row = f"{trace:<30}"
        l1 = all_results[base_dir].get(trace, {}).get('overall_latency')
        l2 = all_results[ml_dir].get(trace, {}).get('overall_latency') if ml_dir else None
        
        row += f"{l1:25d}" if l1 else f"{'N/A':>25}"
        row += f"{l2:25d}" if l2 else f"{'N/A':>25}"
        row += f"{(l2/l1):15.2f}" if l1 and l2 else f"{'-':>15}"
        print(row)
    print("=" * 125)

    # Print Table for Average Latency (us)
    print("\n" + "=" * 110)
    print(f"{'Trace File':<30} {'Baseline Avg (us)':>20} {'ML Avg (us)':>20} {'Ratio':>15}")
    print("-" * 110)
    for trace in trace_names:
        row = f"{trace:<30}"
        a1 = all_results[base_dir].get(trace, {}).get('avg_latency_us')
        a2 = all_results[ml_dir].get(trace, {}).get('avg_latency_us') if ml_dir else None
        
        row += f"{a1:20.2f}" if a1 else f"{'N/A':>20}"
        row += f"{a2:20.2f}" if a2 else f"{'N/A':>20}"
        row += f"{(a2/a1):15.2f}" if a1 and a2 else f"{'-':>15}"
        print(row)
    print("=" * 110)

    # Calculate and Print Comparison Summary
    print("\n" + "=" * 60)
    print("SUMMARY COMPARISON (ML / Baseline)")
    print("-" * 60)
    
    metrics_to_avg = ['host_time', 'wa', 'overall_latency', 'avg_latency_us']
    for metric in metrics_to_avg:
        v1s = [res.get(metric) for res in all_results[base_dir].values() if res.get(metric) is not None]
        v2s = [res.get(metric) for res in all_results[ml_dir].values() if res.get(metric) is not None] if ml_dir else []
        
        if v1s and v2s:
            avg1 = sum(v1s) / len(v1s)
            avg2 = sum(v2s) / len(v2s)
            ratio = avg2 / avg1
            print(f"{metric:<20}: {ratio:.2f}x (Avg1: {avg1:.2f}, Avg2: {avg2:.2f})")
    print("=" * 60)

if __name__ == "__main__":
    main()
