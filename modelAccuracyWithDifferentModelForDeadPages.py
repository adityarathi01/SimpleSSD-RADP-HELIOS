import os
import random
import itertools
import pandas as pd
from tqdm import tqdm
from sklearn.tree import DecisionTreeClassifier
from sklearn.svm import SVC
from sklearn.linear_model import Perceptron, LogisticRegression
from sklearn.metrics import accuracy_score, precision_score, recall_score

try:
    from xgboost import XGBClassifier
    xgboost_available = True
except ImportError:
    xgboost_available = False
    print("⚠️ XGBoost not installed. Skipping XGBoost model.")

# === Configuration ===
folder_path = "/home/waqar/MLCache/ESL/trainingFiles/newTrainingSRCTest/"
output_file = "ml_model_accuracy_results.csv"
summary_file = "ml_model_summary_by_avg_accuracy.csv"
num_combinations = 500
random.seed(42)

# === Collect all .txt files ===
all_files = sorted([
    os.path.join(folder_path, f)
    for f in os.listdir(folder_path)
    if f.endswith(".txt")
])

if len(all_files) != 17:
    raise ValueError(f"Expected exactly 17 files, but found {len(all_files)}")

# === Define models to evaluate ===
models = {
    "DecisionTree": DecisionTreeClassifier(max_depth=5, random_state=42),
    "SVM": SVC(kernel="linear", probability=True, random_state=42),
    "Perceptron": Perceptron(max_iter=1000, random_state=42),
    "LogisticRegression": LogisticRegression(max_iter=1000, random_state=42)
}

if xgboost_available:
    models["XGBoost"] = XGBClassifier(use_label_encoder=False, eval_metric='logloss', verbosity=0)

# === Prepare combinations ===
all_combinations = list(itertools.combinations(all_files, 8))
random_combinations = random.sample(all_combinations, num_combinations)

# === Prepare output file ===
with open(output_file, "w") as f:
    f.write("Model,Combination_ID,Train_Files,Test_File,Accuracy,Precision,Recall\n")

# === Track average metrics for each model and combination ===
combination_summaries = []

# === Evaluate all combinations ===
for idx, train_files in enumerate(tqdm(random_combinations, desc="Evaluating combinations")):
    test_files = [f for f in all_files if f not in train_files]

    # Load training data
    train_df_list = [pd.read_csv(file, header=None) for file in train_files]
    train_df = pd.concat(train_df_list, ignore_index=True)
    X_train = train_df.iloc[:, :-1]
    y_train = train_df.iloc[:, -1]

    for model_name, model in models.items():
        try:
            model.fit(X_train, y_train)
        except Exception as e:
            print(f"❌ Failed training {model_name} on combination {idx+1}: {e}")
            continue

        acc_list, prec_list, rec_list = [], [], []

        with open(output_file, "a") as f:
            for test_file in test_files:
                try:
                    test_df = pd.read_csv(test_file, header=None)
                    X_test = test_df.iloc[:, :-1]
                    y_test = test_df.iloc[:, -1]
                    y_pred = model.predict(X_test)

                    acc = accuracy_score(y_test, y_pred) * 100
                    prec = precision_score(y_test, y_pred, zero_division=0) * 100
                    rec = recall_score(y_test, y_pred, zero_division=0) * 100

                    acc_list.append(acc)
                    prec_list.append(prec)
                    rec_list.append(rec)

                    f.write(f"{model_name},{idx+1},\"{';'.join(os.path.basename(tf) for tf in train_files)}\",{os.path.basename(test_file)},{acc:.2f},{prec:.2f},{rec:.2f}\n")
                except Exception as e:
                    f.write(f"{model_name},{idx+1},\"{';'.join(os.path.basename(tf) for tf in train_files)}\",{os.path.basename(test_file)},ERROR,{e},{e}\n")

        if acc_list:
            avg_acc = sum(acc_list) / len(acc_list)
            avg_prec = sum(prec_list) / len(prec_list)
            avg_rec = sum(rec_list) / len(rec_list)
            combination_summaries.append({
                "Model": model_name,
                "Combination_ID": idx + 1,
                "Train_Files": ';'.join(os.path.basename(f) for f in train_files),
                "Average_Accuracy": avg_acc,
                "Average_Precision": avg_prec,
                "Average_Recall": avg_rec
            })

# === Save summary sorted by model and accuracy ===
summary_df = pd.DataFrame(combination_summaries)
summary_df = summary_df.sort_values(by=["Model", "Average_Accuracy"], ascending=[True, False])
summary_df.to_csv(summary_file, index=False)

print(f"\n✅ Completed evaluation of all models.")
print(f"- Per-file detailed results saved to : {output_file}")
print(f"- Summary sorted by model & accuracy : {summary_file}")
