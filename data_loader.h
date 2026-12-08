
#ifndef DATA_LOADER_H
#define DATA_LOADER_H

#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>
#include <stdio.h>
#include <string.h>

inline void load_data(const std::string& filename, int loop_num, int number_per_loop, std::vector<std::unordered_map<std::string, int>>& data) {
    FILE *file_stream = fopen(filename.c_str(), "rb");
    if (!file_stream) {
        std::cerr << "Failed to open the file: " << filename << std::endl;
        return;
    }

    std::cout << "Trying to open file: " << filename << std::endl;

    char buffer[15];
    data.resize(loop_num);

    for (int m = 0; m < loop_num; ++m) {
        int package_num = 0;
        while (fread(buffer, 13, 1, file_stream) && package_num < number_per_loop) {
            data[m][std::string(buffer, 13)]++;
            package_num++;
        }
    }

    fclose(file_stream);
}

#endif // DATA_LOADER_H
