import os
os.environ["OMP_NUM_THREADS"] = "1"
os.environ["OPENBLAS_NUM_THREADS"] = "1"
os.environ["MKL_NUM_THREADS"] = "1"
os.environ["VECLIB_MAXIMUM_THREADS"] = "1"
os.environ["NUMEXPR_NUM_THREADS"] = "1"

import re
import sys
import csv
from collections import deque, defaultdict, Counter
import pandas as pd
from sklearn.tree import DecisionTreeClassifier
from sklearn.metrics import accuracy_score, confusion_matrix, classification_report

class IORequest:
    def __init__(self, address, size, access_type):
        self.address = address
        self.size = size
        self.access_type = access_type.lower()

def count_ones(n):
    return bin(n).count('1')

def init_history():
    return {
        'recent_requests': deque(),
        'page_access_log': defaultdict(list),
        'mod256_last_seen': {},
        'seen_pages': set()
    }

def extract_features(io_request, history, request_counter, total_access_count, window=500):
    addr = io_request.address
    size = io_request.size
    page_offset = addr % 4096
    page_index = addr // 4096
    extended_page_index = addr // (4096 * 4096)
    mod_256 = addr % 256
    access_type = 1 if io_request.access_type == 'write' else 0
    size_in_pages = (size + 4095) // 4096

    recent_requests = history['recent_requests']
    mod256_last_seen = history['mod256_last_seen']
    seen_pages = history['seen_pages']

    if page_index in seen_pages:
        return None
    seen_pages.add(page_index)

    bit_entropy = count_ones(addr)
    bit_parity = bit_entropy % 2

    neighbor_range = 2
    neighbor_access_density = sum(
        abs(req.address // 4096 - page_index) <= neighbor_range
        for req in recent_requests
    )

    last_seen = mod256_last_seen.get(mod_256, None)
    distance_to_similar = request_counter - last_seen if last_seen is not None else -1
    mod256_last_seen[mod_256] = request_counter

    recent_requests.append(io_request)
    if len(recent_requests) > window:
        recent_requests.popleft()

    label = 1 if total_access_count[page_index] == 1 else 0

    return {
        'address_mod_256': mod_256,
        'address_page_offset': page_offset,
        'address_page_index': page_index,
        'extended_address_page_index': extended_page_index,
        'bit_entropy': bit_entropy,
        'bit_parity': bit_parity,
        'access_type': access_type,
        'neighbor_access_density': neighbor_access_density,
        'distance_to_similar_mod256': distance_to_similar,
        'request_size': size,
        'request_size_in_pages': size_in_pages,
        'label': label
    }
def parse_trace_line(line):
    pattern = re.compile(r"(Read|Write|W|R)\s+(\d+)\s*\+\s*(\d+)", re.IGNORECASE)
    match = pattern.search(line)
    if match:
        access_type = match.group(1)
        address = int(match.group(2))
        size = int(match.group(3))
        return IORequest(address, size, access_type)
    return None

def count_page_accesses(input_file):
    counts = Counter()
    with open(input_file, 'r') as infile:
        for line in infile:
            io = parse_trace_line(line)
            if io:
                page_index = io.address // 4096
                counts[page_index] += 1
    return counts

def process_trace_file(input_file, output_file, append=False):
    total_access_count = count_page_accesses(input_file)
    history = init_history()
    request_counter = 0

    mode = 'a' if append else 'w'
    with open(input_file, 'r') as infile, open(output_file, mode, newline='') as outfile:
        fieldnames = [
            'address_mod_256', 'address_page_offset', 'address_page_index',
            'extended_address_page_index', 'bit_entropy', 'bit_parity',
            'access_type', 'neighbor_access_density', 'distance_to_similar_mod256',
            'request_size', 'request_size_in_pages', 'label'
        ]
        writer = csv.DictWriter(outfile, fieldnames=fieldnames)
        if not append:
            writer.writeheader()

        for line in infile:
            io = parse_trace_line(line)
            if io:
                features = extract_features(io, history, request_counter, total_access_count)
                request_counter += 1
                if features:
                    writer.writerow(features)

def train_model(training_csv):
    print("\n✅ Loading training data and training model...\n")
    df = pd.read_csv(training_csv)
    df = df.apply(pd.to_numeric, errors='coerce').dropna()
    if df.empty:
        print("No valid data to train on.")
        return None, None

    feature_cols = [
    'request_size', 'distance_to_similar_mod256', 'access_type',
    'bit_entropy', 'bit_parity', 'neighbor_access_density',
    'request_size_in_pages', 'address_mod_256',
    'address_page_offset', 'address_page_index',
    'extended_address_page_index'  # <-- added
    ]

    X = df[feature_cols]
    y = df['label']

    clf = DecisionTreeClassifier(max_depth=10, random_state=42)
    clf.fit(X, y)
    print("✅ Model training completed.")
    return clf, feature_cols

def evaluate_model(model, test_csv, feature_cols, result_file, trace_name):
    print(f"\n🧪 Evaluating model on {trace_name} ...")
    df = pd.read_csv(test_csv)
    df = df.apply(pd.to_numeric, errors='coerce').dropna()
    if df.empty:
        print("No valid data in test set.")
        return

    X_test = df[feature_cols]
    y_test = df['label']
    y_pred = model.predict(X_test)

    acc = accuracy_score(y_test, y_pred)
    cm = confusion_matrix(y_test, y_pred)
    report = classification_report(y_test, y_pred, output_dict=True)

    # Save results to CSV
    with open(result_file, 'a', newline='') as f:
        writer = csv.writer(f)
        writer.writerow([
            trace_name,
            acc,
            cm[0][0], cm[0][1], cm[1][0], cm[1][1],
            report['0']['precision'], report['0']['recall'], report['0']['f1-score'],
            report['1']['precision'], report['1']['recall'], report['1']['f1-score']
        ])

    print(f"✅ Accuracy on {trace_name}: {acc:.4f}")

if __name__ == "__main__":
    if len(sys.argv) < 4:
        print("Usage: python3 extract_features_no_pca_kmeans.py <training_csv> <trace_file1> [trace_file2 ...] <output_result_csv>")
    else:
        training_csv = sys.argv[1]
        *input_trace_files, result_csv_file = sys.argv[2:]

        # Train model
        model, feature_cols = train_model(training_csv)
        if model is None:
            sys.exit(1)

        # Prepare results CSV
        if not os.path.exists(result_csv_file):
            with open(result_csv_file, 'w', newline='') as f:
                writer = csv.writer(f)
                writer.writerow([
                    "trace_name", "accuracy",
                    "TN", "FP", "FN", "TP",
                    "class0_precision", "class0_recall", "class0_f1",
                    "class1_precision", "class1_recall", "class1_f1"
                ])

        # Process and evaluate each trace file
        for trace_file in input_trace_files:
            print(f"\n📁 Processing {trace_file} ...")
            temp_csv = "temp_eval.csv"
            process_trace_file(trace_file, temp_csv, append=False)
            evaluate_model(model, temp_csv, feature_cols, result_csv_file, os.path.basename(trace_file))
            os.remove(temp_csv)
