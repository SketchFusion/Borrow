#include <fstream>
#include <iostream>
#include <vector>
#include <string>
#include <unordered_map>
#include "cmsketch.h"
#include "params.h"
using namespace std;
int main() {
    int number = 200000;
    double mem = 200.0;
    int arr = 4;
    int w = (int)(mem * 1024 * 8 / COUNTER_SIZE / arr);
    const char* filename = "d:\Borrow\pyramid_denoise\caida18.dat";
    FILE *file_stream = fopen(filename, "rb");
    vector<string> packets;
    unordered_map<string, int> ground_truth;
    char buf[15];
    int package_num = 0;
    while (fread(buf, 13, 1, file_stream) && package_num < number) {
        string s(buf, 13);
        packets.push_back(s);
        ground_truth[s]++;
        package_num++;
    }
    fclose(file_stream);
    CMSketch sk_a(w, arr);
    CMSketch sk_b(w, arr);
    for (auto const& pkt : packets) {
        sk_a.borrow_insert(pkt.c_str(), 1);
        sk_b.borrow_insert(pkt.c_str(), 1);
    }
    long long mismatches = 0;
    for (auto const& [flow, real_val] : ground_truth) {
        int qa = sk_a.borrow_query(flow.c_str());
        int qb = sk_b.borrow_query(flow.c_str());
        if (qa != qb) {
            mismatches++;
            if (mismatches <= 10) cout << "MISMATCH real=" << real_val << " a=" << qa << " b=" << qb << endl;
        }
    }
    cout << "scalar-vs-scalar mismatches=" << mismatches << endl;
    return 0;
}
