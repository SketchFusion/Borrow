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
    const char* filename = "d:/Borrow/pyramid_denoise/caida18.dat";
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

    CMSketch sk_scalar(w, arr);
    CMSketch sk_simd(w, arr);
    long long big_adding_calls_scalar = 0;

    for (auto const& pkt : packets) {
        sk_scalar.borrow_insert(pkt.c_str(), 1);
        sk_simd.borrow_insert_simd(pkt.c_str(), 1);
    }

    // find a mismatching flow with real_val 9304-ish
    for (auto const& [flow, real_val] : ground_truth) {
        int qa = sk_scalar.borrow_query(flow.c_str());
        int qb = sk_simd.borrow_query(flow.c_str());
        if (qa != qb) {
            cout << "Flow real=" << real_val << " scalar=" << qa << " simd=" << qb << endl;
        }
    }
    cout << "borrow_count scalar=" << sk_scalar.get_borrow_count() << " simd=" << sk_simd.get_borrow_count() << endl;
    cout << "high_only_count scalar=" << sk_scalar.get_high_only_count() << " simd=" << sk_simd.get_high_only_count() << endl;
    return 0;
}
