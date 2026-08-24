// #include <iostream>
// #include <vector>
// #include "icl/global_point.hh"
// #include <mlpack/core.hpp>
// #include <mlpack/methods/decision_tree/decision_tree.hpp>
// #include <mlpack/methods/random_forest/random_forest.hpp>
// #include <mlpack/methods/kmeans/kmeans.hpp>
// #include <mlpack/methods/linear_svm/linear_svm.hpp>
// #include <ensmallen.hpp>
// #include <algorithm>
// #include <mlpack/methods/pca/pca.hpp>
// #include <mlpack/core/data/scaler_methods/standard_scaler.hpp>
// #include <mlpack/core/data/split_data.hpp>
// #include <mlpack/methods/hoeffding_trees/hoeffding_tree.hpp>

// // standard includes
// #include <bitset>
// using namespace mlpack;
// using namespace arma;
// using namespace mlpack::tree;
// //using namespace mlpack::ensemble;
// using namespace mlpack::data;
// using namespace mlpack::svm;
// using namespace mlpack::data;
// using namespace mlpack::kmeans;
// using namespace std;
// bool trainHt(const std::string& filename, HoeffdingTree<>& ht);
// size_t predictHt(const HoeffdingTree<>& ht, const double* inputFeatures, size_t featureSize);
// bool trainModel(const std::string& filename, DecisionTree<>& dt);
// size_t predict(const DecisionTree<>& dt, const double* inputFeatures, size_t featureSize);
// //size_t BitEntropy(size_t address);
//  size_t predictSVM(const LinearSVM<>& svm, const double* inputFeatures, size_t featureSize)  ;
//  //void CountLeafClasses(const DecisionTree<>& node, size_t& class0Count, size_t& class1Count);
// bool trainSVMModel(const std::string& filename, LinearSVM<>& svm);
// size_t predictRandomForest(const RandomForest<>& rf, const double* inputFeatures, size_t featureSize);
// bool trainRandomForestModel(const std::string& filename, RandomForest<>& rf);
// //size_t createAddressBasedClusters(const std::string& filename);
//  DecisionTree<> dt;
//  RandomForest<> rf;
//  LinearSVM<> sv;
//  HoeffdingTree<> ht;
//  void score(std::string filename) {
//     //std::string filename = "/home/waqar/MLCache/dummy_dataset.csv";
//    // std::string filename = "features_window.csv";
// //createAddressBasedClusters("/home/waqar/MLCache/SimpleSSD-Standalone/address_access_count.csv");
// //std::cout<<"File Name "<<filename<<"\n";
// //std::exit(0);
//     switch (mlModelUsed) {
//         case 1:  // Decision Tree
//          trainModel(filename, dt);
//         //trainHt(filename,ht);
         
//             break;

//         case 2:  // Random Forest
//         trainRandomForestModel(filename, rf);
            
//             break;

//         case 3:  // SVM
//          trainSVMModel(filename, sv);
            
//             break;

//         default:
//             printf("Please Select the ML Model\n");
//             //return 0;
//     }
// }
//  size_t predict(const DecisionTree<>& dt, const double* inputFeatures, size_t featureSize) {
//     arma::mat inputMat(featureSize, 1); // Create a matrix for the input features
//     for (size_t i = 0; i < featureSize; ++i) {
//         inputMat(i, 0) = inputFeatures[i]; // Populate the matrix
//     }

//     arma::Row<size_t> predictions;
//     dt.Classify(inputMat, predictions); // Perform classification
//     return predictions[0]; // Return the first prediction
// }
// size_t predictHt(const HoeffdingTree<>& ht, const double* inputFeatures, size_t featureSize) {
//     arma::rowvec inputRow(featureSize);
//     for (size_t i = 0; i < featureSize; ++i) {
//         inputRow(i) = inputFeatures[i];
//     }

//     arma::Row<size_t> prediction;
//     ht.Classify(inputRow, prediction);
//     return prediction[0];
// }
// bool trainModel(const std::string& filename, DecisionTree<>& dt) {
//     // Load data from file
//     //printf("ModelTrainingBegin\n");
//     arma::mat data;
//     if (!data::Load(filename, data, false, true)) {  // `false` because no header row
//         std::cerr << "Error: Could not load data." << std::endl;
//         return false;
//     }

//     // Check the size of the data loaded
//     std::cout << "Data size: " << data.n_rows << " rows, " << data.n_cols << " columns." << std::endl;

//     // Separate features and labels
//     arma::mat features = data.rows(0, data.n_rows - 2); // All rows except the last one for features
//     arma::Row<size_t> labels = arma::conv_to<arma::Row<size_t>>::from(data.row(data.n_rows - 1)); // Last row as labels
    
//      //🧪 Print first few features
//     //  std::cout << "=== Feature Data ===" << std::endl;
//     // for (size_t col = 0; col < 10; ++col) {
//     //     std::cout << "Sample " << col << ": ";
//     //     for (size_t row = 0; row < features.n_rows; ++row) {
//     //         std::cout << features(row, col);
//     //         if (row != features.n_rows - 1) std::cout << ", ";
//     //     }
//     //     std::cout << std::endl;
//     // }

//     // Define the number of classes (adjust based on your dataset)
//     const size_t numClasses = 2;  // Adjust based on your dataset

//     // Train a Decision Tree model
//     dt.Train(features, labels, numClasses);
// //std::cout<<" CalCulate Direction "<<dt<<"\n";
//     std::cout << "Model trained successfully." << std::endl;
//     return true;
// }

// bool trainRandomForestModel(const std::string& filename, RandomForest<>& rf) {
//     // Load data from file
//     arma::mat data;
//     if (!Load(filename, data, false, true)) {  // `false` because no header row
//         std::cerr << "Error: Could not load data." << std::endl;
//         return false;
//     }

//     // Separate features and labels
//     arma::mat features = data.rows(1, data.n_rows - 2); // All rows except the last one for features
//     arma::Row<size_t> labels = arma::conv_to<arma::Row<size_t>>::from(data.row(data.n_rows - 1)); // Last row as labels

//     // Define number of classes and number of trees in the forest
//     const size_t numClasses = 2;
//     const size_t numTrees = 10;

//     // Train the Random Forest model
//     rf.Train(features, labels, numClasses, numTrees);

//     std::cout << "Random Forest model trained successfully." << std::endl;
//     return true;
// }

// size_t predictRandomForest(const RandomForest<>& rf, const double* inputFeatures, size_t featureSize) {
//     arma::mat inputMat(featureSize, 1); // Create a matrix for the input features
//     for (size_t i = 0; i < featureSize; ++i) {
//         inputMat(i, 0) = inputFeatures[i]; // Populate the matrix
//     }

//     arma::Row<size_t> predictions;
//     rf.Classify(inputMat, predictions); // Perform classification
//     return predictions[0]; // Return the first prediction
// }
// bool trainSVMModel(const std::string& filename, LinearSVM<>& svm) {
//     // Load data from file
//     arma::mat data;
//     if (!Load(filename, data, false, true)) {  // `false` because no header row
//         std::cerr << "Error: Could not load data." << std::endl;
//         return false;
//     }

//     // Separate features and labels
//     arma::mat features = data.rows(1, data.n_rows - 2); // All rows except the last one for features
//     arma::Row<size_t> labels = arma::conv_to<arma::Row<size_t>>::from(data.row(data.n_rows - 1)); // Last row as labels

//     // Train the SVM model
//     const double lambda = 0.1; // Regularization parameter
//     svm.Train(features, labels, lambda);

//     std::cout << "SVM model trained successfully." << std::endl;
//     return true;
// }

// size_t predictSVM(const LinearSVM<>& svm, const double* inputFeatures, size_t featureSize) {
//     arma::mat inputMat(featureSize, 1); // Create a matrix for the input features
//     for (size_t i = 0; i < featureSize; ++i) {
//         inputMat(i, 0) = inputFeatures[i]; // Populate the matrix
//     }

//     arma::Row<size_t> predictions;
//     svm.Classify(inputMat, predictions); // Perform classification
//     return predictions[0]; // Return the first prediction
// }

// bool trainHt(const std::string& filename, HoeffdingTree<>& ht) {
//     arma::mat data;
//     if (!data::Load(filename, data, false, true)) {
//         std::cerr << "Error: Could not load data from " << filename << std::endl;
//         return false;
//     }
//  data = data.t();  // 
//     if (data.n_rows < 2) {
//         std::cerr << "Data format invalid. Should be features + label row." << std::endl;
//         return false;
//     }
// // Check the size of the data loaded
//     std::cout << "Data size: " << data.n_rows << " rows, " << data.n_cols << " columns." << std::endl;
//     arma::mat features = data.rows(0, data.n_rows - 2);  // All rows except last
//     arma::Row<size_t> labels = arma::conv_to<arma::Row<size_t>>::from(data.row(data.n_rows - 1));

//     const size_t numClasses = 2; // Update if needed

//     // Train incrementally (calls to .Train() on same object accumulate learning)
//     ht.Train(features, labels, numClasses);

//     std::cout << "✅ Hoeffding Tree trained incrementally from: " << filename << std::endl;
//     return true;
// }




// // void CountLeafClasses(const DecisionTree<>& node, size_t& class0Count, size_t& class1Count) {
// //     if (node.NumChildren() == 0) {
// //         // It's a leaf node
// //         size_t predictedClass = node.NumChildren();  // Directly get predicted class

// //         if (predictedClass == 0) {
// //             ++class0Count;
// //         } else if (predictedClass == 1) {
// //             ++class1Count;
// //         }
// //     } else {
// //         // Internal node, recurse into children
// //         for (size_t i = 0; i < node.NumChildren(); ++i) {
// //             CountLeafClasses(node.Child(i), class0Count, class1Count);
// //         }
// //     }
// // }
// void predictedScoreByDT(double* input, double* output) {
//     double var0[2];
//     if (input[6] <= 0.5) {
//         if (input[8] <= 2.5) {
//             if (input[10] <= 1.5) {
//                 if (input[7] <= 0.5) {
//                     if (input[8] <= 0.0) {
//                         var0[0] = 0.0; var0[1] = 1.0;
//                     } else {
//                         var0[0] = 0.16351606805293006; var0[1] = 0.8364839319470699;
//                     }
//                 } else {
//                     if (input[8] <= 1.5) {
//                         var0[0] = 0.9459881481102251; var0[1] = 0.054011851889774865;
//                     } else {
//                         var0[0] = 0.7053425339688412; var0[1] = 0.29465746603115883;
//                     }
//                 }
//             } else {
//                 if (input[10] <= 40.5) {
//                     if (input[9] <= 55296.0) {
//                         var0[0] = 0.523238477993129; var0[1] = 0.47676152200687105;
//                     } else {
//                         var0[0] = 0.2365702479338843; var0[1] = 0.7634297520661157;
//                     }
//                 } else {
//                     var0[0] = 1.0; var0[1] = 0.0;
//                 }
//             }
//         } else {
//             if (input[9] <= 165888.0) {
//                 if (input[8] <= 5.5) {
//                     if (input[8] <= 3.5) {
//                         var0[0] = 0.35707165109034267; var0[1] = 0.6429283489096573;
//                     } else {
//                         var0[0] = 0.2423355025307303; var0[1] = 0.7576644974692697;
//                     }
//                 } else {
//                     if (input[7] <= 4.5) {
//                         var0[0] = 0.13545353445637814; var0[1] = 0.8645464655436219;
//                     } else {
//                         var0[0] = 0.10462141609868754; var0[1] = 0.8953785839013124;
//                     }
//                 }
//             } else {
//                 var0[0] = 1.0; var0[1] = 0.0;
//             }
//         }
//     } else {
//         if (input[10] <= 4.5) {
//             if (input[7] <= 18.5) {
//                 if (input[7] <= 0.5) {
//                     if (input[9] <= 6144.0) {
//                         var0[0] = 0.8039637250174141; var0[1] = 0.19603627498258586;
//                     } else {
//                         var0[0] = 0.5159403051133455; var0[1] = 0.4840596948866544;
//                     }
//                 } else {
//                     if (input[8] <= 499.5) {
//                         var0[0] = 0.9474542331320098; var0[1] = 0.0525457668679902;
//                     } else {
//                         var0[0] = 0.7107461670560206; var0[1] = 0.28925383294397944;
//                     }
//                 }
//             } else {
//                 if (input[7] <= 59.5) {
//                     if (input[8] <= 34.5) {
//                         var0[0] = 0.8528082463327606; var0[1] = 0.14719175366723933;
//                     } else {
//                         var0[0] = 0.6129184120518043; var0[1] = 0.3870815879481957;
//                     }
//                 } else {
//                     if (input[8] <= 9.5) {
//                         var0[0] = 0.829654403567447; var0[1] = 0.17034559643255295;
//                     } else {
//                         var0[0] = 0.3816979819067502; var0[1] = 0.6183020180932498;
//                     }
//                 }
//             }
//         } else {
//             if (input[8] <= 4.5) {
//                 if (input[9] <= 129024.0) {
//                     if (input[7] <= 0.5) {
//                         var0[0] = 0.2873134328358209; var0[1] = 0.7126865671641791;
//                     } else {
//                         var0[0] = 0.9179992199687987; var0[1] = 0.08200078003120125;
//                     }
//                 } else {
//                     if (input[9] <= 151552.0) {
//                         var0[0] = 0.5250922509225092; var0[1] = 0.4749077490774908;
//                     } else {
//                         var0[0] = 0.035830618892508145; var0[1] = 0.9641693811074918;
//                     }
//                 }
//             } else {
//                 if (input[9] <= 75776.0) {
//                     if (input[7] <= 156.5) {
//                         var0[0] = 0.3467022139793671; var0[1] = 0.6532977860206329;
//                     } else {
//                         var0[0] = 0.7718523750662193; var0[1] = 0.22814762493378068;
//                     }
//                 } else {
//                     if (input[8] <= 16.5) {
//                         var0[0] = 0.12165635839123554; var0[1] = 0.8783436416087644;
//                     } else {
//                         var0[0] = 0.2281333156612257; var0[1] = 0.7718666843387743;
//                     }
//                 }
//             }
//         }
//     }

//     output[0] = var0[0];
//     output[1] = var0[1];
// }