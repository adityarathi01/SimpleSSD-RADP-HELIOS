import os
import pandas as pd
from sklearn.tree import DecisionTreeClassifier
from sklearn.metrics import accuracy_score, precision_score, recall_score, f1_score
from tqdm import tqdm

# === Configuration ===
train_folder = "/home/waqar/MLCache/ESL/trainingFiles/newTrainingonelineTraining/"
test_folder = "/home/waqar/MLCache/ESL/trainingFiles/onlineTrainingBasedFeatures/"
output_file = "Ntrain_on_folderA_test_on_folderB_detailed_metrics.csv"

# === Collect train and test files ===
train_files = sorted([
    os.path.join(train_folder, f)
    for f in os.listdir(train_folder)
    if f.endswith(".txt")
])

test_files = sorted([
    os.path.join(test_folder, f)
    for f in os.listdir(test_folder)
    if f.endswith(".txt")
])

if len(train_files) == 0:
    raise ValueError("No training .txt files found in the train folder!")
if len(test_files) == 0:
    raise ValueError("No testing .txt files found in the test folder!")

# === Load and concatenate training data ===
train_df_list = [pd.read_csv(file, header=None) for file in train_files]
train_df = pd.concat(train_df_list, ignore_index=True)
X_train = train_df.iloc[:, :-1]
y_train = train_df.iloc[:, -1]

# === Train the model ===
clf = DecisionTreeClassifier(max_depth=10, random_state=42)
clf.fit(X_train, y_train)

# === Prepare output CSV ===
with open(output_file, "w") as f:
    f.write("Test_File,Accuracy,Precision,Recall,F1_Score\n")

# === Evaluate on each test file ===
for test_file in tqdm(test_files, desc="Testing on other folder's files"):
    try:
        df_test = pd.read_csv(test_file, header=None)
        X_test = df_test.iloc[:, :-1]
        y_test = df_test.iloc[:, -1]

        y_pred = clf.predict(X_test)
        accuracy = accuracy_score(y_test, y_pred) * 100
        precision = precision_score(y_test, y_pred, zero_division=0) * 100
        recall = recall_score(y_test, y_pred, zero_division=0) * 100
        f1 = f1_score(y_test, y_pred, zero_division=0) * 100

        with open(output_file, "a") as f_out:
            f_out.write(f"{os.path.basename(test_file)},{accuracy:.2f},{precision:.2f},{recall:.2f},{f1:.2f}\n")
    except Exception as e:
        with open(output_file, "a") as f_out:
            f_out.write(f"{os.path.basename(test_file)},ERROR,{e},{e},{e}\n")

print(f"\n✅ Finished. Metrics saved to: {output_file}")
