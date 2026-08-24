import pandas as pd

df = pd.DataFrame({
    'TraceFile': ['hm_0', 'prn_0', 'prn_1', 'proj_0', 'prxy_0', 'prxy_1', 'src1_2', 'stg_0', 'ts_0', 'usr_0', 'web_0'],
    'OptimalHitrate': [58.55, 59.13, 24.81, 23.68, 61.64, 50.64, 28.67, 45.68, 70.10, 74.23, 29.75],
    'AllBypass': [97.85, 98.75, 91.06, 96.78, 92.11, 74.06, 99.13, 98.13, 96.48, 98.10, 99.44]
})

correlation = df['OptimalHitrate'].corr(df['AllBypass'])
print(f"Correlation between Optimal Hitrate and AllBypass: {correlation:.3f}")
