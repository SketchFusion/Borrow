#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <iomanip>
#include "cmsketch.h"

using namespace std;

void run_borrow_depth_stats(int number, double mem, int arr, ostream& out) {
    int w = mem * 1024 * 8.0 / COUNTER_SIZE / arr;
    CMSketch* s = new CMSketch(w, arr);

    const char* filename = "d:\\Borrow\\pyramid_denoise\\caida18.dat";
    FILE *file_stream = fopen(filename, "rb");
    if (!file_stream) {
        cerr << "Failed to open file: " << filename << endl;
        delete s;
        return;
    }

    char buf[15];
    int package_num = 0;
    while (fread(buf, 13, 1, file_stream) && package_num < number) {
        s->borrow_insert(buf, 1);
        package_num++;
    }
    fclose(file_stream);

    long long total_borrowed = s->get_borrow_count();
    long long depth1 = s->get_depth_count(1);
    long long depth2 = s->get_depth_count(2);
    long long depth3 = s->get_depth_count(3);

    // 计算占比。分母是所有发生过借位的流
    double p1 = (total_borrowed > 0) ? (double)depth1 / total_borrowed * 100 : 0;
    double p2 = (total_borrowed > 0) ? (double)depth2 / total_borrowed * 100 : 0;
    double p3 = (total_borrowed > 0) ? (double)depth3 / total_borrowed * 100 : 0;

    out << fixed << setprecision(2);
    out << mem << "KB\t" 
        << total_borrowed << "\t\t"
        << p1 << "%\t\t" 
        << p2 << "%\t\t" 
        << p3 << "%" << endl;

    cout << fixed << setprecision(2);
    cout << mem << "KB\t" 
         << total_borrowed << "\t\t"
         << p1 << "%\t\t" 
         << p2 << "%\t\t" 
         << p3 << "%" << endl;

    delete s;
}

int main() {
    int number = 3000000;
    int arr = 4;
    vector<double> mem_list = {200.0, 400.0, 600.0, 800.0, 1000.0};

    ofstream outfile("borrow_depth_stats.txt");
    if (!outfile.is_open()) {
        cerr << "Failed to open output file!" << endl;
        return -1;
    }

    string header = "Memory\tTotalBorrowed\tDepth1%\t\tDepth2%\t\tDepth3%";
    string line = "----------------------------------------------------------------------";

    cout << header << endl << line << endl;
    outfile << header << endl << line << endl;

    for (double mem : mem_list) {
        run_borrow_depth_stats(number, mem, arr, outfile);
    }

    outfile.close();
    cout << "\nResults saved to borrow_depth_stats.txt" << endl;

    return 0;
}
