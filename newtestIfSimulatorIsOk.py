import pandas as pd
from sklearn.tree import DecisionTreeClassifier
from sklearn.metrics import accuracy_score, precision_score, recall_score, confusion_matrix

# === List of training files ===
train_files = [
    "/home/waqar/MLCache/ESL/trainingFiles/newTrainingSRC/2016021710-LUN2.csv.txt",
    "/home/waqar/MLCache/ESL/trainingFiles/newTrainingSRC/2016021709-LUN1.csv.txt",
    "/home/waqar/MLCache/ESL/trainingFiles/newTrainingSRC/2016021709-LUN2.csv.txt",
    "/home/waqar/MLCache/ESL/trainingFiles/newTrainingSRC/proj_1.txt"
    ]

# === Test file ===
#test_file = "/home/waqar/MLCache/ESL/trainingFiles/newTrainingSRC/src1_0.txt" 
test_file = "/home/waqar/MLCache/ESL/trainingFiles/newTrainingSRC/2016021709-LUN2.csv.txt" 

# === Load and combine all training files ===
train_dfs = [pd.read_csv(file, header=None) for file in train_files]
train_df = pd.concat(train_dfs, ignore_index=True)

# === Separate features and labels ===
X_train = train_df.iloc[:, :-1]
y_train = train_df.iloc[:, -1]

# === Load test data ===
test_df = pd.read_csv(test_file, header=None)
X_test = test_df.iloc[:, :-1]
y_test = test_df.iloc[:, -1]

# === Train decision tree ===
clf = DecisionTreeClassifier(max_depth=10,random_state=42)
clf.fit(X_train, y_train)

# === Predict on test data ===
y_pred = clf.predict(X_test)

# === Metrics ===
print(f"Number of test data points: {len(y_test)}")  # ← Add this line

accuracy  = accuracy_score(y_test, y_pred) * 100
precision = precision_score(y_test, y_pred, zero_division=0) * 100
recall    = recall_score(y_test, y_pred, zero_division=0) * 100
tn, fp, fn, tp = confusion_matrix(y_test, y_pred).ravel()

# === Output ===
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
print("\n==== Each Test Data Point ====")
# for idx in range(len(X_test)):
#     features = X_test.iloc[idx].tolist()
#     true_label = y_test.iloc[idx]
#     predicted_label = y_pred[idx]
#     print(f"Data Point {idx+1}: Features = {features}, True Label = {true_label}, Predicted = {predicted_label}")
    