import os
import pandas as pd
from sklearn.tree import DecisionTreeClassifier
from sklearn.metrics import accuracy_score, precision_score, recall_score, f1_score
from tqdm import tqdm

# === Configuration ===
folder_path = "//home/waqar/MLCache/ESL/trainingFiles/newTrainingonelineTraining//"
output_file = "onlineTraning_train_test_detailed_metrics.csv"

# === Collect all .txt files ===
all_files = sorted([
    os.path.join(folder_path, f)
    for f in os.listdir(folder_path)
    if f.endswith(".txt")
])

if len(all_files) == 0:
    raise ValueError("No .txt files found in the folder!")

# === Prepare output CSV ===
with open(output_file, "w") as f:
    f.write("File_Name,Accuracy,Precision,Recall,F1_Score\n")

# === Process each file: Train and test on same file ===
for file in tqdm(all_files, desc="Self Train-Test Evaluation"):
    try:
        df = pd.read_csv(file, header=None)
        X = df.iloc[:, :-1]
        y = df.iloc[:, -1]

        clf = DecisionTreeClassifier(max_depth=10, random_state=42)
        clf.fit(X, y)

        y_pred = clf.predict(X)
        accuracy = accuracy_score(y, y_pred) * 100
        precision = precision_score(y, y_pred, zero_division=0) * 100
        recall = recall_score(y, y_pred, zero_division=0) * 100
        f1 = f1_score(y, y_pred, zero_division=0) * 100

        with open(output_file, "a") as f_out:
            f_out.write(f"{os.path.basename(file)},{accuracy:.2f},{precision:.2f},{recall:.2f},{f1:.2f}\n")
    except Exception as e:
        with open(output_file, "a") as f_out:
            f_out.write(f"{os.path.basename(file)},ERROR,{e},{e},{e}\n")

print(f"\n✅ Finished. Metrics saved to: {output_file}")
