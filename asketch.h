#pragma once 
#include <algorithm>
#include <cstring>
#include "sketch.h"
#include <string.h>
#include "bobhash.h"
#include "borrow.h"
#include <iostream>
#include "params.h"

using namespace std;

class ASketch:public class_sketches
{
private:
	int w, d;
	int *new_count;
	int *old_count;
	char **items;
	borrow_c* counter[20];
	int* int_counter[20];
	int MYindex[20];
	long long MAX_CNT;
	
	BOBHash *bobhash[20];

public:

	ASketch(int _w, int _d)
	{

		w = _w;
		d = _d;
		for(int i = 0; i < d; i++)	
		{
			int_counter[i] = new int[w];
			memset(int_counter[i], 0, sizeof(int) * w);
			counter[i] = new borrow_c[w];
			memset(counter[i], 0, sizeof(borrow_c) * w);
		}

		MAX_CNT = (1 << (2*COUNTER_SIZE)) - 1;

		for(int i = 0; i < d; i++)
		{
			bobhash[i] = new BOBHash(i + 1000);
		}

		items = new char *[FILTER_SIZE];
		for(int i = 0; i < FILTER_SIZE; i++)
		{
			items[i] = new char[100];
			items[i][0] = '\0';
		}

		new_count = new int[FILTER_SIZE];
		old_count = new int[FILTER_SIZE];
		memset(new_count, 0, sizeof(int) * FILTER_SIZE);
		memset(old_count, 0, sizeof(int) * FILTER_SIZE);
	}
	int find_element_in_filter(const char *str)
	{
		for(int i = 0; i < FILTER_SIZE; i++)
		{
			if(strcmp(str, items[i]) == 0)
				return i;
		}
		return -1;
	}
	//can finish in finding element in filter
	int find_empty_in_filter()
	{
		for(int i = 0; i < FILTER_SIZE; i++)
		{
			if(strlen(items[i]) == 0)
				return i;
		}
		return -1;
	}
	void Insert(const char * str, int c)
	{	
		int index = find_element_in_filter(str);
		int index_empty = find_empty_in_filter();
		int estimate_value, min_index, min_value, hash_value, temp;
		if(index != -1)
		{
			new_count[index] += 1;
			return;
		}
		else if(index_empty != -1)
		{
			strcpy(items[index_empty], str);
			new_count[index_empty] = 1;
			old_count[index_empty] = 0;
		}
		else
		{
			estimate_value = (1 << 30);
			for(int i = 0; i < d; i++)
			{
				hash_value = (bobhash[i]->run(str, 13)) % w;
				if(int_counter[i][hash_value] != MAX_CNT)
				{
					int_counter[i][hash_value] ++;
					estimate_value = estimate_value < int_counter[i][hash_value] ? estimate_value : int_counter[i][hash_value];
				}
			}
			min_index = 0;
			min_value = (1 << 30);
			for(int i = 0; i < FILTER_SIZE; i++)
			{
				if(strlen(items[i]) != 0 && min_value > new_count[i])
				{
					min_value = new_count[i];
					min_index = i;
				}
			}
			if(estimate_value > min_value)
			{
				temp = new_count[min_index] - old_count[min_index];
				if(temp > 0)
				{
					for(int i = 0; i < d; i++)
					{
						hash_value = (bobhash[i]->run(items[min_index], 13)) % w;
						if(int_counter[i][hash_value] != MAX_CNT)
						{
							int_counter[i][hash_value] += temp;
						}
					}
				}
				strcpy(items[min_index], str);
				new_count[min_index] = estimate_value;
				old_count[min_index] = estimate_value;
			}
		}
	}
	int Query(const char *str)
	{
		int index = find_element_in_filter(str);
		if(index != -1)
		{
			return new_count[index];
		}

		int hash_value, temp;
		int estimate_value = (1 << 30);
		for(int i = 0; i < d; i++)
		{
			MYindex[i] = (bobhash[i]->run(str, 13)) % w;
			temp = int_counter[i][MYindex[i]];
			estimate_value = (estimate_value < temp ? estimate_value : temp);
		}
		return estimate_value;
	}
	
	void borrow_insert(const char *str, int c){
		int index = find_element_in_filter(str);
		int index_empty = find_empty_in_filter();
		int estimate_value, min_index, min_value, hash_value, temp;
		if(index != -1)
		{
			new_count[index] += 1;
			return;
		}
		else if(index_empty != -1)
		{
			strcpy(items[index_empty], str);
			new_count[index_empty] = 1;
			old_count[index_empty] = 0;
		}
		else
		{
			estimate_value = (1 << 30);
			for(int i = 0; i < d; i++)
			{
				hash_value = (bobhash[i]->run(str, 13)) % w;
				if(counter[i][hash_value] != MAX_CNT)
				{
					int sign_bits = get_signbits(counter[i][hash_value]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			int borrow_bits = get_signbits(counter[i][hash_value + 1]);
			LL value = get_val(counter[i][hash_value]);			
			if((borrow_bits != 0 ) && ((counter[i][hash_value+1] & (3 << (COUNTER_SIZE - l_sign - 2))) == 0)){
				big_adding(counter[i][hash_value],counter[i][hash_value+1]);				
			}
			else{
					if(value == ((1 << used_bits) - 1)){										
						bool m = add_next(counter[i][hash_value + 1], counter[i][hash_value + 2]);
						if(m == true){//borrow once														
							after_borrow(counter[i][hash_value]);																						
						}
						else if(m == false){//again borrow									
							bool n = again_borrow(counter[i][hash_value+2], counter[i][hash_value+1], counter[i][hash_value+3]);							
							if(n == true){																								
								after_again_borrow(counter[i][hash_value+1]);
								after_borrow(counter[i][hash_value]);								
							}
							else if(n == false){
								if(borrow_bits != 0){
									before_big_adding(counter[i][hash_value], counter[i][hash_value+1]);
								}								
							}
						}	
					}
					else {
						add_one(counter[i][hash_value]);
					}
				}
					estimate_value = estimate_value < counter[i][hash_value] ? estimate_value : counter[i][hash_value];
				}
			}
			min_index = 0;
			min_value = (1 << 30);
			for(int i = 0; i < FILTER_SIZE; i++)
			{
				if(strlen(items[i]) != 0 && min_value > new_count[i])
				{
					min_value = new_count[i];
					min_index = i;
				}
			}
			if(estimate_value > min_value)
			{
				temp = new_count[min_index] - old_count[min_index];
				if(temp > 0)
				{
					for(int i = 0; i < d; i++)
					{
						hash_value = (bobhash[i]->run(items[min_index], 13)) % w;
						if(counter[i][hash_value] != MAX_CNT)
						{
							for(int a=0;a< temp ;a++){
							if(counter[i][hash_value] != MAX_CNT)
				{
					int sign_bits = get_signbits(counter[i][hash_value]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			int borrow_bits = get_signbits(counter[i][hash_value + 1]);
			LL value = get_val(counter[i][hash_value]);			
			if((borrow_bits != 0 ) && ((counter[i][hash_value+1] & (3 << (COUNTER_SIZE - l_sign - 2))) == 0)){
				big_adding(counter[i][hash_value],counter[i][hash_value+1]);				
			}
			else{
					if(value == ((1 << used_bits) - 1)){										
						bool m = add_next(counter[i][hash_value + 1], counter[i][hash_value + 2]);
						if(m == true){//borrow once														
							after_borrow(counter[i][hash_value]);																						
						}
						else if(m == false){//again borrow									
							bool n = again_borrow(counter[i][hash_value+2], counter[i][hash_value+1], counter[i][hash_value+3]);							
							if(n == true){																								
								after_again_borrow(counter[i][hash_value+1]);
								after_borrow(counter[i][hash_value]);								
							}
							else if(n == false){
								if(borrow_bits != 0){
									before_big_adding(counter[i][hash_value], counter[i][hash_value+1]);
								}								
							}
						}	
					}
					else {
						add_one(counter[i][hash_value]);
					}
				}
				
				}
							
							
							}
							
												
						}
					}
				}
				strcpy(items[min_index], str);
				new_count[min_index] = estimate_value;
				old_count[min_index] = estimate_value;
			}
		}
		
	
	}
	
	
	int borrow_query(const char* str)
	{
		int index = find_element_in_filter(str);
		if(index != -1)
		{
			return new_count[index];
		}

		int hash_value, temp;
		int estimate_value = (1 << 30);
		for(int i = 0; i < d; i++)
		{
			MYindex[i] = (bobhash[i]->run(str, 13)) % w;
			int sign_y = 0;
			sign_y = get_signbits(counter[i][MYindex[i] + 1]);
			if(sign_y == 0){
				temp = get_val(counter[i][MYindex[i]]);
			}
			else if(get_borrow_val(counter[i][MYindex[i] + 1]) >= (1 << (sign_y - 2))){
				temp = ( get_borrow_val(counter[i][MYindex[i] + 1]) << (COUNTER_SIZE - l_sign- get_signbits(counter[i][MYindex[i]])) )+ get_val(counter[i][MYindex[i]]);
			}
			else{				
				temp = big_get_val(counter[i][MYindex[i]], counter[i][MYindex[i] + 1]);
			}
			estimate_value = (estimate_value < temp ? estimate_value : temp);
		}
		return estimate_value;
	}
	
	inline int borrow_query_with_noise(const char *str, double theta){
		return 0;
	}
	inline void Insert1(const char * str){
		return ;
	}
	inline int Query1(const char *str){
		return 0;
	}
	inline int Query_denoise(const char *str, double theta){
		return 0;
	}

	inline void Delete(const char *str){}

	inline int sead_query(const char* str){
		return 0;
	}
	inline void sead_insert(const char *str, int c){}
	inline int sead_query_denoise(const char* str, double theta){
		return 0;
	}
};

