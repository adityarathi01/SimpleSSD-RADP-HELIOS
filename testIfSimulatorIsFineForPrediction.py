import pandas as pd
from sklearn.tree import DecisionTreeClassifier
from sklearn.metrics import accuracy_score, precision_score, recall_score
from sklearn.model_selection import train_test_split
import numpy as np

# === Step 1: Load the dataset ===
file_path = "/home/waqar/MLCache/ESL/trainingFiles/newTraining/2016021615-LUN0.csv.txt"

# Load assuming no header and last column is the label
df = pd.read_csv(file_path, header=None)

# Separate features and labels
X = df.iloc[:, :-1]  # All columns except the last
y = df.iloc[:, -1]   # Last column as label

# Optional: assign column names for better readability in feature importance
feature_names = [
    "mod_256", "page_offset", "page_index", "extended_page_index", 
    "bit_entropy", "bit_parity", "access_type", "neighbor_access_density", 
    "distance_to_similar", "request_size", "size_in_pages"
]

# === Step 2: Train the decision tree ===
clf = DecisionTreeClassifier(random_state=42)
clf.fit(X, y)

# === Step 3: Predict using the same training set ===
y_pred = clf.predict(X)

# === Step 4: Evaluate the model ===
accuracy = accuracy_score(y, y_pred) * 100
precision = precision_score(y, y_pred, zero_division=0) * 100
recall = recall_score(y, y_pred, zero_division=0) * 100

print("==== Evaluation on Training Data ====")
print(f"Accuracy  : {accuracy:.2f} %")
print(f"Precision : {precision:.2f} %")
print(f"Recall    : {recall:.2f} %")

# === Step 5: Feature importances ===
print("\n==== Feature Importances ====")
importances = clf.feature_importances_
for name, importance in zip(feature_names, importances):
    print(f"{name:<25}: {importance:.4f}")
