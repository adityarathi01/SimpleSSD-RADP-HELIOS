#!/bin/bash

# Set the name of the program executable
#program_name="your_program_name"
#input_folder="/home/waqar/Documents/synthetic_traces_Size4KB12Kb/"
input_folder="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/ReadIntensiveTraces/readIntensiveTracesForCache/"
#input_folder="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/WriteIntensiveTraces/prnTrace/"
input_folder3="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/"
input_folder2="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/largeSizeTraces/"
# #input_folder3="/home/waqar/Documents/FinalTracesSyntheticWithupdatedLocality/"
#input_folder="/home/waqar/Documents/FinalTracesSyntheticWithupdatedLocality/"
#input_files=$(ls "$input_folder")
#input_files="web_0.txt"
input_files=()
for folder in "$input_folder2" "$input_folder" "$input_folder3"; do
#for folder in "$input_folder"; do
    if [ -d "$folder" ]; then
        for file in "$folder"*; do
            input_files+=("$file")
        done
    else
        echo "Warning: Folder $folder does not exist or is inaccessible."
    fi
done
new_eviction_policy="0"
cacheEviction="2"
fill_ratio="0.80"
invalid_ratio="0.0"
gc="0.03"
RamSize="67108864"
reuseDistance="1024"
modifiedEvictionPolicy="0"
CacheWaySize="128"
#/home/waqar/Downloads/EDGCJournal/EDGCStats/ShortTestGreedy/ "0.334" 134217728
# Outer loop for multiple runs with different RamSize values 134217728 /home/waqar/Downloads/readBypasingwork/MinWritesToFlash/Associativity/SynAssociativeity/
#reuseDistance="0"
#for reuseDistance in "500" ; do
#for CacheWaySize in "2" "4" "8" "16" "32" "64" "128" "256" "512" "1024" "2048" "4096" "8192" ; do
#for modifiedEvictionPolicy in "1" "2" "3" ; do MyApproachBypassRun
for modifiedEvictionPolicy in "1" ; do
    output_folder="/home/waqar/Downloads/readBypasingwork/MinWritesToFlash/MotivationResults/bypassVsNoBypass/StatBypassing10M/NOBypassingoptimalRun2/" #lastt buckt4 NoHotColdAcessCountAndEvictionCountConsecutive greedyTEst128GB
   # output_folder="$reuseDistance/"
    mkdir -p "$output_folder"

    # Loop through each input file  
    for input_file in "${input_files[@]}"; do
        # Extract the filename from the full path
        filename=$(basename "$input_file")
        # Update the configuration file with the current input file name and RamSizewaqa
        sed -i "s#^File = .*#File = $input_file#" config/sample.cfg
        sed -i "351s@^EvictPolicy = .*@EvictPolicy = $new_eviction_policy@" simplessd/config/sample.cfg
        sed -i "336s@^FillRatio = .*@FillRatio = $fill_ratio@" simplessd/config/sample.cfg
        sed -i "341s@^InvalidPageRatio = .*@InvalidPageRatio = $invalid_ratio@" simplessd/config/sample.cfg
        sed -i "387s@^CacheWaySize = .*@CacheWaySize = $CacheWaySize@" simplessd/config/sample.cfg
        sed -i "358s@^GCThreshold = .*@GCThreshold = $gc@" simplessd/config/sample.cfg
        sed -i "386s@^CacheSize = .*@CacheSize = $RamSize@" simplessd/config/sample.cfg
        sed -i "422s@^EvictPolicy = .*@EvictPolicy = $cacheEviction@" simplessd/config/sample.cfg
        sed -i '86s/\(bool useGhostCache *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i '85s/\(bool moveSelectedPagesToCache *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i '119s/\(bool cacheBypassing *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i '123s/\(bool optimalReplacementPolicyUSed *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i '133s/\(bool useHotColdSaperation *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i "145s/\(long long reuseDistanceClassification *= *\)[^;]*/\1$reuseDistance/" simplessd/icl/global_point.cc
        sed -i "148s/\(uint32_t evictionPolicyNumber  *= *\)[^;]*/\1$modifiedEvictionPolicy/" simplessd/icl/global_point.cc
        sed -i '146s/\(bool updateEviction *= *\)\(false\)/\1true/' simplessd/icl/global_point.cc
        sed -i '152s/\(bool optimalBypassing *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        # Compile the program
        make

        # Run the program in the background with output redirected to the specific folder
        ./simplessd-standalone ./config/sample.cfg ./simplessd/config/sample.cfg ./result > "$output_folder/$filename" &
        # Wait for some time before starting the next run (you can adjust this time)
        sleep 2
    done

    # Wait for all background processes to finish
    wait
done
echo "All simulations completed. Running Python script..."
#python3 shortExcel.py

echo "Python script execution completed."