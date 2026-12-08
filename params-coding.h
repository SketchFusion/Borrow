#include <cmath>
#include <string>
#pragma once

#define CODING_COUNTER_SIZE 32    //counter_size

#define CODING_WORD_SIZE 64

#define CODING_MAX_HASH_NUM 16     //hash_number  = d

#define CODING_FILTER_SIZE 32

#define CODING_KEY_LEN 13

#define CODING_testcycles 10

const char CODING_cov0[8]={(char)0xff^(1<<0),(char)0xff^(1<<1),(char)0xff^(1<<2),(char)0xff^(1<<3),(char)0xff^(1<<4),(char)0xff^(1<<5),(char)0xff^(1<<6),(char)(0xff^(1<<7))};
int CODING_mxtimes = 2;
//memory
const int CODING_mem[6]= {0, 100000, 10000, 10000, 1500, 500};
std::string CODING_sketch_name = "";
