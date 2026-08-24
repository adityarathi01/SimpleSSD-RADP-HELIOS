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
def extract_prediction_stats(line):
    """Extracts cacheBypassCounter, truePredictionByPredictor, regionErases"""
    stats = {}
    pattern = r'cacheBypassCounter\s+(\d+)\s+truePredictionByPredictor\s+(\d+)\s+regionErases\s+(\d+)\s+optimalDeadPages\s+(\d+)'
    match = re.search(pattern, line)
    if match:
        stats["cacheBypassCounter"] = int(match.group(1))
        stats["truePredictionByPredictor"] = int(match.group(2))
        #stats["regionErases"] = int(match.group(3))
        stats["optimalDeadPages"] = int(match.group(4))
    return stats
def extract_optimal_prediction_stats(line):
    """Extracts cacheBypassCounter, truePredictionByPredictor, regionErases"""
    stats = {}
    pattern = r'OptReadDead\s+(\d+)\s+OptWriteDead\s+(\d+)\s+TrueReadDead\s+(\d+)\s+TrueWriteDead\s+(\d+)'
    match = re.search(pattern, line)
    if match:
        stats["OptReadDead"] = int(match.group(1))
        stats["OptWriteDead"] = int(match.group(2))
        stats["TrueReadDead"] = int(match.group(3))
        stats["TrueWriteDead"] = int(match.group(4))
    return stats


def extract_cdf_data(line):
    match = re.match(r"Reuse Distance ≤ (\d+) -> CDF: ([\d.]+)", line)
    if match:
        return {f"Reuse Distance ≤ {match.group(1)}": float(match.group(2))}
    return {}


def extract_bypass_stats(line):
    match = re.search(
        r"totalReadRequestsForBypassing (\d+),\s*"
        r"totalWriteRequestsForBypassing (\d+),\s*"
        r"readBypassed (\d+),\s*"
        r"writeBypassed (\d+)[,\s]*"
        r"TotalDeadPredicted (\d+)",
        line
    )
    if match:
        return {
            "totalReadRequestsForBypassing": int(match.group(1)),
            "totalWriteRequestsForBypassing": int(match.group(2)),
            "readBypassed": int(match.group(3)),
            "writeBypassed": int(match.group(4)),
            "TotalDeadPredicted": int(match.group(5))
        }
    return {}
def extract_prf1_accuracy(line):
    match = re.search(
        r"Precision:\s+([\d.]+)\s+Recall:\s+([\d.]+)\s+F1:\s+([\d.]+)\s+Accuracy:\s+([\d.]+)",
        line
    )
    if match:
        return {
            "Precision": float(match.group(1)),
            "Recall": float(match.group(2)),
            "F1": float(match.group(3)),
            "ReportedAccuracy": float(match.group(4))  # to distinguish from oracle-based Accuracy
        }
    return {}
def extract_pal_counts(line):
    match = re.match(r'(pal\.(read|program|erase)\.count)\s+([\d.]+)', line)
    if match:
        return {match.group(1): float(match.group(3))}
    return {}
def extract_deadness_stats(line):
    """Extracts AddNotFound, Dead, InvalidEntries (from galti), and other deadness-related fields."""
    stats = {}
    pattern = r'(\w+)\s+(\d+)'
    matches = re.findall(pattern, line)
    for key, value in matches:
        if key == "galti":
            stats["InvalidEntries"] = int(value)
        else:
            stats[key] = int(value)
    return stats
def extract_gc_stats(line):
    match = re.match(r'(gc(ReadPages|WritesPages|ErasePages))\s+(\d+)', line)
    if match:
        return {match.group(1): int(match.group(3))}
    return {}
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
                elif line.startswith('Bypass %:'):
                    file_data['Bypass %'] = line.split()[-1]
                elif line.startswith('Associativity'):
                    file_data['Associativity'] = line.split()[-1]
                elif "cacheBypassCounter" in line and "truePredictionByPredictor" in line:
                    file_data.update(extract_prediction_stats(line))
                elif "OptReadDead" in line and "OptWriteDead" in line:
                    file_data.update(extract_optimal_prediction_stats(line))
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
                elif line.startswith("Precision:"):  # NEW
                    file_data.update(extract_prf1_accuracy(line))
                elif line.startswith("pal."):  # NEW for pal.*.count
                    file_data.update(extract_pal_counts(line))
                elif line.startswith("gc"):  # NEW for gc stats
                    file_data.update(extract_gc_stats(line))

                # Extract histogram bucket if present
                match = re.match(r'Bucket:\s*(\d+),\s*Count:\s*(\d+)', line)
                if match:
                    bucket, count = match.groups()
                    file_data[f'Bucket {bucket}'] = int(count)

    except Exception as e:
        print(f"Error reading file {file_path}: {e}")
    
    return file_data

def main():
    # root_folders = [
    #    '/home/waqar/Downloads/readBypasingwork/ESL/motivation/intializationWithExtraeamsConfidenceis7/BL/'   
    # ]


    root_folders = [
        '/home/waqar/Downloads/readBypasingwork/ESL/motivation/intializationWithExtraeamsConfidenceis7/confidenceValuesAt15Inti/RunWithGCEnabled/',
        '/home/waqar/Downloads/readBypasingwork/ESL/motivation/intializationWithExtraeamsConfidenceis7/confidenceValuesAt15Inti/RunWithGCEnabledBaseline/',
        '/home/waqar/Downloads/readBypasingwork/ESL/motivation/intializationWithExtraeamsConfidenceis7/confidenceValuesAt15Inti/RunWithGCEnabledFA/',
        '/home/waqar/Downloads/readBypasingwork/ESL/motivation/intializationWithExtraeamsConfidenceis7/confidenceValuesAt15Inti/RunWithGCEnabledOPt/',
        '/home/waqar/Downloads/readBypasingwork/ESL/motivation/intializationWithExtraeamsConfidenceis7/confidenceValuesAt15Inti/RunWithGCEnabledRA/',
        '/home/waqar/Downloads/readBypasingwork/ESL/motivation/RADPWithREplacment/RADPModified/'

        ]
    output_file = '/home/waqar/Downloads/RadpWithReplacment.csv' 
    all_file_data = []

    for root_folder in root_folders:
        if not os.path.exists(root_folder):
            print(f"Warning: Root folder '{root_folder}' does not exist. Skipping...")
            continue
        
        for file in os.scandir(root_folder):
            if file.name.endswith('.txt') and file.is_file():
                file_data = extract_data_from_file(file.path)
                if file_data:
                    all_file_data.append(file_data)

    df = pd.DataFrame(all_file_data)
    df.to_csv(output_file, index=False)
    print(f"CSV file saved at: {output_file}")

if __name__ == "__main__":
    main()
