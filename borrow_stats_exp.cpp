#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <iomanip>
#include "exp.h"

using namespace std;

void run_borrow_stats(int number, double mem, int arr, ostream& out) {
    // 使用 BORROWCM (ID=1) 进行测试
    int sketch_id = 1; 
    
    int w = mem * 1024 * 8.0 / COUNTER_SIZE / arr;
    CMSketch* s = new CMSketch(w, arr);

    const char* filename = "d:\\Borrow\\pyramid_denoise\\caida18.dat";
    FILE *file_stream = fopen(filename, "rb");
    if (!file_stream) {
        cerr << "Failed to open file: " << filename << endl;
        return;
    }

    unordered_set<string> distinct_flows;
    char buf[15];
    int package_num = 0;
    while (fread(buf, 13, 1, file_stream) && package_num < number) {
        string flow_id(buf, 13);
        distinct_flows.insert(flow_id);
        s->borrow_insert(buf, 1);
        package_num++;
    }
    fclose(file_stream);

    long long total_flows = distinct_flows.size();
    long long borrowed_flows_count = s->get_borrow_count();
    long long high_only_flows_count = s->get_high_only_count();

    out << fixed << setprecision(4);
    out << mem << "KB\t\t" 
         << (double)borrowed_flows_count / total_flows * 100 << "%\t\t" 
         << (double)high_only_flows_count / total_flows * 100 << "%" << endl;

    // 同时输出到控制台以便观察
    cout << fixed << setprecision(4);
    cout << mem << "KB\t\t" 
         << (double)borrowed_flows_count / total_flows * 100 << "%\t\t" 
         << (double)high_only_flows_count / total_flows * 100 << "%" << endl;

    delete s;
}

int main() {
    int number = 3000000;
    int arr = 4;
    vector<double> mem_list = {200.0, 400.0, 600.0, 800.0, 1000.0};

    ofstream outfile("borrow_mechanism_stats.txt");
    if (!outfile.is_open()) {
        cerr << "Failed to open output file!" << endl;
        return -1;
    }

    string header = "Memory\t\tBorrow%\t\tHigh-Only%";
    string line = "------------------------------------------";

    cout << header << endl << line << endl;
    outfile << header << endl << line << endl;

    for (double mem : mem_list) {
        run_borrow_stats(number, mem, arr, outfile);
    }

    outfile.close();
    cout << "\nResults saved to borrow_mechanism_stats.txt" << endl;

    return 0;
}
