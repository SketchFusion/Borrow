#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include "exp.h"

using namespace std;

int main() {
    // 实验参数
    int number = 3000000;
    double mem = 200.0;
    int arr = 4;
    double heavy_threshold = 200.0;
    vector<double> theta_list = {3.0, 5.0, 7.0, 9.0};
    // 8=BORROW无去噪, 10=Pyramid去噪, 11=SEAD去噪, 13=CodingSketch去噪, 14=Tailored去噪
    vector<int> sketches = {8, 10, 11, 14, 15};
    vector<string> sketch_names = {"BORROW", "Pyramid", "SEAD", "Tailored", "SSVS"};

    ofstream outfile("theta_experiment_results.txt");
    if (!outfile.is_open()) {
        cerr << "Failed to open output file!" << endl;
        return -1;
    }

    outfile << "Theta\tAlgorithm\tPrecision\tRecall\tF1-Score\tHeavy_ARE" << endl;
    cout << "Starting theta experiment..." << endl;

    for (double theta : theta_list) {
        for (size_t i = 0; i < sketches.size(); ++i) {
            int s_id = sketches[i];
            string s_name = sketch_names[i];

            double ret_error = 0, ret_aae = 0, ret_ele_error = 0, ret_ele_aae = 0;
            double ret_recall = 0, ret_precision = 0, ret_F1_Score = 0;
            long double sigma = 0, aae_sig = 0, ele_error_sig = 0, ele_aae_sig = 0;

            cout << "\n>>> Running Experiment: Theta=" << theta << ", Algorithm=" << s_name << " (ID=" << s_id << ")" << endl;

            CAIDA_experiment(number, mem, arr, ret_error, sigma, s_id, 
                ret_aae, aae_sig, ret_ele_error, ele_error_sig, 
                ret_ele_aae, ele_aae_sig, ret_recall, ret_precision, ret_F1_Score, 
                theta, heavy_threshold);

            outfile << theta << "\t" << s_name << "\t" 
                    << ret_precision << "\t" << ret_recall << "\t" 
                    << ret_F1_Score << "\t" << ret_ele_error << endl;
            
            cout << "Finished Theta=" << theta << ", Algorithm=" << s_name << endl;
        }
    }

    outfile.close();
    cout << "\nExperiment complete. Results saved to theta_experiment_results.txt" << endl;

    return 0;
}
