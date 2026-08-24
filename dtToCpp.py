import pandas as pd
from sklearn.tree import DecisionTreeClassifier
from sklearn.metrics import accuracy_score, precision_score, recall_score, confusion_matrix
import m2cgen as m2c
import matplotlib.pyplot as plt
from sklearn.tree import plot_tree
# === Step 1: Load training data ===
train_files = [
    "/home/waqar/MLCache/ESL/trainingFiles/newTraining/2016021710-LUN2.csv.txt",
    "/home/waqar/MLCache/ESL/trainingFiles/newTraining/2016021709-LUN1.csv.txt",
    "/home/waqar/MLCache/ESL/trainingFiles/newTraining/2016021709-LUN2.csv.txt"
]

test_file = "/home/waqar/MLCache/ESL/trainingFiles/newTraining/src1_0.txt"

# Combine training data
train_dfs = [pd.read_csv(f, header=None) for f in train_files]
train_df = pd.concat(train_dfs, ignore_index=True)
X_train = train_df.iloc[:, :-1]
y_train = train_df.iloc[:, -1]

# Load test data
test_df = pd.read_csv(test_file, header=None)
X_test = test_df.iloc[:, :-1]
y_test = test_df.iloc[:, -1]

# === Step 2: Train decision tree ===
clf = DecisionTreeClassifier(max_depth=5,random_state=42)
clf.fit(X_train, y_train)

# === Step 3: Evaluation ===
y_pred = clf.predict(X_test)

accuracy = accuracy_score(y_test, y_pred) * 100
precision = precision_score(y_test, y_pred, zero_division=0) * 100
recall = recall_score(y_test, y_pred, zero_division=0) * 100
tn, fp, fn, tp = confusion_matrix(y_test, y_pred).ravel()

print("==== Evaluation on Test Data ====")
print(f"Accuracy         : {accuracy:.2f} %")
print(f"Precision        : {precision:.2f} %")
print(f"Recall           : {recall:.2f} %")
print()
print("==== Confusion Matrix Breakdown ====")
print(f"True Positives   : {tp}")
print(f"True Negatives   : {tn}")
print(f"False Positives  : {fp}")
print(f"False Negatives  : {fn}")

# === Step 4: Export to C++ using m2cgen ===
cpp_code = m2c.export_to_c(clf)
cpp_code = cpp_code.replace("double score", "size_t predict")
cpp_code = cpp_code.replace("return ", "return (size_t) ")
with open("generated_tree.cpp", "w") as f:
    f.write(cpp_code)

print("\n✅ C++ code written to 'generated_tree_new.cpp'")
plt.figure(figsize=(20, 10))
plot_tree(clf, filled=True, feature_names=[f"F{i}" for i in range(X_train.shape[1])], class_names=["0", "1"])
plt.title("Decision Tree (max_depth=5)")
plt.show()
plt.savefig("DeadpageClassifier.png", bbox_inches='tight', dpi=900)