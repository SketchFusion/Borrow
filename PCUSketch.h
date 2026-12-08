#ifndef _PCUSKETCH_H
#define _PCUSKETCH_H

#include <algorithm>
#include <cstring>
#include <string.h>
#include "params.h"
#include "bobhash.h"
#include <iostream>
#include <math.h>


using namespace std;

typedef unsigned long long int pcu_uint64;

// Pyramid Sketch on top of a CU (Conservative Update) first level.
// Standalone class (not class_sketches) so the throughput harness can call it
// through a concrete type with no virtual-dispatch overhead.
class PCUSketch
{
private:
	int d;
	pcu_uint64 *counter[60];

	int word_index_size, counter_index_size;
	int word_num, counter_num;
	//word_num is the number of words in the first level.

	BOBHash * bobhash[MAX_HASH_NUM];


public:
	PCUSketch(int _word_num, int _d, int word_size);
	void Insert(const char * str);
	int Query(const char *str);

	//carry from the lower layer to the higher layer, maybe we will allocate the new memory;
	void carry(int index);
	int get_value(int index);

	~PCUSketch();
};

//Just for the consistency of the interface;
//For PCUSketch.h, the word_size must be 64;
inline PCUSketch::PCUSketch(int _word_num, int _d, int word_size)
{
	d = _d;
	word_num = _word_num;
	//for calculating the four hash value constrained in one certain word;
	word_index_size = 18;

	counter_index_size = (int)(log(word_size) / log(2)) - 2;//4-8->16-256 counters in one word;
	counter_num = (_word_num << counter_index_size);


	for(int i = 0; i < 15; i++)
	{
		int sz = (word_num >> i) > 0 ? (word_num >> i) : 1;
		counter[i] = new pcu_uint64[sz];
		memset(counter[i], 0, sizeof(pcu_uint64) * sz);
	}

	for(int i = 0; i < d; i++)
		bobhash[i] = new BOBHash(i + 1000);

}

inline void PCUSketch::Insert(const char *str)
{
	int min_value = 1 << 30;

	int value[MAX_HASH_NUM];
	int index[MAX_HASH_NUM];
	int counter_offset[MAX_HASH_NUM];

	pcu_uint64 hash_value = (bobhash[0]->run(str, KEY_LEN));
	int my_word_index = (hash_value & ((1 << word_index_size) - 1)) % word_num;
	hash_value >>= word_index_size;


	for(int i = 0; i < d; i++)
	{
		counter_offset[i] = (hash_value & 0xFFF) % (1 << counter_index_size);
		index[i] = ((my_word_index << counter_index_size) + counter_offset[i]) % counter_num;
		hash_value >>= counter_index_size;

		value[i] = (counter[0][my_word_index] >> (counter_offset[i] << 2)) & 0xF;
		min_value = value[i] < min_value ? value[i] : min_value;
	}

	if(min_value != 15)
	{
		for(int i = 0; i < d; i++)
		{
			value[i] = (counter[0][my_word_index] >> (counter_offset[i] << 2)) & 0xF;
			counter[0][my_word_index] += value[i] == min_value ? ((pcu_uint64)0x1 << (counter_offset[i] << 2)) : 0;

		}
		return;
	}


	for(int i = 0; i < d; i++)
	{
		value[i] = (counter[0][my_word_index] >> (counter_offset[i] << 2)) & 0xF;

		if(value[i] == 0)
			continue;

		counter[0][my_word_index] &= (~((pcu_uint64)0xF << (counter_offset[i] << 2)));
		carry(index[i]);
	}
	return;
}

inline int PCUSketch::Query(const char *str)
{
	int min_value = 1 << 30;

	int value[MAX_HASH_NUM];
	int index[MAX_HASH_NUM];
	int counter_offset[MAX_HASH_NUM];

	pcu_uint64 hash_value = (bobhash[0]->run(str, KEY_LEN));
	int my_word_index = (hash_value & ((1 << word_index_size) - 1)) % word_num;
	hash_value >>= word_index_size;

	for(int i = 0; i < d; i++)
	{
		counter_offset[i] = (hash_value & 0xFFF) % (1 << counter_index_size);
		index[i] = ((my_word_index << counter_index_size) + counter_offset[i]) % counter_num;
		hash_value >>= counter_index_size;

		value[i] = (counter[0][my_word_index] >> (counter_offset[i] << 2)) & 0xF;
		value[i] += get_value(index[i]);
		min_value = value[i] < min_value ? value[i] : min_value;
	}
	return min_value;

}

inline void PCUSketch::carry(int index)
{
	int left_or_right;

	int value;
	int word_index = (index >> 4);
	int offset = index & 0xF;

	for(int i = 1; i < 15; i++)
	{

		left_or_right = word_index & 1;
		word_index >>= 1;

		counter[i][word_index] |= ((pcu_uint64)0x1 << (2 + left_or_right + (offset << 2)));
		value = (counter[i][word_index] >> (offset << 2)) & 0xF;

		if((value & 3) != 3)
		{
			counter[i][word_index] += ((pcu_uint64)0x1 << (offset << 2));
			return;
		}
		counter[i][word_index] &= (~((pcu_uint64)0x3 << (offset << 2)));
	}
}

inline int PCUSketch::get_value(int index)
{
	int left_or_right;
	int anti_left_or_right;


	int value;
	int word_index = (index >> 4);
	int offset = index & 0xF;


	int high_value = 0;

	for(int i = 1; i < 15; i++)
	{

		left_or_right = word_index & 1;
		anti_left_or_right = (left_or_right ^ 1);

		word_index >>= 1;

		value = (counter[i][word_index] >> (offset << 2)) & 0xF;

		if(((value >> (2 + left_or_right)) & 1) == 0)
			return high_value;

		high_value += ((value & 3) - ((value >> (2 + anti_left_or_right)) & 1)) * (1 << (2 + 2 * i));
	}
	return high_value;
}

inline PCUSketch::~PCUSketch()
{
	for(int i = 0; i < 15; i++)
		delete[] counter[i];
	for(int i = 0; i < d; i++)
		delete bobhash[i];
}
#endif //_PCUSKETCH_H
