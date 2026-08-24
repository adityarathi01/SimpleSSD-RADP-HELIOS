#!/bin/bash

# Set the name of the program executable
#program_name="your_program_name" input_folder="/home/waqar/Documents/FinalTracesSyntheticWithupdatedLocality/"
#input_folder="/home/waqar/Documents/synthetic_traces_Size4KB12Kb/"
# input_folder3="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/ReadIntensiveTraces/readIntensiveTracesForCache/" /home/waqar/Downloads/MSR_SimpleSSD/MSR1/ReadIntensiveTraces/tracesForDeadPages/
#input_folder="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/WriteIntensiveTraces/prnTrace/"
input_folder2="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/DataSetForTraining/"
# # input_folder4="/home/waqar/Documents/WorkloadsSyntheticWork3/"
# #for folder in "$input_folder2" "$input_folder" "$input_folder3"; do
input_files=()

for folder in "$input_folder" "$input_folder2" "$input_folder4"; do
    if [ -d "$folder" ]; then
        for file in "$folder"*; do
            input_files+=("$file")
        done
    else
        echo "Warning: Folder $folder does not exist or is inaccessible."
    fi
done
# input_files2=(
#   "/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/hm_0.txt"
#    "/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/src1_2.txt"
#     "/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/proj_0.txt"
#     "/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/usr_0.txt"
#     "/home/waqar/Downloads/MSR_SimpleSSD/MSR1/ReadIntensiveTraces/readIntensiveTracesForCache/ts_0.txt"
#     "/home/waqar/Downloads/MSR_SimpleSSD/MSR1/ReadIntensiveTraces/readIntensiveTracesForCache/usr_2.txt"
#   )
  input_files2=(
#   "/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/DataSetForTraining/stg_0.txt"
#   "/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/DataSetForTraining/2016021615-LUN0.csv.txt"
  #"/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/hm_0.txt"
  )
input_files+=("${input_files2[@]}")
new_eviction_policy="0"
cacheEviction="2"
fill_ratio="0.80"
invalid_ratio="0.0"
gc="0.35"
RamSize="134217728"
reuseDistance="1024"
modifiedEvictionPolicy="5"
CacheWaySize="128"
#/home/waqar/Downloads/EDGCJournal/EDGCStats/ShortTestGreedy/ "0.334" 134217728
# Outer loop for multiple runs with different RamSize values 134217728 /home/waqar/Downloads/readBypasingwork/MinWritesToFlash/Associativity/SynAssociativeity/
#reuseDistance="0"
#for reuseDistance in "500" ; do
#for CacheWaySize in "2" "4" "8" "16" "32" "64" "128" "256" "512" "1024" "2048" "4096" "8192" ; doConfInit15AllRegionBitsRun
#for modifiedEvictionPolicy in "2" "6" "7" "8"  ; do
#for regionOffset in "2" "4" "8" "16" "32" "64" "128" "256" "512" "1024" "2048" "4096" "8192" "16384" "32768" "65536"; do  intializationWithExtraeamsConfidenceis7
# for regionEntries in 512 1024 2048 ; do
#for regionOffset in  8 9 10 11 12 13 14 15 ; do 
#for regionOffset in {0..15} ;
for regionOffset in 1 ; do  
    output_folder="/home/waqar/Downloads/readBypasingwork/ESL/motivation/RADPWithREplacment/RADPModified/" #lastt buckt4 NoHotColdAcessCountAndEvictionCountConsecutive greedyTEst128GB
   # output_folder="$reuseDistance/"
    mkdir -p "$output_folder"

    # Loop through each input file  
    for input_file in "${input_files[@]}"; do
        # Extract the filename from the full path
        echo $input_file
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
        sed -i '119s/\(bool cacheBypassing *= *\)\(false\)/\1true/' simplessd/icl/global_point.cc
        sed -i '123s/\(bool optimalReplacementPolicyUSed *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i '133s/\(bool useHotColdSaperation *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i "145s/\(long long reuseDistanceClassification *= *\)[^;]*/\1$reuseDistance/" simplessd/icl/global_point.cc
        sed -i "148s/\(uint32_t evictionPolicyNumber  *= *\)[^;]*/\1$modifiedEvictionPolicy/" simplessd/icl/global_point.cc
        sed -i '146s/\(bool updateEviction *= *\)\(false\)/\1true/' simplessd/icl/global_point.cc
        sed -i '152s/\(bool optimalBypassing *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        #sed -i "158/\(uint32_t regionOffSetSize  *= *\)[^;]*/\1$regionOffset/" simplessd/icl/global_point.cc
        sed -i "158s/\(int\s\+regionOffSetSize\s*=\s*\)[^;]*/\1$regionOffset/" simplessd/icl/global_point.cc
       #sed -i "366s/\(uint8_t\s\+confidenceCounter\s*=\s*\)[^;]*/\1$regionOffset/" simplessd/icl/generic_cache.hh

        # Compile the program
        make -j12

        # Run the program in the background with output redirected to the specific folder
        ./simplessd-standalone ./config/sample.cfg ./simplessd/config/sample.cfg ./result > "$output_folder/$filename" &
        # Wait for some time before starting the next run (you can adjust this time)
        sleep 2
        echo "Finished " $filename
    done
    
    # Wait for all background processes to finish
    wait
    
done
#done
echo "All simulations completed. Running Python script..."
# echo "Running readbypassing.sh..."
# ./readbypassing.sh
echo "completed readbypassing.sh..."
python3 averageAccuracy.py

# echo "Python script execution completed."
# 1876  python3 extendedCombinedDeadPageClassfier.py /home/waqar/Downloads/MSR_SimpleSSD/MSR1/ReadIntensiveTraces/tracesForDeadPages/*.{txt,csv.txt} extendedOutputFile.csv
# 1877  python3 oneByOneFileTest.py extendedOutputFile.csv /home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/*.{txt,csv.txt} extendedTestResults.csv