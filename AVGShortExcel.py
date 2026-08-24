import os
import pandas as pd
import re

def extract_eviction_data(line):
    match = re.search(r"EvictionSum (\d+) OneAccess address (\d+) PectageoOneAccess ([\d.]+)", line)
    if match:
        return {
            "EvictionSum": int(match.group(1)),
            "OneAccessAddress": int(match.group(2)),
            "PectageoOneAccess": float(match.group(3))
        }
    return {}

def extract_cdf_data(line):
    match = re.match(r"Reuse Distance ≤ (\d+) -> CDF: ([\d.]+)", line)
    if match:
        return {f"Reuse Distance ≤ {match.group(1)}": float(match.group(2))}
    return {}

def extract_bypass_stats(line):
    match = re.search(
        r"totalReadRequestsForBypassing (\d+),\s*totalWriteRequestsForBypassing (\d+),\s*readBypassed (\d+),\s*writeBypassed (\d+)",
        line
    )
    if match:
        return {
            "totalReadRequestsForBypassing": int(match.group(1)),
            "totalWriteRequestsForBypassing": int(match.group(2)),
            "readBypassed": int(match.group(3)),
            "writeBypassed": int(match.group(4))
        }
    return {}

def extract_deadness_stats(line):
    stats = {}
    pattern = r'(\w+)\s+(\d+)'
    matches = re.findall(pattern, line)
    for key, value in matches:
        if key == "galti":
            stats["InvalidEntries"] = int(value)
        else:
            stats[key] = int(value)
    return stats
def extract_pal_counts(line):
    stats = {}
    if line.startswith("pal.read.count"):
        stats["pal.read.count"] = float(line.split()[1])
    elif line.startswith("pal.program.count"):
        stats["pal.program.count"] = float(line.split()[1])
    elif line.startswith("pal.erase.count"):
        stats["pal.erase.count"] = float(line.split()[1])
    return stats

def extract_data_from_file(file_path):
    file_data = {}
    try:
        with open(file_path, 'r') as file:
            for line in file:
                line = line.strip()

                if line.startswith('VictimBlockSelctionPolicy:'):
                    file_data['VictimBlockSelctionPolicy'] = line.split(':', 1)[1].strip()
                elif line.startswith('TraceFile:'):
                    file_data['TraceFile'] = os.path.basename(line.split(':', 1)[1].strip())
                elif line.startswith('Modified Policy'):
                    file_data['Modified Policy'] = line.split()[-1]
                elif line.startswith('TotalReadReqestMainCache'):
                    file_data['TotalReadReqestMainCache'] = line.split()[-1]
                elif line.startswith('TotalWriteReqestMainCache'):
                    file_data['TotalWriteReqestMainCache'] = line.split()[-1]
                elif line.startswith('ReadHitsInMainCache'):
                    file_data['ReadHitsInMainCache'] = line.split()[-1]
                elif line.startswith('WriteHitsInMainCache'):
                    file_data['WriteHitsInMainCache'] = line.split()[-1]
                elif line.startswith('HitRate'):
                    file_data['HitRate'] = line.split()[-1]
                elif line.startswith('ReadOnceButNotWrite'):
                    file_data['ReadOnceButNotWrite'] = line.split()[-1]
                elif line.startswith('Total.Evictions'):
                    file_data['Total.Evictions'] = line.split()[-1]
                elif line.startswith('Total.DirtyEvictions'):
                    file_data['Total.DirtyEvictions'] = line.split()[-1]
                elif line.startswith('Associativity'):
                    file_data['Associativity'] = line.split()[-1]
                elif line.startswith('cacheBypassCounter'):
                    file_data['cacheBypassCounter'] = line.split()[-1]
                elif line.startswith('Overall Latency'):
                    file_data['Overall Latency'] = line.split()[-1]
                elif line.startswith('Simulation Tick (ps):'):
                    file_data['Simulation Tick (ps)'] = line.split(':', 1)[1].strip()
                elif line.startswith('Host time duration (sec):'):
                    file_data['Host time duration (sec)'] = line.split(':', 1)[1].strip()
                elif line.startswith('CacheEvictionPolicy:'):
                    file_data['CacheEvictionPolicy'] = line.split(':', 1)[1].strip()
                elif "EvictionSum" in line and "OneAccess address" in line:
                    file_data.update(extract_eviction_data(line))
                elif "Reuse Distance ≤" in line:
                    file_data.update(extract_cdf_data(line))
                elif "totalReadRequestsForBypassing" in line and "readBypassed" in line:
                    file_data.update(extract_bypass_stats(line))
                elif all(keyword in line for keyword in ["AddNotFound", "Dead", "galti", "AssociativityMore"]):
                    file_data.update(extract_deadness_stats(line))
                elif line.startswith("pal."):
                    file_data.update(extract_pal_counts(line))

    except Exception as e:
        print(f"Error reading file {file_path}: {e}")

    return file_data

def main():
    root_folders = [
        '/home/waqar/Downloads/readBypasingwork/ESL/motivationBypassDinsertFilEviction/'

        
    ]

    for root_folder in root_folders:
        if not os.path.exists(root_folder):
            print(f"Warning: Root folder '{root_folder}' does not exist. Skipping...")
            continue

        folder_data = []
        for file in os.scandir(root_folder):
            if file.name.endswith('.txt') and file.is_file():
                file_data = extract_data_from_file(file.path)
                if file_data:
                    folder_data.append(file_data)

        if not folder_data:
            print(f"No valid data found in {root_folder}")
            continue

        df = pd.DataFrame(folder_data)

        # Convert columns to numeric for averaging
        df['Total.DirtyEvictions'] = pd.to_numeric(df['Total.DirtyEvictions'], errors='coerce')
        df['HitRate'] = pd.to_numeric(df['HitRate'], errors='coerce')
        #df['Total.DirtyEvictions'] = df['Total.DirtyEvictions'] + df['pal.program.count'].fillna(0)

        avg_dirty_evictions = df['Total.DirtyEvictions'].mean()
        avg_hit_rate = df['HitRate'].mean()

        print(f"\nResults for folder: {root_folder}")
        print(f"Average Total.DirtyEvictions: {avg_dirty_evictions:.2f}")
        print(f"Average HitRate: {avg_hit_rate:.5f}\n")

if __name__ == "__main__":
    main()
