from river import tree, preprocessing, metrics
import pandas as pd

# Load your file
df = pd.read_csv("/home/waqar/Downloads/MSR_SimpleSSD/MSR1/ReadIntensiveTraces/tracesForDeadPages/2016021709-LUN2.csv.txt", header=None, names=['address', 'access_count', 'total_access_len', 'first_access_size'])

# Label: 1 if accessed once (dead), else 0 (live)
df['label'] = df['access_count'].apply(lambda x: 1 if x == 1 else 0)

# Feature Engineering
df['address_mod_256'] = df['address'] % 256
df['address_page_offset'] = df['address'] % 4096
df['address_page_index'] = df['address'] // 4096
df['bit_entropy'] = df['address'].apply(lambda x: bin(x).count('1'))
df['bit_parity'] = df['address'].apply(lambda x: bin(x).count('1') % 2)

# Select features
features = [
    'address_mod_256',
    'address_page_offset',
    'address_page_index',
    'bit_entropy',
    'bit_parity',
    'first_access_size'
]

# Initialize pipeline and metric
scaler = preprocessing.StandardScaler()
clf = tree.HoeffdingTreeClassifier()
model = scaler | clf
metric = metrics.Accuracy()

# Online training and testing
for i, row in df.iterrows():
    x = {f: row[f] for f in features}
    y = row['label']

    y_pred = model.predict_one(x)
    if y_pred is not None:
        metric.update(y, y_pred)

    model.learn_one(x, y)  # DO NOT reassign

# Report accuracy
print(f"✅ Final Online Accuracy: {metric}")