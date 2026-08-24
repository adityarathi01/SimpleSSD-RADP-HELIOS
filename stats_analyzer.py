#!/usr/bin/env python3
"""
Script to extract GC count and wear-leveling factor from stats.log files
in trace file directories.
"""

import os
import re
from pathlib import Path


def extract_stat_value(content, stat_name):
    """
    Extract a specific statistic value from the log content.
    
    Args:
        content: The log file content as string
        stat_name: The name of the statistic to extract
    
    Returns:
        The value as float, or None if not found
    """
    # Pattern to match lines like: stat_name<whitespace>value<whitespace>description
    pattern = rf'^{re.escape(stat_name)}\s+(\S+)\s+'
    
    for line in content.split('\n'):
        match = re.match(pattern, line)
        if match:
            try:
                return float(match.group(1))
            except ValueError:
                return None
    return None


def process_trace_directory(trace_dir):
    """
    Process a single trace directory and extract statistics.
    
    Args:
        trace_dir: Path to the trace directory
    
    Returns:
        Dictionary with extracted statistics, or None if stats.log not found
    """
    stats_log_path = trace_dir / 'stats.log'
    
    if not stats_log_path.exists():
        return None
    
    try:
        with open(stats_log_path, 'r', encoding='utf-8') as f:
            content = f.read()
        
        gc_count = extract_stat_value(content, 'ftl.page_mapping.gc.count')
        wear_leveling = extract_stat_value(content, 'ftl.page_mapping.wear_leveling')
        icl_write_requests = extract_stat_value(content, 'icl.generic_cache.write.request_count')
        pal_program_count = extract_stat_value(content, 'pal.program.count')
        
        return {
            'gc_count': gc_count,
            'wear_leveling': wear_leveling,
            'icl_write_requests': icl_write_requests,
            'pal_program_count': pal_program_count
        }
    except Exception as e:
        print(f"Error reading {stats_log_path}: {e}")
        return None


def scan_directory(root_dir):
    """
    Scan the root directory for trace file directories and extract statistics.
    
    Args:
        root_dir: Root directory containing trace file directories
    
    Returns:
        Dictionary mapping trace file names to their statistics
    """
    root_path = Path(root_dir)
    
    if not root_path.exists():
        print(f"Error: Directory '{root_dir}' does not exist")
        return {}
    
    results = {}
    
    # Iterate through all items in the root directory
    for item in sorted(root_path.iterdir()):
        if item.is_dir():
            stats = process_trace_directory(item)
            if stats:
                results[item.name] = stats
    
    return results


def print_results(results):
    """
    Print the extracted statistics in a formatted table.
    
    Args:
        results: Dictionary of trace files and their statistics
    """
    if not results:
        print("No trace files with stats.log found.")
        return
    
    print("\n" + "=" * 115)
    print("Statistics by Trace File")
    print("=" * 115)
    print(f"{'Trace File':<30} {'GC Count':<15} {'Wear-Leveling':<18} {'ICL Write Req':<18} {'PAL Program Cnt':<15}")
    print("-" * 115)
    
    for trace_name, stats in results.items():
        gc_count = f"{stats['gc_count']:.0f}" if stats['gc_count'] is not None else "N/A"
        wear_leveling = f"{stats['wear_leveling']:.6f}" if stats['wear_leveling'] is not None else "N/A"
        icl_write = f"{stats['icl_write_requests']:.0f}" if stats['icl_write_requests'] is not None else "N/A"
        pal_program = f"{stats['pal_program_count']:.0f}" if stats['pal_program_count'] is not None else "N/A"
        print(f"{trace_name:<30} {gc_count:<15} {wear_leveling:<18} {icl_write:<18} {pal_program:<15}")
    
    print("=" * 115)
    print(f"\nTotal trace files processed: {len(results)}")


def main():
    """Main function to run the script."""
    import sys
    
    # Get directory from command line argument or use current directory
    if len(sys.argv) > 1:
        root_dir = sys.argv[1]
    else:
        root_dir = input("Enter the root directory path (or press Enter for current directory): ").strip()
        if not root_dir:
            root_dir = "."
    
    print(f"\nScanning directory: {os.path.abspath(root_dir)}")
    
    results = scan_directory(root_dir)
    print_results(results)


if __name__ == "__main__":
    main()