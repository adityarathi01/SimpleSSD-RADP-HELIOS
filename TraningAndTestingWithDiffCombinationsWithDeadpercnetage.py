import os
import random
import itertools
import pandas as pd
from sklearn.tree import DecisionTreeClassifier
from sklearn.metrics import accuracy_score, precision_score, recall_score
from tqdm import tqdm

# === Manually defined % of dead pages per trace file ===
# (Update this dictionary with your actual data)
dead_page_percentages = {
    "2016021615-LUN0.csv.txt": 79.28,
    "2016021709-LUN1.csv.txt": 59.19,
    "2016021709-LUN2.csv.txt": 57.75,
    "2016021709-LUN6.csv.txt": 56.58,
    "2016021710-LUN2.csv.txt": 66.44,
    "2016021715-LUN0.csv.txt": 74.61,
    "hm_0.txt": 15.06,
    "prn_0.txt": 64.30,
    "prn_1.txt": 39.02,
    "proj_0.txt": 28.55,
    "proj_1.txt": 65.72,
    "proj_2.txt": 77.44,
    "prxy_0.txt": 20.13,
    "prxy_1.txt": 57.26,
    "src1_0.txt": 78.69,
    "src1_2.txt": 4.65,
    "src2_1.txt": 12.02,
    "stg_0.txt": 92.26,
    "web_0.txt": 66.99,
    "usr_1.txt": 68.61
}

# === Configuration ===
folder_path = "/home/waqar/MLCache/ESL/trainingFiles/newTrainingSRCTest/"
output_file = "decision_tree_accuracy_results_10comb.csv"
summary_file = "sorted_combinations_by_avg_accuracy_10Comb.csv"
num_combinations = 1
random.seed(42)

# === Collect all .txt files ===
all_files = sorted([
    os.path.join(folder_path, f)
    for f in os.listdir(folder_path)
    if f.endswith(".txt")
])

if len(all_files) != 20:
    raise ValueError(f"Expected exactly 17 files, but found {len(all_files)}")

# === Group files into bins based on dead-page percentage ===
low_dead, mid_dead, high_dead = [], [], []

for f in all_files:
    base = os.path.basename(f)
    dead_percent = dead_page_percentages.get(base, 0)
    if dead_percent < 20:
        low_dead.append(f)
    elif dead_percent < 50:
        mid_dead.append(f)
    else:
        high_dead.append(f)

# === Create balanced combinations ===
balanced_combinations = []
# print(low_dead)
# print(mid_dead)
# print(high_dead)
for _ in range(num_combinations * 2):  # extra trials to ensure enough valid samples
    if len(low_dead) >= 2 and len(mid_dead) >= 3 and len(high_dead) >= 5:
        train_sample = random.sample(low_dead, 2) + \
                       random.sample(mid_dead, 3) + \
                       random.sample(high_dead, 5)
        train_sample = sorted(train_sample)
        print(train_sample)
        if train_sample not in balanced_combinations:
            balanced_combinations.append(train_sample)
    if len(balanced_combinations) == num_combinations:
        break

if len(balanced_combinations) < num_combinations:
    raise ValueError("Not enough valid combinations based on provided dead page percentages.")

# === Prepare output CSV ===
with open(output_file, "w") as f:
    f.write("Combination_ID,Train_Files,Test_File,Accuracy,Precision,Recall\n")

# === Track averages for sorting ===
combination_summaries = []

# === Process each combination ===
for idx, train_files in enumerate(tqdm(balanced_combinations, desc="Evaluating combinations")):
    test_files = [f for f in all_files if f not in train_files]
    train_df_list = [pd.read_csv(file, header=None) for file in train_files]
    train_df = pd.concat(train_df_list, ignore_index=True)

    X_train = train_df.iloc[:, :-1]
    y_train = train_df.iloc[:, -1]

    # Print class distribution in training set
    print(f"\n📊 Train class distribution for combination {idx+1}:")
    print(y_train.value_counts())

    # === Modified classifier with class_weight to handle imbalance ===
    clf = DecisionTreeClassifier(max_depth=5, class_weight='balanced', random_state=42)
    clf.fit(X_train, y_train)

    acc_list, prec_list, rec_list = [], [], []

    # Evaluate one by one
    with open(output_file, "a") as f:
        for test_file in test_files:
            try:
                test_df = pd.read_csv(test_file, header=None)
                X_test = test_df.iloc[:, :-1]
                y_test = test_df.iloc[:, -1]
                y_pred = clf.predict(X_test)

                accuracy = accuracy_score(y_test, y_pred) * 100
                precision = precision_score(y_test, y_pred, zero_division=0) * 100
                recall = recall_score(y_test, y_pred, zero_division=0) * 100

                acc_list.append(accuracy)
                prec_list.append(precision)
                rec_list.append(recall)

                f.write(f"{idx+1},\"{';'.join(os.path.basename(tf) for tf in train_files)}\",{os.path.basename(test_file)},{accuracy:.2f},{precision:.2f},{recall:.2f}\n")
            except Exception as e:
                f.write(f"{idx+1},\"{';'.join(os.path.basename(tf) for tf in train_files)}\",{os.path.basename(test_file)},ERROR,{e},{e}\n")

    if acc_list:
        avg_acc = sum(acc_list) / len(acc_list)
        avg_prec = sum(prec_list) / len(prec_list)
        avg_rec = sum(rec_list) / len(rec_list)
        combination_summaries.append({
            "Combination_ID": idx + 1,
            "Train_Files": ';'.join(os.path.basename(f) for f in train_files),
            "Average_Accuracy": avg_acc,
            "Average_Precision": avg_prec,
            "Average_Recall": avg_rec
        })

# === Write sorted summary ===
summary_df = pd.DataFrame(combination_summaries)
summary_df = summary_df.sort_values(by="Average_Accuracy", ascending=False)
summary_df.to_csv(summary_file, index=False)

print(f"\n✅ Finished.")
print(f"- Detailed per-file results saved to: {output_file}")
print(f"- Sorted summary saved to         : {summary_file}")
