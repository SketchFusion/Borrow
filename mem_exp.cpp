#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include "exp.h"

using namespace std;

int main() {
    int number = 3000000;
    int arr = 4;
    double heavy_threshold = 200.0;
    double theta = 1.0;

    // 内存梯度
    vector<double> mem_list = {200.0, 400.0, 600.0, 800.0, 1000.0};

    // 14=Tailored去噪, 16=Tailored无去噪, 15=SSVS去噪, 17=SSVS无去噪
    vector<int>    sketches     = {14, 16, 15, 17};
    vector<string> sketch_names = {"Tailored_denoise", "Tailored_nodenoise", "SSVS_denoise", "SSVS_nodenoise"};

    ofstream outfile("mem_experiment_results_theta1.txt");
    if (!outfile.is_open()) {
        cerr << "Failed to open output file!" << endl;
        return -1;
    }

    outfile << "Memory(KB)\tAlgorithm\tPrecision\tRecall\tF1-Score\tHeavy_ARE" << endl;
    cout << "Starting memory experiment..." << endl;

    for (double mem : mem_list) {
        for (size_t i = 0; i < sketches.size(); ++i) {
            int s_id = sketches[i];
            string s_name = sketch_names[i];

            double ret_error = 0, ret_aae = 0, ret_ele_error = 0, ret_ele_aae = 0;
            double ret_recall = 0, ret_precision = 0, ret_F1_Score = 0;
            long double sigma = 0, aae_sig = 0, ele_error_sig = 0, ele_aae_sig = 0;

            cout << "\n>>> Memory=" << mem << "KB, Algorithm=" << s_name << " (ID=" << s_id << ")" << endl;

            CAIDA_experiment(number, mem, arr, ret_error, sigma, s_id,
                ret_aae, aae_sig, ret_ele_error, ele_error_sig,
                ret_ele_aae, ele_aae_sig, ret_recall, ret_precision, ret_F1_Score,
                theta, heavy_threshold);

            outfile << mem << "\t" << s_name << "\t"
                    << ret_precision << "\t" << ret_recall << "\t"
                    << ret_F1_Score << "\t" << ret_ele_error << endl;

            cout << "Done: Memory=" << mem << "KB, " << s_name
                 << "  ARE=" << ret_ele_error << endl;
        }
    }

    outfile.close();
    cout << "\nExperiment complete. Results saved to mem_experiment_results_theta1.txt" << endl;
    return 0;
}
