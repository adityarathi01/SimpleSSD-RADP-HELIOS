import os
import random
import itertools
import pandas as pd
from sklearn.tree import DecisionTreeClassifier
from sklearn.metrics import accuracy_score
from tqdm import tqdm

# === Configuration ===
folder_path = "/home/waqar/MLCache/ESL/trainingFiles/newTrainingSRCTest/"
output_file = "decision_tree_accuracy_results.csv"
num_combinations = 50
random.seed(42)  # for reproducibility

# === Collect all .txt files ===
all_files = sorted([
    os.path.join(folder_path, f)
    for f in os.listdir(folder_path)
    if f.endswith(".txt")
])

if len(all_files) != 17:
    raise ValueError(f"Expected exactly 17 files, but found {len(all_files)}")

# === Prepare combinations ===
all_combinations = list(itertools.combinations(all_files, 8))
random_combinations = random.sample(all_combinations, num_combinations)

# === Prepare output CSV ===
with open(output_file, "w") as f:
    f.write("Combination_ID,Train_Files,Test_File,Accuracy\n")

# === Process each combination ===
for idx, train_files in enumerate(tqdm(random_combinations, desc="Evaluating combinations")):
    test_files = [f for f in all_files if f not in train_files]
    train_df_list = [pd.read_csv(file, header=None) for file in train_files]
    train_df = pd.concat(train_df_list, ignore_index=True)

    X_train = train_df.iloc[:, :-1]
    y_train = train_df.iloc[:, -1]

    clf = DecisionTreeClassifier(max_depth=10, random_state=42)
    clf.fit(X_train, y_train)

    # Evaluate one by one
    with open(output_file, "a") as f:
        for test_file in test_files:
            try:
                test_df = pd.read_csv(test_file, header=None)
                X_test = test_df.iloc[:, :-1]
                y_test = test_df.iloc[:, -1]
                y_pred = clf.predict(X_test)
                acc = accuracy_score(y_test, y_pred) * 100
                f.write(f"{idx+1},\"{';'.join(os.path.basename(tf) for tf in train_files)}\",{os.path.basename(test_file)},{acc:.2f}\n")
            except Exception as e:
                f.write(f"{idx+1},\"{';'.join(os.path.basename(tf) for tf in train_files)}\",{os.path.basename(test_file)},ERROR: {e}\n")

print(f"\n✅ Finished. Results saved to {output_file}")
