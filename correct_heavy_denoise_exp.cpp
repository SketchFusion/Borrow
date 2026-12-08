// 完全基于 exp1.h 的定义来写的实验
#include <iostream>
#include <fstream>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <cmath>
#include "params.h"
#include "sketch.h"
#include "cmsketch.h"
#include "bobhash.h"
#include "borrow.h"
#include <chrono>
#include <iomanip>

using namespace std;

char insert[3000000 + 3000000 / 5][15];

bool comp(pair<string, int> &a1, pair<string, int> &a2) {
    return a1.second < a2.second;
}

int main() {
    double theta = 5.0;
    int arr = 4;
    int number = 3000000;
    vector<double> mem_list = {200.0, 400.0, 600.0, 800.0, 1000.0};

    cout << "================================================" << endl;
    cout << "Adjacent Heavy Flow Denoise (Based on exp1.h)" << endl;
    cout << "Theta=" << theta << ", 3 million packets" << endl;
    cout << "================================================" << endl;

    unordered_map<string, int> unmp;
    const char* filename_data = "d:\\Borrow\\pyramid_denoise\\caida18.dat";
    FILE *file_stream = fopen(filename_data, "rb");
    if (!file_stream) { 
        cerr << "ERROR: Could not open data file: " << filename_data << endl; 
        return 1; 
    }

    int package_num = 0;
    while (fread(insert[package_num], 13, 1, file_stream) && package_num < number) {
        string s(insert[package_num++], 13);
        unmp[s]++;
    }
    fclose(file_stream);

    cout << "Data loaded: " << package_num << " packets, " << unmp.size() << " distinct flows" << endl;

    // 按照频率升序排序（和 exp1.h 一样）
    vector<pair<string, int>> flows_num_vec(unmp.begin(), unmp.end());
    sort(flows_num_vec.begin(), flows_num_vec.end(), comp);

    int total_flows = flows_num_vec.size();
    int micro_threshold = 0.99 * total_flows;

    // 筛选 exp1.h 定义的大流：后1%且频率 <=4096
    vector<pair<string, int>> heavy_flows;
    for (int i = micro_threshold; i < total_flows; i++) {
        if (flows_num_vec[i].second <= 4096) {
            heavy_flows.push_back(flows_num_vec[i]);
        }
    }

    cout << "Heavy flows (top 1%, freq <=4096): " << heavy_flows.size() << " flows" << endl;

    // 输出结果文件
    ofstream outfile("correct_heavy_denoise_results.txt");
    outfile << "Memory(KB)\t\tOrig ARE\t\tDenoise ARE\t\tImprovement(%)" << endl;
    outfile << "-----------------------------------------------------------------------" << endl;

    cout << endl << "Memory(KB)\tOrig ARE\tDenoise ARE\tImprovement(%)" << endl;
    cout << "-----------------------------------------------------------------------" << endl;

    // 每个内存测试
    for (double mem : mem_list) {
        // === 原始 ===
        CMSketch* s_orig = new CMSketch(mem * 1024 * 8 / COUNTER_SIZE / arr, arr);
        for (int i = 0; i < package_num; i++) {
            s_orig->borrow_insert(insert[i], 1);
        }
        double orig_ele_error = 0;
        for (auto &flow_pair : heavy_flows) {
            int true_val = flow_pair.second;
            int est_val = s_orig->borrow_query(flow_pair.first.c_str());
            orig_ele_error += abs((double)est_val - true_val) / true_val;
        }
        orig_ele_error /= heavy_flows.size();
        delete s_orig;

        // === 去噪 ===
        CMSketch* s_denoise = new CMSketch(mem * 1024 * 8 / COUNTER_SIZE / arr, arr);
        for (int i = 0; i < package_num; i++) {
            s_denoise->borrow_insert(insert[i], 1);
        }
        double denoise_ele_error = 0;
        for (auto &flow_pair : heavy_flows) {
            int true_val = flow_pair.second;
            int est_val = s_denoise->borrow_query_with_noise(flow_pair.first.c_str(), theta);
            denoise_ele_error += abs((double)est_val - true_val) / true_val;
        }
        denoise_ele_error /= heavy_flows.size();
        delete s_denoise;

        double improvement = (orig_ele_error - denoise_ele_error) / orig_ele_error * 100;

        // 输出
        cout << fixed << setprecision(6)
             << (int)mem << "KB\t\t"
             << orig_ele_error << "\t"
             << denoise_ele_error << "\t"
             << improvement << "%" << endl;

        outfile << fixed << setprecision(6)
                << (int)mem << "\t\t"
                << orig_ele_error << "\t\t"
                << denoise_ele_error << "\t\t"
                << improvement << endl;
    }

    outfile.close();
    cout << endl << "Results saved to correct_heavy_denoise_results.txt" << endl;
    return 0;
}
