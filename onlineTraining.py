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
from sklearn.linear_model import SGDClassifier
from sklearn.metrics import classification_report, confusion_matrix, accuracy_score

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

def online_train_and_test(input_file, training_limit=1000000):
    total_access_count = count_page_accesses(input_file)
    history = init_history()
    request_counter = 0

    feature_cols = [
        'request_size', 'distance_to_similar_mod256', 'access_type',
        'bit_entropy', 'bit_parity', 'neighbor_access_density',
        'request_size_in_pages', 'address_mod_256',
        'address_page_offset', 'address_page_index',
        'extended_address_page_index'
    ]

    clf = SGDClassifier(loss='log_loss', max_iter=1, learning_rate='optimal',
                    class_weight='balanced', random_state=42)
    classes = [0, 1]  # Dead or live labels

    X_test, y_test, y_pred = [], [], []

    with open(input_file, 'r') as infile:
        for line in infile:
            io = parse_trace_line(line)
            if not io:
                continue

            features = extract_features(io, history, request_counter, total_access_count)
            request_counter += 1
            if not features:
                continue

            x = [features[col] for col in feature_cols]
            y = features['label']

            if request_counter <= training_limit:
                clf.partial_fit([x], [y], classes=classes)
            else:
                y_hat = clf.predict([x])[0]
                y_pred.append(y_hat)
                y_test.append(y)

    print("\n🧪 Online Testing Results:")
    print("Accuracy:", accuracy_score(y_test, y_pred))
    print("Confusion Matrix:\n", confusion_matrix(y_test, y_pred))
    print("Classification Report:\n", classification_report(y_test, y_pred))

# import glob

# if __name__ == "__main__":
#     # Match all .txt or .csv.txt files in the current directory
#     trace_files = glob.glob("*.txt") + glob.glob("*.csv.txt")

#     if not trace_files:
#         print("No trace files found in the current directory.")
#     else:
#         print(f"Found {len(trace_files)} trace files.")
#         for input_file in sorted(trace_files):
#             print(f"\n📂 Processing file: {input_file}")
#             online_train_and_test(input_file)
def process_all_files_in_folder(folder_path):
    #print(folder_path)
    for filename in os.listdir(folder_path):
        if filename.endswith(".txt") or filename.endswith(".csv.txt"):
            full_path = os.path.join(folder_path, filename)
            online_train_and_test(full_path)

if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: python3 online_realtime.py <folder_path>")
    else:
        folder_path = sys.argv[1]
        #print("FolderPath",folder_path)
        process_all_files_in_folder(folder_path)
