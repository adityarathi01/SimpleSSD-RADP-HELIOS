#!/bin/bash

echo "Filename, Total_Pages, Dead_Pages, Dead_Percentage"

for file in /home/waqar/MLCache/optimalOracle/*.{txt,csv.txt}; do
    total=$(wc -l < "$file")
    dead=$(awk -F',' '$2 == 1' "$file" | wc -l)

    if [ "$total" -gt 0 ]; then
        percent=$(awk -v d="$dead" -v t="$total" 'BEGIN { printf "%.2f", (d / t) * 100 }')
    else
        percent="0.00"
    fi

    echo "$file, $total, $dead, $percent%"
done