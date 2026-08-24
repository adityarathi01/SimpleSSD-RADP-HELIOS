import os
os.environ["OMP_NUM_THREADS"] = "1"
os.environ["OPENBLAS_NUM_THREADS"] = "1"
os.environ["MKL_NUM_THREADS"] = "1"
os.environ["VECLIB_MAXIMUM_THREADS"] = "1"
os.environ["NUMEXPR_NUM_THREADS"] = "1"

import re
from collections import deque, defaultdict, Counter
import csv
import sys
import pandas as pd
from sklearn.model_selection import train_test_split
from sklearn.tree import DecisionTreeClassifier
from sklearn.metrics import classification_report, confusion_matrix, accuracy_score
from sklearn.cluster import KMeans
from sklearn.decomposition import PCA
import matplotlib.pyplot as plt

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

def train_and_evaluate_model(csv_file):
    print("\n✅ Starting ML training and evaluation...\n")
    df = pd.read_csv(csv_file)
    df = df.apply(pd.to_numeric, errors='coerce').dropna()
    if df.empty:
        print("No valid data to train on.")
        return

    feature_cols = [
    'request_size', 'distance_to_similar_mod256', 'access_type',
    'bit_entropy', 'bit_parity', 'neighbor_access_density',
    'request_size_in_pages', 'address_mod_256',
    'address_page_offset', 'address_page_index',
    'extended_address_page_index'  # <-- added
    ]

    X = df[feature_cols]
    y = df['label']

    X_train, X_test, y_train, y_test = train_test_split(
        X, y, test_size=0.3, random_state=42, stratify=y
    )

    clf = DecisionTreeClassifier(max_depth=10, random_state=42)
    clf.fit(X_train, y_train)
    y_pred = clf.predict(X_test)

    print("\n🔍 Feature Importances (Decision Tree):")
    for feature, importance in zip(feature_cols, clf.feature_importances_):
        print(f"{feature:30}: {importance:.4f}")

    print("\n🔍 Accuracy:", accuracy_score(y_test, y_pred))
    print("\n📊 Confusion Matrix:\n", confusion_matrix(y_test, y_pred))
    print("\n📄 Classification Report:\n", classification_report(y_test, y_pred))

    false_positives_mask = (y_test == 0) & (y_pred == 1)
    false_positives = X_test[false_positives_mask]

    if len(false_positives) > 5000:
        false_positives = false_positives.sample(n=5000, random_state=42)

    if not false_positives.empty:
        print("\n🔍 Performing KMeans clustering on false positives...")
        kmeans = KMeans(n_clusters=2, n_init=10, random_state=42)
        clusters = kmeans.fit_predict(false_positives)

        pca = PCA(n_components=2)
        reduced = pca.fit_transform(false_positives)

        plt.figure(figsize=(8, 6))
        for i in range(2):
            plt.scatter(
                reduced[clusters == i, 0],
                reduced[clusters == i, 1],
                label=f'Cluster {i}', alpha=0.6
            )
        plt.title("False Positives Clustering (Predicted Dead but Actually Live)")
        plt.xlabel("PCA Component 1")
        plt.ylabel("PCA Component 2")
        plt.legend()
        plt.grid(True)
        plt.tight_layout()
        plt.savefig("pcaNew.png")
        plt.show()
    else:
        print("No false positives found to cluster.")

if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("Usage: python3 extract_features.py <input_trace_file1> [<input_trace_file2> ...] <output_csv_file>")
    else:
        *input_files, output_file = sys.argv[1:]
        first = True
        for input_file in input_files:
            print(f"\n📁 Processing {input_file} ...")
            process_trace_file(input_file, output_file, append=not first)
            first = False
        train_and_evaluate_model(output_file)
