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
        r"totalReadRequestsForBypassing\s+(\d+),\s*"
        r"totalWriteRequestsForBypassing\s+(\d+),\s*"
        r"readBypassed\s+(\d+),\s*"
        r"writeBypassed\s+(\d+)\s*"
        r"TotalDeadPredicted\s+(\d+)",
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

def extract_prediction_stats(line):
    """Extracts cacheBypassCounter, truePredictionByPredictor, optimalDeadPages, and computes accuracy."""
    stats = {}
    pattern = r'cacheBypassCounter\s+(\d+).*?truePredictionByPredictor\s+(\d+).*?regionErases\s+(\d+).*?optimalDeadPages\s+(\d+)'
    match = re.search(pattern, line)
    if match:
        stats["cacheBypassCounter"] = int(match.group(1))
        stats["truePredictionByPredictor"] = int(match.group(2))
        stats["optimalDeadPages"] = int(match.group(4))
        if stats["optimalDeadPages"] > 0:
            stats["Accuracy"] = stats["truePredictionByPredictor"] / stats["optimalDeadPages"]
        else:
            stats["Accuracy"] = None
    return stats

# 🔥 NEW: Extract Precision, Recall, F1, Accuracy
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
                elif "cacheBypassCounter" in line:
                    file_data.update(extract_prediction_stats(line))
                elif line.startswith("Precision:"):  # NEW
                    file_data.update(extract_prf1_accuracy(line))

    except Exception as e:
        print(f"Error reading file {file_path}: {e}")

    return file_data

def process_folder(folder_path, output_csv):
    results = []

    for root, dirs, files in os.walk(folder_path):
        txt_files = [f for f in files if f.endswith('.txt')]
        if not txt_files:
            continue

        subfolder_data = []
        for filename in txt_files:
            file_path = os.path.join(root, filename)
            file_data = extract_data_from_file(file_path)
            if file_data:
                subfolder_data.append(file_data)

        if subfolder_data:
            df = pd.DataFrame(subfolder_data)

            # Average Dirty Evictions
            avg_dirty_evictions = df['Total.DirtyEvictions'].astype(float).mean() if 'Total.DirtyEvictions' in df.columns else None

            # Average Hit Rate
            avg_hit_rate = df['HitRate'].astype(float).mean() if 'HitRate' in df.columns else None

            # Average Accuracy
            avg_accuracy = df['Accuracy'].astype(float).mean() if 'Accuracy' in df.columns else None

            # Average TotalDeadPredicted
            avg_dead_predicted = df['TotalDeadPredicted'].astype(float).mean() if 'TotalDeadPredicted' in df.columns else None

            # Average False Positive
            if 'TotalDeadPredicted' in df.columns and 'optimalDeadPages' in df.columns:
                df['optimalDeadPages'] = pd.to_numeric(df['optimalDeadPages'], errors='coerce')
                df['FalsePositive'] = df.apply(
                    lambda row: row['TotalDeadPredicted'] / row['optimalDeadPages']
                    if row['optimalDeadPages'] and row['optimalDeadPages'] > 0 else None,
                    axis=1
                )
                avg_false_positive = df['FalsePositive'].mean()
            else:
                avg_false_positive = None

            # NEW: Average Precision, Recall, F1, ReportedAccuracy
            avg_precision = df['Precision'].mean() if 'Precision' in df.columns else None
            avg_recall = df['Recall'].mean() if 'Recall' in df.columns else None
            avg_f1 = df['F1'].mean() if 'F1' in df.columns else None
            avg_reported_acc = df['ReportedAccuracy'].mean() if 'ReportedAccuracy' in df.columns else None

            folder_name = os.path.basename(root)

            results.append({
                "Folder": folder_name,
                "Average Total.DirtyEvictions": avg_dirty_evictions,
                "Average HitRate": avg_hit_rate,
                "Average Accuracy (Oracle-based)": avg_accuracy,
                "Average TotalDeadPredicted": avg_dead_predicted,
                "Average FalsePositive": avg_false_positive,
                "Average Precision": avg_precision,
                "Average Recall": avg_recall,
                "Average F1": avg_f1,
                "Average ReportedAccuracy": avg_reported_acc
            })

            # Print results
            print(f"\nResults for folder: {root}")
            print(f"Average Total.DirtyEvictions: {avg_dirty_evictions:.2f}" if avg_dirty_evictions is not None else "Average Total.DirtyEvictions: N/A")
            print(f"Average HitRate: {avg_hit_rate:.5f}" if avg_hit_rate is not None else "Average HitRate: N/A")
            print(f"Average Accuracy (Oracle-based): {avg_accuracy:.5f}" if avg_accuracy is not None else "Average Accuracy (Oracle-based): N/A")
            print(f"Average TotalDeadPredicted: {avg_dead_predicted:.2f}" if avg_dead_predicted is not None else "Average TotalDeadPredicted: N/A")
            print(f"Average FalsePositive: {avg_false_positive:.5f}" if avg_false_positive is not None else "Average FalsePositive: N/A")
            print(f"Average Precision: {avg_precision:.5f}" if avg_precision is not None else "Average Precision: N/A")
            print(f"Average Recall: {avg_recall:.5f}" if avg_recall is not None else "Average Recall: N/A")
            print(f"Average F1: {avg_f1:.5f}" if avg_f1 is not None else "Average F1: N/A")
            print(f"Average ReportedAccuracy: {avg_reported_acc:.5f}" if avg_reported_acc is not None else "Average ReportedAccuracy: N/A")

    # Save all results to CSV
    if results:
        df_out = pd.DataFrame(results)
        df_out.to_csv(output_csv, index=False)
        print(f"\n✅ Results saved to {output_csv}")

def main():
    root_folders = [
        '/home/waqar/Downloads/readBypasingwork/ESL/motivation/ConfInit15AllRegionBitsRun'
    ]
    output_csv = "/home/waqar/Downloads/regionBitBasedPredictionPerformance.csv"

    for root_folder in root_folders:
        if os.path.exists(root_folder):
            process_folder(root_folder, output_csv)
        else:
            print(f"Warning: Root folder '{root_folder}' does not exist. Skipping...")

if __name__ == "__main__":
    main()
