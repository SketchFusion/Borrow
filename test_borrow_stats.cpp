// Test program to verify borrow flags statistics
#include <iostream>
#include <fstream>
#include "params.h"
#include "sketch.h"
#include "cmsketch.h"

using namespace std;

int main() {
    cout << "Testing Borrow Flags Statistics" << endl;
    cout << "==============================" << endl;

    // Create a CMSketch instance with borrow (sketch 8 type)
    int mem_kb = 200;
    int arr = 4;
    int w = mem_kb * 1024 / 4 / arr;  // like CAIDA_experiment does

    cout << "Creating CMSketch with w = " << w << ", d = " << arr << endl;
    CMSketch sketch(w, arr);

    // Generate some test data and insert
    cout << "Generating and inserting test data..." << endl;
    for (int i = 0; i < 100000; i++) {
        string str = to_string(i % 1000);
        sketch.borrow_insert(str.c_str(), 1);
    }

    // Now collect and save statistics
    cout << "Collecting borrow flags statistics..." << endl;
    sketch.stats_borrow_flags("test_borrow_flags.txt");
    cout << "Statistics saved to test_borrow_flags.txt" << endl;

    // Also show borrow count statistics
    cout << endl << "Additional statistics:" << endl;
    cout << "Total inserts: " << sketch.get_total_insert_count() << endl;
    cout << "Borrow count: " << sketch.get_borrow_count() << endl;
    cout << "High only count: " << sketch.get_high_only_count() << endl;

    // Show the generated stats file content
    cout << endl << "=== Generated statistics file contents ===" << endl;
    ifstream infile("test_borrow_flags.txt");
    string line;
    while (getline(infile, line)) {
        cout << line << endl;
    }
    infile.close();

    return 0;
}
