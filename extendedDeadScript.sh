#!/bin/bash
input_folder2="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/ReadIntensiveTraces/tracesForDeadPages/"
input_folder="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/"
input_files=()
#for folder in "$input_folder2" "$input_folder" "$input_folder3"; do
for folder in "$input_folder2" "$input_folder"; do
    if [ -d "$folder" ]; then
        for file in "$folder"*; do
            input_files+=("$file")
        done
    else
        echo "Warning: Folder $folder does not exist or is inaccessible."
    fi
done

output_folder="/home/waqar/Downloads/readBypasingwork/ESL/realTimePredForAllRequestTrueLable/" #lastt buckt4 NoHotColdAcessCountAndEvictionCountConsecutive greedyTEst128GB
   # output_folder="$reuseDistance/"
    mkdir -p "$output_folder"

    # Loop through each input file  
    for input_file in "${input_files[@]}"; do
        # Extract the filename from the full path
        filename=$(basename "$input_file")
       echo $input_file
        
        # Wait for some time before starting the next run (you can adjust this time)
        python3 realTimePredForAllRequestTrueLable.py $input_file > "$output_folder/$filename" &
        sleep 4
    done

    # Wait for all background processes to finish
     wait



echo "Python Online Training script execution completed."