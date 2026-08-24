import numpy as np
import pandas as pd
from sklearn.tree import DecisionTreeClassifier
from sklearn.tree import export_text
from sklearn.metrics import accuracy_score

# Read the data from CSV file
filename = '/home/waqar/MLCache/dummy_dataset.csv'  # Change this if your file has a different name
data = pd.read_csv(filename, header=None)  # No header row

# Separate features and labels
X = data.iloc[:, :-1].values  # All columns except the last one
y = data.iloc[:, -1].values   # Last column as label

# Create and train the Decision Tree model
dt = DecisionTreeClassifier()
dt.fit(X, y)

print("Model trained successfully!")

# Predict on the same training data
test_filename = '/home/waqar/MLCache/dummy_test_dataset.csv'
test_data = pd.read_csv(test_filename, header=None)

X_test = test_data.iloc[:, :-1].values  # Features
y_test = test_data.iloc[:, -1].values   # Labels

# Predict on test data
y_pred = dt.predict(X_test)

# Calculate accuracy on test data
accuracy = accuracy_score(y_test, y_pred)
print(f"Test Accuracy: {accuracy * 100:.2f}%")
# Optional: View the tree structure (text format)
# tree_rules = export_text(dt, feature_names=["feature1", "feature2", "feature3"])
# print(tree_rules)
