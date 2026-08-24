import os
os.environ["OMP_NUM_THREADS"] = "1"
os.environ["OPENBLAS_NUM_THREADS"] = "1"
os.environ["MKL_NUM_THREADS"] = "1"
os.environ["VECLIB_MAXIMUM_THREADS"] = "1"
os.environ["NUMEXPR_NUM_THREADS"] = "1"

import re
from collections import deque, Counter
import sys
from sklearn.linear_model import SGDClassifier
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
        'mod256_last_seen': {},
    }

def extract_features(io_request, history, request_counter, window=500):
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

def realtime_train_and_predict(input_file, label_timeout=50000):
    history = init_history()
    request_counter = 0

    feature_cols = [
        'request_size', 'distance_to_similar_mod256', 'access_type',
        'bit_entropy', 'bit_parity', 'neighbor_access_density',
        'request_size_in_pages', 'address_mod_256',
        'address_page_offset', 'address_page_index',
        'extended_address_page_index'
    ]

    clf = SGDClassifier(loss='log_loss', max_iter=1, learning_rate='optimal', random_state=42)
    classes = [0, 1]

    y_test, y_pred = [], []
    seen_pages = set()
    pending_labels = {}  # page_index -> (seen_at, feature_vector)

    with open(input_file, 'r') as infile:
        for line in infile:
            io = parse_trace_line(line)
            if not io:
                continue

            request_counter += 1
            page_index = io.address // 4096

            # Label previously seen pages as live if reaccessed before timeout
            if page_index in pending_labels:
                seen_at, feature = pending_labels.pop(page_index)
                x = [feature[col] for col in feature_cols]
                y = 0
                y_pred.append(clf.predict([x])[0])
                y_test.append(y)
                clf.partial_fit([x], [y])
                continue

            features = extract_features(io, history, request_counter)
            if not features:
                continue
            features['address_page_index'] = page_index  # Keep for reference

            # Train on expired labels
            expired = []
            for pg, (seen_at, feat) in pending_labels.items():
                if request_counter - seen_at > label_timeout:
                    x = [feat[col] for col in feature_cols]
                    y = 1
                    y_pred.append(clf.predict([x])[0])
                    y_test.append(y)
                    clf.partial_fit([x], [y])
                    expired.append(pg)
            for pg in expired:
                del pending_labels[pg]

            # Buffer current page
            pending_labels[page_index] = (request_counter, features)

            if request_counter == 1:
                x = [features[col] for col in feature_cols]
                clf.partial_fit([x], [0], classes=classes)  # Warm start

    print("\n🔁 Real-Time Predict + Update Results:")
    print("Accuracy:", accuracy_score(y_test, y_pred))
    print("Confusion Matrix:\n", confusion_matrix(y_test, y_pred))
    print("Classification Report:\n", classification_report(y_test, y_pred))
    print(f"\n🧮 Training Samples: {request_counter}")
    print(f"🧪 Testing Samples (predicted before training): {len(y_test)}")
    print(f"📊 Train/Test Split Ratio: {request_counter / (request_counter + len(y_test)):.2f} / {len(y_test) / (request_counter + len(y_test)):.2f}")

if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: python3 online_true_labeling.py <input_trace_file>")
    else:
        input_file = sys.argv[1]
        print(f"Processing: {input_file}")
        realtime_train_and_predict(input_file)
