#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <chrono>
#include <iomanip>
#include "exp.h"

using namespace std;

struct ThroughputResult {
    double theta;
    string algorithm;
    double throughput;
};

void run_throughput_theta_exp(int number, double mem, int arr, double theta, int sketch_id, string alg_name, ostream& out_file) {
    // 每次实验重置
    double ret_error, ret_aae, ret_ele_error, ret_ele_aae, ret_recall, ret_precision, ret_F1_Score;
    long double sigma, aae_sig, ele_error_sig, ele_aae_sig;

    // 我们直接在 CAIDA_experiment 中已经有了测量吞吐量的逻辑并会 printf
    // 为了更精确地捕获并输出到文件，我们这里手动控制实验逻辑
    
    // 模拟 CAIDA_experiment 的初始化
    class_sketches *s[20];
    int word_size = 64;
    int w = mem * 1024 * 8.0 / COUNTER_SIZE / arr;
    int w_p = mem * 1024 * 8.0 / (word_size * 2);

    for (int i = 0; i < LOOP_NUM; ++i) {
        if (sketch_id == 8) s[i] = new CMSketch(w, arr);
        else if (sketch_id == 10) s[i] = new PCMSketch(w_p, LOW_HASH_NUM, word_size);
        else if (sketch_id == 11) s[i] = new CMSketch(mem * 1024 / 4 / arr, arr);
    }

    // 读取数据
    const char* filename = "d:\\Borrow\\pyramid_denoise\\caida18.dat";
    FILE *file_stream = fopen(filename, "rb");
    unordered_map<string, int> unmp;
    vector<string> packets;
    char buf[15];
    int package_num = 0;
    while(fread(buf, 13, 1, file_stream) && package_num < number) {
        string s_str(buf, 13);
        unmp[s_str]++;
        packets.push_back(s_str);
        package_num++;
    }
    fclose(file_stream);

    // 插入数据
    for (int m = 0; m < LOOP_NUM; ++m) {
        for (int i = 0; i < package_num; ++i) {
            if (sketch_id == 8) s[m]->borrow_insert(packets[i].c_str(), 1);
            else if (sketch_id == 10) s[m]->Insert1(packets[i].c_str());
            else if (sketch_id == 11) s[m]->sead_insert(packets[i].c_str(), 1);
        }
    }

    // 测量查询吞吐量（去噪查询）
    double total_query_time = 0;
    long long total_queries = 0;

    for (int m = 0; m < LOOP_NUM; ++m) {
        auto start = chrono::system_clock::now();
        for (auto const& [flow, count] : unmp) {
            if (sketch_id == 8) s[m]->borrow_query_with_noise(flow.c_str(), theta);
            else if (sketch_id == 10) s[m]->Query_denoise(flow.c_str(), theta);
            else if (sketch_id == 11) s[m]->sead_query_denoise(flow.c_str(), theta);
        }
        auto end = chrono::system_clock::now();
        auto duration = chrono::duration_cast<chrono::microseconds>(end - start);
        total_query_time += double(duration.count()) * chrono::microseconds::period::num / chrono::microseconds::period::den;
        total_queries += unmp.size();
    }

    double throughput = (total_queries) / (total_query_time * 1000000.0);

    out_file << fixed << setprecision(1) << theta << "\t" 
             << setw(15) << left << alg_name << "\t" 
             << fixed << setprecision(4) << throughput << " Mpps" << endl;
    
    cout << "Finished: Theta=" << theta << ", Alg=" << alg_name << ", Throughput=" << throughput << " Mpps" << endl;

    for (int i = 0; i < LOOP_NUM; ++i) delete s[i];
}

int main() {
    int number = 3000000;
    double mem = 200.0;
    int arr = 4;
    vector<double> theta_list = {3.0, 5.0, 7.0, 9.0};
    
    ofstream outfile("theta_throughput_results.txt");
    outfile << "Theta\tAlgorithm\tQuery_Throughput" << endl;
    outfile << "------------------------------------------------" << endl;

    cout << "Starting Theta Throughput Experiment..." << endl;

    for (double theta : theta_list) {
        run_throughput_theta_exp(number, mem, arr, theta, 8, "BORROW", outfile);
        run_throughput_theta_exp(number, mem, arr, theta, 10, "Pyramid", outfile);
        run_throughput_theta_exp(number, mem, arr, theta, 11, "SEAD", outfile);
        outfile << "------------------------------------------------" << endl;
    }

    outfile.close();
    cout << "Experiment complete. Results saved to theta_throughput_results.txt" << endl;

    return 0;
}
