#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include "exp.h"

using namespace std;

int main() {
    // 实验参数
    int number = 1000000; // 插入包数，可以根据数据集大小调整
    double mem = 1000.0;  // 1000 KB
    int arr = 4;          // 哈希函数个数，默认取 4
    double heavy_threshold = 400.0;
    vector<double> theta_list = {2.0, 4.0, 6.0, 8.0, 10.0};
    vector<int> sketches = {8, 10, 11}; // BORROWCM, PCMSKETCH, SEADCM
    vector<string> sketch_names = {"BORROW", "Pyramid", "SEAD"};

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

            double ret_error, ret_aae, ret_ele_error, ret_ele_aae, ret_recall, ret_precision, ret_F1_Score;
            long double sigma, aae_sig, ele_error_sig, ele_aae_sig;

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
