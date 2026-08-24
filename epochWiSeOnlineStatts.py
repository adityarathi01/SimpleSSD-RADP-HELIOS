import os
import re
import pandas as pd

def extract_epoch_metrics(file_path):
    results = []
    trace_file = None

    with open(file_path, 'r') as f:
        lines = f.readlines()

    epoch = None
    record = {}

    for line in lines:
        line = line.strip()

        # Detect epoch line
        match_epoch = re.match(r"=== MainResults At requests (\d+)", line)
        if match_epoch:
            if record:
                results.append(record)
                record = {}
            epoch = int(match_epoch.group(1))
            record["Epoch"] = epoch
            continue

        # Trace file
        if line.startswith("File"):
            trace_match = re.search(r"/([^/]+\.[^/]+)$", line)
            if trace_match:
                trace_file = trace_match.group(1)
                record["TraceFile"] = trace_file

        # Metrics
        elif line.startswith("Total Samples"):
            record["TotalSamples"] = int(line.split(":")[1].strip())

        elif line.startswith("TP"):
            match_all = re.search(r"TP:\s*(\d+)\s+FP:\s*(\d+)\s+FN:\s*(\d+)\s+TN:\s*(\d+)", line)
            if match_all:
                record["TP"] = int(match_all.group(1))
                record["FP"] = int(match_all.group(2))
                record["FN"] = int(match_all.group(3))
                record["TN"] = int(match_all.group(4))

        elif line.startswith("Accuracy"):
            record["Accuracy"] = float(line.split(":")[1].strip().replace("%", ""))
        elif line.startswith("Precision"):
            record["Precision"] = float(line.split(":")[1].strip().replace("%", ""))
        elif line.startswith("Recall"):
            record["Recall"] = float(line.split(":")[1].strip().replace("%", ""))
        elif line.startswith("F1 Score"):
            record["F1Score"] = float(line.split(":")[1].strip().replace("%", ""))

    if record:
        results.append(record)

    return results

def extract_all_metrics_from_folder(folder_path, output_csv):
    all_results = []

    for file in os.listdir(folder_path):
        if file.endswith(".txt") or file.endswith(".csv.txt"):  # include both types
            file_path = os.path.join(folder_path, file)
            file_results = extract_epoch_metrics(file_path)
            all_results.extend(file_results)

    df = pd.DataFrame(all_results)
    df = df.sort_values(by=["TraceFile", "Epoch"])
    df.to_csv(output_csv, index=False)
    print(f"✅ Epoch-wise metrics saved to: {output_csv}")

# === Example usage ===
if __name__ == "__main__":
    folder = "/home/waqar/Downloads/readBypasingwork/ESL/motivation/BypassPredOnlyDinsertFilEvictionKalyanSir/"  # Change this to your folder
    output = "epochwise_ml_metrics.csv"
    extract_all_metrics_from_folder(folder, output)
