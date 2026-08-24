import pandas as pd
import numpy as np
import os

# Folder containing TXT files
folder_path = "/home/waqar/MLCache/ESL/RegionProfileCorrelation12/"  # Replace with your folder path
output_file = "all_region_summary_resultsPurity12Bits.csv"

# Function to compute Moran's I
def morans_I(values):
    N = len(values)
    w = np.zeros((N, N))
    for i in range(N-1):
        w[i,i+1] = 1
        w[i+1,i] = 1
    W = w.sum()
    mean_val = np.mean(values)
    numerator = 0.0
    for i in range(N):
        for j in range(N):
            numerator += w[i,j] * (values[i]-mean_val)*(values[j]-mean_val)
    denominator = ((values - mean_val)**2).sum()
    return (N/W) * (numerator / denominator)

# Prepare list to collect results
results = []

# Loop over TXT files in the folder
for filename in os.listdir(folder_path):
    if filename.endswith(".txt"):
        file_path = os.path.join(folder_path, filename)
        # Read TXT file as CSV
        print(file_path)
        df = pd.read_csv(file_path, sep=",")  # adjust sep if needed

        # Skip file if 'DoARatio' column is missing
        if 'DoARatio' not in df.columns:
            print(f"Skipping {filename}: 'DoARatio' column not found.")
            continue

        # Per-region dead fraction
        df['dead_fraction'] = df['DoARatio']

        # Purity
        df['purity'] = df['dead_fraction'].apply(lambda p: max(p, 1-p))
        mean_purity = df['purity'].mean()

        # Entropy
        epsilon = 1e-10
        df['entropy'] = df['dead_fraction'].apply(
            lambda p: -(p+epsilon)*np.log2(p+epsilon) - (1-p+epsilon)*np.log2(1-p+epsilon)
        )
        mean_entropy = df['entropy'].mean()
        print(filename, mean_purity, mean_entropy)
        # Moran's I
        # df_sorted = df.sort_values(by='dead_fraction')
        # morans_I_value = morans_I(df_sorted['dead_fraction'].values)

        # Append results
        
        results.append([filename, mean_purity, mean_entropy])

# Save all results to a CSV
#results_df = pd.DataFrame(results, columns=['FileName', 'MeanPurity', 'MeanEntropy', 'MoransI'])
results_df = pd.DataFrame(results, columns=['FileName', 'MeanPurity', 'MeanEntropy'])
results_df.to_csv(output_file, index=False)
print(f"Results saved to {output_file}")
