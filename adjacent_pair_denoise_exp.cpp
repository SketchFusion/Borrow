// 专门只测哈希位置相邻的大流对的去噪对比实验
#include <iostream>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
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
#include <set>

using namespace std;

char insert[3000000 + 3000000 / 5][15];
BOBHash* bobhash[4];  // d=4

bool comp(pair<string, int> &a1, pair<string, int> &a2) {
    return a1.second < a2.second;
}

// 找出哈希位置相邻的大流对
void find_adjacent_heavy_pairs(
    const vector<pair<string, int>>& heavy_flows, 
    int w, 
    vector<pair<pair<string, int>, pair<string, int>>>& adjacent_pairs) {
    
    unordered_map<int, vector<pair<string, int>>> pos_map;
    
    for (const auto& flow_pair : heavy_flows) {
        for (int i = 0; i < 4; i++) {
            int pos = bobhash[i]->run(flow_pair.first.c_str(), 13) % w;
            pos_map[pos].push_back(flow_pair);
        }
    }
    
    set<pair<string, string>> visited_pairs;
    
    for (const auto& [pos, flows] : pos_map) {
        if (flows.size() >= 2) {
            for (int i = 0; i < flows.size(); i++) {
                for (int j = i + 1; j < flows.size(); j++) {
                    string a = flows[i].first;
                    string b = flows[j].first;
                    if (a > b) swap(a, b);
                    if (visited_pairs.find({a, b}) == visited_pairs.end()) {
                        visited_pairs.insert({a, b});
                        adjacent_pairs.push_back({flows[i], flows[j]});
                    }
                }
            }
        }
    }
}

int main() {
    double theta = 5.0;
    int arr = 4;
    int number = 3000000;
    vector<double> mem_list = {200.0, 400.0, 600.0, 800.0, 1000.0};
    
    for (int i = 0; i < arr; i++) {
        bobhash[i] = new BOBHash(i + 1000);
    }

    cout << "================================================" << endl;
    cout << "Adjacent Heavy Pair Denoise Experiment" << endl;
    cout << "Only measure flows that hash to SAME adjacent position!" << endl;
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

    vector<pair<string, int>> flows_num_vec(unmp.begin(), unmp.end());
    sort(flows_num_vec.begin(), flows_num_vec.end(), comp);

    int total_flows = flows_num_vec.size();
    int micro_threshold = 0.99 * total_flows;

    // exp1.h 定义的大流
    vector<pair<string, int>> heavy_flows;
    for (int i = micro_threshold; i < total_flows; i++) {
        if (flows_num_vec[i].second <= 4096) {
            heavy_flows.push_back(flows_num_vec[i]);
        }
    }
    cout << "Heavy flows (top 1%, freq <=4096): " << heavy_flows.size() << endl;

    ofstream outfile("adjacent_pair_denoise_results.txt");
    outfile << "Memory(KB)\t\tAdjacentPairs\t\tOrigARE\t\t\tDenoiseARE\t\tImprovement(%)" << endl;
    outfile << "------------------------------------------------------------------------------------------" << endl;
    
    cout << endl << "Memory(KB)\tAdjacentPairs\tOrigARE\t\tDenoiseARE\tImprovement(%)" << endl;
    cout << "--------------------------------------------------------------------------------" << endl;

    for (double mem : mem_list) {
        int w = mem * 1024 * 8 / COUNTER_SIZE / arr;
        
        // 找相邻的大流对
        vector<pair<pair<string, int>, pair<string, int>>> adjacent_pairs;
        find_adjacent_heavy_pairs(heavy_flows, w, adjacent_pairs);
        
        // 测试原始和去噪
        CMSketch* s_orig = new CMSketch(w, arr);
        CMSketch* s_denoise = new CMSketch(w, arr);
        
        for (int i = 0; i < package_num; i++) {
            s_orig->borrow_insert(insert[i], 1);
            s_denoise->borrow_insert(insert[i], 1);
        }
        
        double orig_are = 0, denoise_are = 0;
        
        for (auto& pair : adjacent_pairs) {
            // 测第一个流
            string flow1 = pair.first.first;
            int true1 = pair.first.second;
            orig_are += abs(s_orig->borrow_query(flow1.c_str()) - true1) / (double)true1;
            denoise_are += abs(s_denoise->borrow_query_with_noise(flow1.c_str(), theta) - true1) / (double)true1;
            
            // 测第二个流
            string flow2 = pair.second.first;
            int true2 = pair.second.second;
            orig_are += abs(s_orig->borrow_query(flow2.c_str()) - true2) / (double)true2;
            denoise_are += abs(s_denoise->borrow_query_with_noise(flow2.c_str(), theta) - true2) / (double)true2;
        }
        
        int total_measured = 2 * adjacent_pairs.size();
        orig_are /= total_measured;
        denoise_are /= total_measured;
        
        double improvement = (orig_are - denoise_are) / orig_are * 100;
        
        cout << fixed << setprecision(6)
             << (int)mem << "KB\t\t" 
             << adjacent_pairs.size() << "\t\t"
             << orig_are << "\t" 
             << denoise_are << "\t" 
             << improvement << "%" << endl;
        
        outfile << fixed << setprecision(6)
                << (int)mem << "\t\t"
                << adjacent_pairs.size() << "\t\t"
                << orig_are << "\t\t"
                << denoise_are << "\t\t"
                << improvement << endl;
        
        delete s_orig;
        delete s_denoise;
    }

    outfile.close();
    cout << endl << "Results saved to adjacent_pair_denoise_results.txt" << endl;
    return 0;
}
