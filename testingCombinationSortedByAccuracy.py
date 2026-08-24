import os
import random
import itertools
import pandas as pd
from sklearn.tree import DecisionTreeClassifier
from sklearn.metrics import accuracy_score, precision_score, recall_score
from tqdm import tqdm

# === Configuration ===
folder_path = "/home/waqar/MLCache/ESL/trainingFiles/newTrainingFullHistory/"
output_file = "decision_tree_accuracy_results_100Fullhisotrycomb.csv"
summary_file = "sorted_combinations_by_avg_accuracy_100CombFullHistory.csv"
num_combinations = 100
random.seed(42)

# === Collect all .txt files ===
all_files = sorted([
    os.path.join(folder_path, f)
    for f in os.listdir(folder_path)
    if f.endswith(".txt")
])

if len(all_files) != 20:
    raise ValueError(f"Expected exactly 17 files, but found {len(all_files)}")

# === Prepare combinations ===
all_combinations = list(itertools.combinations(all_files, 10))
random_combinations = random.sample(all_combinations, num_combinations)

# === Prepare output CSV ===
with open(output_file, "w") as f:
    f.write("Combination_ID,Train_Files,Test_File,Accuracy,Precision,Recall\n")

# === Track averages for sorting ===
combination_summaries = []

# === Process each combination ===
for idx, train_files in enumerate(tqdm(random_combinations, desc="Evaluating combinations")):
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
