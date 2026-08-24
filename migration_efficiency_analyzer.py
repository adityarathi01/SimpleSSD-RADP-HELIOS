import os
import re
import sys

def parse_migration_efficiency(log_path):
    with open(log_path, 'r', errors='ignore') as f:
        content = f.read()

    table_pattern = r"Migration Efficiency Motivation Tracker"
    match = re.search(table_pattern, content)
    if not match:
        return None

    start_pos = match.start()
    table_text = content[start_pos:start_pos+3000] # Increased range
    
    results = {}
    # Capture: 1:Bucket, 2:Overwritten, 3:Migrations, 4:Avg
    row_pattern = r"([\w\+\-]+)\s+(\d+)\s+(\d+)\s+([\d\.]+)"
    
    rows = re.findall(row_pattern, table_text)
    for row in rows:
        bucket = row[0]
        results[bucket] = {
            "overwritten": int(row[1]),
            "migrations": int(row[2]),
            "avg": float(row[3])
        }
    return results

def main():
    if len(sys.argv) < 2:
        print("Usage: python3 migration_efficiency_analyzer.py <results_dir>")
        return

    base_dir = sys.argv[1]
    buckets = [
        "0-3", "4-15", "16-63", "64-255", "256-1023", "1024-4095",
        "4096-16383", "16384-65535", "65536-262143", "262144-1M", "1M-4M", "4M+"
    ]

    for subdir in sorted(os.listdir(base_dir)):
        log_path = os.path.join(base_dir, subdir, "run.log")
        if os.path.isfile(log_path):
            res = parse_migration_efficiency(log_path)
            if res:
                print(f"### Trace: {subdir}")
                print("| Lifetime Bucket | Pages Overwritten | Total GC Migrations | Avg. Mig/Death |")
                print("| :--- | :---: | :---: | :---: |")
                for b in buckets:
                    data = res.get(b, {"overwritten": 0, "migrations": 0, "avg": 0.0})
                    print(f"| {b} | {data['overwritten']:,} | {data['migrations']:,} | {data['avg']:.2f} |")
                print("\n")

if __name__ == "__main__":
    main()
