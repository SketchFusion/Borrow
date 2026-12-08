#include <iostream>
#include <fstream>
#include <string>
#include <unordered_map>

using namespace std;

char insert[30000000 + 30000000 / 5][15];

int main()
{
    const char* filename = "d:\\Borrow\\Denoising_plugin\\data\\CAIDA19.dat";
    ifstream file_read(filename, ios::in);
    if (!file_read.is_open()) {
        cerr << "Failed to open file" << endl;
        return 1;
    }

    int number = 3000000;
    int package_num = 0;
    int total_size = 0;
    unordered_map<string, int> unmp;

    cout << "Reading..." << endl;
    while (file_read >> insert[package_num] && total_size < number)
    {
        unmp[(string)insert[package_num++]] += 1;
        ++total_size;
    }

    cout << "Read " << total_size << " packets" << endl;
    cout << "Distinct flows: " << unmp.size() << endl;

    return 0;
}
