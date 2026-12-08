#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <unordered_map>
#include "cmsketch.h"
#include "params.h"

using namespace std;

int main() {
    int number = 200000; // smaller sample is enough to verify correctness
    double mem = 200.0;
    int arr = 4;
    int w = (int)(mem * 1024 * 8 / COUNTER_SIZE / arr);

    const char* filename = "d:\\Borrow\\pyramid_denoise\\caida18.dat";
    FILE *file_stream = fopen(filename, "rb");
    if (!file_stream) { cerr << "cannot open data file" << endl; return -1; }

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
    cout << "Loaded " << packets.size() << " packets, " << ground_truth.size() << " flows." << endl;

    CMSketch sk_scalar(w, arr);
    CMSketch sk_simd(w, arr);

    for (auto const& pkt : packets) {
        sk_scalar.borrow_insert(pkt.c_str(), 1);
        sk_simd.borrow_insert_simd(pkt.c_str(), 1);
    }

    long long mismatches = 0;
    long long checked = 0;
    for (auto const& [flow, real_val] : ground_truth) {
        int q_scalar = sk_scalar.borrow_query(flow.c_str());
        int q_simd = sk_simd.borrow_query(flow.c_str());
        checked++;
        if (q_scalar != q_simd) {
            mismatches++;
            if (mismatches <= 10) {
                cout << "MISMATCH flow real=" << real_val
                     << " scalar=" << q_scalar << " simd=" << q_simd << endl;
            }
        }
    }

    cout << "Checked " << checked << " flows, mismatches=" << mismatches << endl;
    cout << (mismatches == 0 ? "PASS: identical results" : "FAIL: results differ") << endl;
    return mismatches == 0 ? 0 : 1;
}