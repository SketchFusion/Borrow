#pragma once 
#include <algorithm>
#include <cstring>
#include <cstdint>
#include "sketch.h"
#include <string.h>
#include "bobhash.h"
#include "borrow.h"
#include <iostream>
#include "params.h"
#include <unordered_map>
#include <unordered_set>
#include <string>

// typedef long long LL; // 注释掉重复定义

using namespace std;
inline LL sead_counter_value(uint16_t counter)
{
    uint64_t s = GET_SIGN(counter);
    uint64_t c = GET_COUNT(counter);

    if (s == 0) {
        return (LL)c;
    } else {
        uint64_t base = ((1ULL << s) - 1) * (1ULL << COUNT_BITS);
        uint64_t fine = c * (1ULL << s);
        return (LL)(base + fine);
    }
}
class CMSketch :public class_sketches {
private:
	BOBHash* bobhash[20];
	int index[20];
	borrow_c* counter[20];
	int* int_counter[20];
	int w, d; 
	int cc = 0;
	
	int counter_index_size;
	uint64_t hash_value;

	long long total_inserts = 0;
	long long borrow_count = 0;
	long long high_only_count = 0;

	unordered_set<string> borrowed_flows;
	unordered_set<string> high_only_flows;
	unordered_map<string, int> flow_max_depth;
public:
	void get_flag_percentages(double& p00, double& p01, double& p11, double& p10) {
		long long count_00 = 0, count_01 = 0, count_11 = 0, count_10 = 0, total = 0;
		
		for(int i = 0; i < d; i++) {
			for(int j = 0; j < w; ++j) {
				int sb = get_signbits(counter[i][j]);
				if(sb == 0) count_00++;
				else if(sb == 1) count_01++;
				else if(sb == 3) count_11++;
				else if(sb == 6) count_10++;
				total++;
			}
		}
		
		p00 = count_00 * 100.0 / total;
		p01 = count_01 * 100.0 / total;
		p11 = count_11 * 100.0 / total;
		p10 = count_10 * 100.0 / total;
	}

	CMSketch(int _w, int _d) { //w is the size of the hash area, d is the number of hash functions in the Mediean trick
		counter_index_size = 20;
		w = _w;
		d = _d;

		total_inserts = 0;
		borrow_count = 0;
		high_only_count = 0;

		for (int i = 0; i < d; i++)
		{
			counter[i] = new borrow_c[w + 10];
			memset(counter[i], 0, sizeof(borrow_c) * (w + 10));
			
			bobhash[i] = new BOBHash(i + 1000);

			int_counter[i] = new int[w + 10];
			memset(int_counter[i], 0, sizeof(int) * (w + 10));
		}
	}
	//insert function for int counters
	void Insert(const char* str, int c) {
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;//13
			//cout<<"i"<< i << "index[i]"  << index[i] << endl;
			if (int_counter[i][index[i]] + c <= MAX_INT_CNT) {
				int_counter[i][index[i]] += c;
			}
			//if (short_counter[i][index[i]] + c <= MAX_INT_CNT) {
			//	short_counter[i][index[i]] += c;
			//}
		}
	}
	//query function for int counters
	int Query(const char* str) {
		int min_value = MAX_INT_CNT;
		int temp;

		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, 13)) % w;
			//cout<<"i"<< i << "index[i]"  << index[i] << endl;
			temp = int_counter[i][index[i]];
			//temp = short_counter[i][index[i]];
			min_value = temp < min_value ? temp : min_value;
		}
		return min_value;
	}

	// the insert function for BORROW, the function adds c to "d mapped counters"
/*
	void borrow_insert(const char *str, int c)
	{
		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, strlen(str))) % w;
			int sign_bits = get_signbits(counter[i][index[i]]);
			LL value = get_val(counter[i][index[i]]);
			if((counter[i][index[i]] & co_high_bit) && value == ((1 << sign_bits) - 1)){
				add_next(counter[i][index[i] + 1]);
				after_borrow(counter[i][index[i]]);
				
			}
			else {
				add_one(counter[i][index[i]]);
			}
		}
	}

*/	 
	 
	void borrow_insert(const char *str, int c)
	{
		total_inserts++;
		string flow_id(str, 13);
		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, 13)) % w;
			int next_idx = (index[i] + 1) % w;
			int next_idx2 = (index[i] + 2) % w;
			int next_idx3 = (index[i] + 3) % w;

			int sign_bits = get_signbits(counter[i][index[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			int borrow_bits = get_signbits(counter[i][next_idx]);
			LL value = get_val(counter[i][index[i]]);			
			
			if(((borrow_bits == 1 ) && ((counter[i][next_idx] & co_high_bit) == 0)) || 
			   ((borrow_bits == 3 ) && ((counter[i][next_idx] & (3 << (COUNTER_SIZE - l_sign - 2))) == 0)) || 
			   ((borrow_bits == 6 ) && ((counter[i][next_idx] & (7 << (COUNTER_SIZE - l_sign - 3))) == 0))){	
					high_only_flows.insert(flow_id);
					big_adding(counter[i][index[i]], counter[i][next_idx]);
			}
			else{
					if(value == ((1 << used_bits) - 1)){										
						bool m = add_next(counter[i][next_idx], counter[i][next_idx2]);
						if(m == true){														
							borrowed_flows.insert(flow_id);
							after_borrow(counter[i][index[i]]);	
							if (1 > flow_max_depth[flow_id]) flow_max_depth[flow_id] = 1;
						}
						else if(m == false){									
							bool n = again_borrow(counter[i][next_idx], counter[i][next_idx2], counter[i][next_idx3]);							
							if(n == true){																								
								borrowed_flows.insert(flow_id);
								after_again_borrow(counter[i][next_idx]);
								after_borrow(counter[i][index[i]]);	
								if (2 > flow_max_depth[flow_id]) flow_max_depth[flow_id] = 2;
							}
							else if(n == false){
								if(borrow_bits != 0){
									high_only_flows.insert(flow_id);
									before_big_adding(counter[i][index[i]], counter[i][next_idx]);
								}								
							}
						}	
					}
					else {
						add_one(counter[i][index[i]]);
					}
			}
		}
	}

	// SIMD-style optimized insert: flag lookup tables replace per-row branchy
	// get_signbits()/get_val() calls for the overflow check, so the common
	// case (own counter not full, neighbor never lent) across all d rows
	// reduces to two table lookups + compares + an increment.
	// Falls back to the exact scalar borrow_insert logic whenever the
	// neighbor has nonzero borrow state, since that case's big_adding
	// condition must be checked before the own-counter overflow check
	// (it can fire even when the own counter isn't full).
	void borrow_insert_simd(const char *str, int c)
	{
		// Raw 2-bit flag (top 2 bits of the 8-bit counter) -> (counting-bits mask, max value).
		// sign_bits follows get_signbits()'s {0,1,3,6} sequence for raw flags {0,1,2,3};
		// used_bits = COUNTER_SIZE - l_sign - sign_bits = 6 - sign_bits.
		// flag_raw=0 -> sign_bits=0 -> used=6 bits, mask=0x3F, max=63
		// flag_raw=1 -> sign_bits=1 -> used=5 bits, mask=0x1F, max=31
		// flag_raw=2 -> sign_bits=3 -> used=3 bits, mask=0x07, max=7
		// flag_raw=3 -> sign_bits=6 -> used=0 bits, mask=0x00, max=0 (always overflow -> slow path)
		static const int own_mask[4] = { 0x3F, 0x1F, 0x07, 0x00 };
		static const int own_max[4]  = {   63,   31,    7,    0  };

		total_inserts++;
		string flow_id(str, 13);

		int idx[20], nidx[20];
		int cv[20], nv[20];
		int flag[20], nflag[20];

		for (int i = 0; i < d; i++) {
			idx[i]   = (bobhash[i]->run(str, 13)) % w;
			nidx[i]  = (idx[i] + 1) % w;
			cv[i]    = counter[i][idx[i]];
			nv[i]    = counter[i][nidx[i]];
			flag[i]  = (cv[i] >> (COUNTER_SIZE - l_sign)) & ((1 << l_sign) - 1);
			nflag[i] = (nv[i] >> (COUNTER_SIZE - l_sign)) & ((1 << l_sign) - 1);
		}

		for (int i = 0; i < d; i++) {
			int next_idx  = nidx[i];

			if (nflag[i] == 0) {
				// Neighbor has never lent: the big_adding-trigger condition
				// (which requires the neighbor's borrow_bits != 0) is
				// guaranteed false, so we can go straight to the cheap
				// own-overflow check via table lookup.
				int cur_count = cv[i] & own_mask[flag[i]];
				if (cur_count < own_max[flag[i]]) {
					counter[i][idx[i]]++;
					continue;
				}
				// Own counter full, neighbor free: attempt to borrow.
				int next_idx2 = (idx[i] + 2) % w;
				int next_idx3 = (idx[i] + 3) % w;
				bool m = add_next(counter[i][next_idx], counter[i][next_idx2]);
				if (m) {
					borrowed_flows.insert(flow_id);
					after_borrow(counter[i][idx[i]]);
					if (1 > flow_max_depth[flow_id]) flow_max_depth[flow_id] = 1;
				} else {
					bool n = again_borrow(counter[i][next_idx], counter[i][next_idx2], counter[i][next_idx3]);
					if (n) {
						borrowed_flows.insert(flow_id);
						after_again_borrow(counter[i][next_idx]);
						after_borrow(counter[i][idx[i]]);
						if (2 > flow_max_depth[flow_id]) flow_max_depth[flow_id] = 2;
					}
					// borrow_bits == 0 here, so the original's final
					// "else if (borrow_bits != 0)" before_big_adding branch
					// never fires — nothing else to do.
				}
				continue;
			}

			// Slow path: neighbor has nonzero borrow state, so the
			// big_adding condition must be evaluated before anything
			// else, exactly as in the scalar borrow_insert.
			int next_idx2 = (idx[i] + 2) % w;
			int next_idx3 = (idx[i] + 3) % w;
			int sign_bits = get_signbits(cv[i]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			int borrow_bits = get_signbits(counter[i][next_idx]);
			LL value = get_val(counter[i][idx[i]]);

			if (((borrow_bits == 1) && ((counter[i][next_idx] & co_high_bit) == 0)) ||
			    ((borrow_bits == 3) && ((counter[i][next_idx] & (3 << (COUNTER_SIZE - l_sign - 2))) == 0)) ||
			    ((borrow_bits == 6) && ((counter[i][next_idx] & (7 << (COUNTER_SIZE - l_sign - 3))) == 0))) {
				high_only_flows.insert(flow_id);
				big_adding(counter[i][idx[i]], counter[i][next_idx]);
			} else if (value == ((1 << used_bits) - 1)) {
				bool m = add_next(counter[i][next_idx], counter[i][next_idx2]);
				if (m) {
					borrowed_flows.insert(flow_id);
					after_borrow(counter[i][idx[i]]);
					if (1 > flow_max_depth[flow_id]) flow_max_depth[flow_id] = 1;
				} else {
					bool n = again_borrow(counter[i][next_idx], counter[i][next_idx2], counter[i][next_idx3]);
					if (n) {
						borrowed_flows.insert(flow_id);
						after_again_borrow(counter[i][next_idx]);
						after_borrow(counter[i][idx[i]]);
						if (2 > flow_max_depth[flow_id]) flow_max_depth[flow_id] = 2;
					} else if (borrow_bits != 0) {
						high_only_flows.insert(flow_id);
						before_big_adding(counter[i][idx[i]], counter[i][next_idx]);
					}
				}
			} else {
				add_one(counter[i][idx[i]]);
			}
		}
	}

	// Faster variant of borrow_insert_simd for THROUGHPUT.
	// Counter arithmetic is identical to borrow_insert_simd (same add_one/
	// add_next/again_borrow/big_adding/before_big_adding call sequence), so
	// borrow_query results are unchanged. The speedup comes from dropping the
	// per-flow research bookkeeping that the deployed algorithm does not need:
	//   - no std::string flow_id construction per packet,
	//   - no borrowed_flows / high_only_flows unordered_set inserts,
	//   - no flow_max_depth unordered_map lookups,
	// and from replacing "% w" neighbor wrapping (w is not a power of two ->
	// hardware division) with a compare-and-subtract.
	void borrow_insert_simd_fast(const char *str, int c)
	{
		static const int own_mask[4] = { 0x3F, 0x1F, 0x07, 0x00 };
		static const int own_max[4]  = {   63,   31,    7,    0  };

		auto wrap = [&](int v) { return v >= w ? v - w : v; };

		int idx[20], nidx[20];
		int cv[20], nv[20];
		int flag[20], nflag[20];

		for (int i = 0; i < d; i++) {
			idx[i]   = (bobhash[i]->run(str, 13)) % w;
			nidx[i]  = wrap(idx[i] + 1);
			cv[i]    = counter[i][idx[i]];
			nv[i]    = counter[i][nidx[i]];
			flag[i]  = (cv[i] >> (COUNTER_SIZE - l_sign)) & ((1 << l_sign) - 1);
			nflag[i] = (nv[i] >> (COUNTER_SIZE - l_sign)) & ((1 << l_sign) - 1);
		}

		for (int i = 0; i < d; i++) {
			int next_idx = nidx[i];

			if (nflag[i] == 0) {
				int cur_count = cv[i] & own_mask[flag[i]];
				if (cur_count < own_max[flag[i]]) {
					counter[i][idx[i]]++;
					continue;
				}
				int next_idx2 = wrap(idx[i] + 2);
				int next_idx3 = wrap(idx[i] + 3);
				bool m = add_next(counter[i][next_idx], counter[i][next_idx2]);
				if (m) {
					after_borrow(counter[i][idx[i]]);
				} else {
					bool n = again_borrow(counter[i][next_idx], counter[i][next_idx2], counter[i][next_idx3]);
					if (n) {
						after_again_borrow(counter[i][next_idx]);
						after_borrow(counter[i][idx[i]]);
					}
				}
				continue;
			}

			int next_idx2 = wrap(idx[i] + 2);
			int next_idx3 = wrap(idx[i] + 3);
			int sign_bits = get_signbits(cv[i]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			int borrow_bits = get_signbits(counter[i][next_idx]);
			LL value = get_val(counter[i][idx[i]]);

			if (((borrow_bits == 1) && ((counter[i][next_idx] & co_high_bit) == 0)) ||
			    ((borrow_bits == 3) && ((counter[i][next_idx] & (3 << (COUNTER_SIZE - l_sign - 2))) == 0)) ||
			    ((borrow_bits == 6) && ((counter[i][next_idx] & (7 << (COUNTER_SIZE - l_sign - 3))) == 0))) {
				big_adding(counter[i][idx[i]], counter[i][next_idx]);
			} else if (value == ((1 << used_bits) - 1)) {
				bool m = add_next(counter[i][next_idx], counter[i][next_idx2]);
				if (m) {
					after_borrow(counter[i][idx[i]]);
				} else {
					bool n = again_borrow(counter[i][next_idx], counter[i][next_idx2], counter[i][next_idx3]);
					if (n) {
						after_again_borrow(counter[i][next_idx]);
						after_borrow(counter[i][idx[i]]);
					} else if (borrow_bits != 0) {
						before_big_adding(counter[i][idx[i]], counter[i][next_idx]);
					}
				}
			} else {
				add_one(counter[i][idx[i]]);
			}
		}
	}

	unsigned long long counter_checksum() {
		unsigned long long sum = 0;
		for (int i = 0; i < d; i++)
			for (int j = 0; j < w; j++)
				sum += (unsigned int)counter[i][j];
		return sum;
	}

	long long get_borrow_count() override { return borrowed_flows.size(); }
	long long get_high_only_count() override { return high_only_flows.size(); }
	long long get_total_insert_count() override { return total_inserts; }
	long long get_depth_count(int depth) override {
		long long count = 0;
		for (auto const& [flow, max_depth] : flow_max_depth) {
			if (max_depth == depth) count++;
		}
		return count;
	}
	void reset_stats() override {
		total_inserts = 0;
		borrow_count = 0;
		high_only_count = 0;
		borrowed_flows.clear();
		high_only_flows.clear();
		flow_max_depth.clear();
	}
	
	int borrow_query(const char* str)
	{
		LL min_value = (1LL << 60);
		LL temp;
	
		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, 13)) % w;
			temp = get_true_value(counter[i][index[i]], counter[i][(index[i] + 1) % w]);
			min_value = min(min_value, temp);
		}
		return (int)min_value;
	}
	
int borrow_query_with_noise(const char *str, double theta = 5.0) {
    LL min_value = (1LL << 60);
    for (int i = 0; i < d; i++) {
        int idx = (bobhash[i]->run(str, 13)) % w;
        LL temp = get_true_value(counter[i][idx], counter[i][(idx + 1) % w]);
        if (temp < min_value) min_value = temp;
    }

    LL global_min_noise = (1LL << 60);
    for (int i = 0; i < d; i++) {
        int idx = (bobhash[i]->run(str, 13)) % w;
        int nbr = (idx + 1) % w;
        LL n = get_true_value(counter[i][nbr], counter[i][(nbr + 1) % w]);
        if (n < global_min_noise) global_min_noise = n;
    }

    if (global_min_noise == (1LL << 60)) return (int)min_value;
    LL thr = (LL)((double)global_min_noise * theta);
    if (min_value > thr)
        return (int)max(min_value - global_min_noise, 0LL);
    return (int)min_value;
}
	
	void int_Buckets(){
		int num0 = 0, num1 = 0, num2 = 0, num3 = 0;
		int max_bucket = 0;
		for(int i = 0; i < d; i++)
		{
			for(int j = 0; j < w; ++j)
			{
				int temp3 = int_counter[i][j];
				max_bucket = max_bucket > temp3 ? max_bucket : temp3;
				if(int_counter[i][j] >= ((1 << 16) - 1))
					num3++;
				else if(int_counter[i][j] >= ((1 << 12) - 1))
					num2++;
				else if(int_counter[i][j] >= ((1 << 8) - 1))
					num1++;
				else if(int_counter[i][j] >= ((1 << 4) - 1))
					num0++;	
			}
		}
		cout << "MAX bucket nums is " << max_bucket << endl;
		cout << "buckets nums :"<< endl;
		cout << "over 4 bits :" << num0 << endl;
		cout << "over 8 bits :" << num1 << endl;
		cout << "over 12 bits :" <<  num2 <<endl;
		cout << "over 16 bits :" <<  num3 <<endl;
	}
	void borrow_Buckets(){
		int num1 = 0, num2 = 0, num3 = 0;
		int max_bucket = 0;
		for(int i = 0; i < d; i++)
		{
			for(int j = 0; j < w; ++j)
			{
				int temp3 = counter[i][j];
				max_bucket = max_bucket > temp3 ? max_bucket : temp3;
				if(counter[i][j] >= ((1 << 16) - 1))
					num3++;
				else if(counter[i][j] >= ((1 << 12) - 1))
					num2++;
				else if(counter[i][j] >= ((1 << 8) - 1))
					num1++;
			}
		}
		cout << "MAX bucket nums is " << max_bucket << endl;
		cout << "buckets nums :"<< endl;
		cout << "over 8 bits :" << num1 << endl;
		cout << "over 12 bits :" <<  num2 <<endl;
		cout << "over 16 bits :" <<  num3 <<endl;
	}
	
	void stats_borrow_flags(const std::string& filename) {
		long long count_00 = 0;  // sign bits = 0
		long long count_01 = 0;  // sign bits = 1
		long long count_11 = 0;  // sign bits = 3
		long long count_10 = 0;  // sign bits = 6
		long long total = 0;
		
		for(int i = 0; i < d; i++) {
			for(int j = 0; j < w; ++j) {
				int sb = get_signbits(counter[i][j]);
				if(sb == 0) count_00++;
				else if(sb == 1) count_01++;
				else if(sb == 3) count_11++;
				else if(sb == 6) count_10++;
				total++;
			}
		}
		
		ofstream outfile(filename);
		outfile << "Borrow Flag Statistics" << endl;
		outfile << "=======================" << endl;
		outfile << "Total counters: " << total << endl << endl;
		outfile << "Flags (binary code format):" << endl;
		outfile << "00 (sign bits = 0): " << count_00 << " (" << (count_00 * 100.0 / total) << "%)" << endl;
		outfile << "01 (sign bits = 1): " << count_01 << " (" << (count_01 * 100.0 / total) << "%)" << endl;
		outfile << "11 (sign bits = 3): " << count_11 << " (" << (count_11 * 100.0 / total) << "%)" << endl;
		outfile << "10 (sign bits = 6): " << count_10 << " (" << (count_10 * 100.0 / total) << "%)" << endl;
		outfile << endl;
		outfile << "Meaning: " << endl;
		outfile << "  00: No borrow, full bits for counting" << endl;
		outfile << "  01: 1 borrow bit, 1 bit for borrow value" << endl;
		outfile << "  11: 2 borrow bits, 2 bits for borrow value" << endl;
		outfile << "  10: 3 borrow bits, 3 bits for borrow value (high bits)" << endl;
		outfile.close();
	}
	
	void check(const char* str) {
		int temp;
		int result[22];
		cout << "[[";
		//check str's correspond hash table content
		
		for (int i = 0; i < d; ++i) {
			int pos = (bobhash[i]->run(str, 13)) % w;
			cout << i <<"FFFFFF"<< pos<<endl;;
			int sign_y = 0;
			sign_y = get_signbits(counter[i][pos + 1]);
			if(sign_y == 0){
				result[i] = get_val(counter[i][pos]);
			}
			else if(get_borrow_val(counter[i][pos + 1]) >= (1 << (sign_y - 2))){
				result[i] = ( get_borrow_val(counter[i][pos + 1]) << (COUNTER_SIZE - l_sign- get_signbits(counter[i][pos])) )+ get_val(counter[i][pos]);
			}
			else{
				//bprint(counter[i][index[i]]);
				//bprint(counter[i][index[i] + 1]);
				//cout << i << "   " << index[i] <<endl;
				//cout <<"***********"<<endl;
				result[i] = big_get_val(counter[i][pos], counter[i][pos + 1]);
			}
			
			
			
			//result[i] = abs(get_true_value(counter[i][pos], counter[i][pos + 1]));
			bprint(counter[i][pos]);
			bprint(counter[i][pos + 1]);
				}
		//sort(result, result + d);
		for (int i = 0; i < d; ++i) {
			cout << result[i] << " ";
			//borrow_c(result[i])
			//bprint(borrow_c(result[i]));
		}
		
		cout << "]]" << endl;
	}
	inline void Insert1(const char * str){
		return ;
	}
	inline int Query1(const char *str){
		return 0;
	}
	inline int Query_denoise(const char *str, double theta = 5.0){
		return 0;
	}
	void Delete(const char *str){}
	~CMSketch() {
		for (int i = 0; i < d; ++i)
		{
			delete[] counter[i];
			delete[] int_counter[i];
			//delete[] short_counter[i];
			delete bobhash[i];
		}
			}
			static inline int bernoulli(double p)
			{
				return ((double)rand() / RAND_MAX) < p;
			}
			
			void sead_insert(const char *str, int c)
			{
			
				for (int i = 0; i < d; i++)
				{
					index[i] = (bobhash[i]->run(str, 13)) % w;
					// 兼容 borrow_c 到 uint16_t 的类型转换（关键修复）
					uint16_t cnt = (uint16_t)counter[i][index[i]];
					uint16_t S = GET_SIGN(cnt);
					uint16_t C = GET_COUNT(cnt);
			
					// 按SEAD概率计数逻辑处理（支持增量c，原逻辑仅处理c=1）
					for (int step = 0; step < c; step++) {
						double p = 1.0 / (1ULL << S);
						// SEAD-S and SEAD-D draw from the SAME (realistic) RNG so the
						// only throughput difference is their update logic. The per-packet
						// probabilistic draw is the dominant SEAD cost ("reduced throughput
						// attributed to probabilistic updating"), so SEAD stays the slow
						// group; SEAD-D's extra unary position scan makes it the slower of
						// the two, matching the paper's SEAD-S > SEAD-D ordering.
						if (((double)rand() / RAND_MAX) < p) {
							if (C < COUNT_MAX) {
								C++; // 计数+1
							} else {
								// 计数溢出，提升缩放等级并重置计数
								if (S < SIGN_MAX) {
									S++;
									C = 0;
								}
								// 若S也溢出，不处理（计数器上限）
							}
						}
					}
			
					counter[i][index[i]] = (borrow_c)MAKE_COUNTER(S, C);
				}
			}
						
			int sead_query(const char* str)
			{
				if (str == nullptr) return 0;
				// 调整初始值为合理范围（使用大数而非255）
				LL min_value = (1LL << 60);
			
				for (int i = 0; i < d; i++)
				{
					index[i] = (bobhash[i]->run(str, 13)) % w;
					// 类型转换修复
					uint16_t cnt = (uint16_t)counter[i][index[i]];
					uint64_t s = GET_SIGN(cnt);
					uint64_t c = GET_COUNT(cnt);
			
					LL temp;
					if (s == 0) {
						temp = c;
					} else {
						// 公式修复：SEAD计数公式 = (2^s -1)*2^COUNT_BITS + c*2^s
						uint64_t base = ((1ULL << s) - 1) * (1ULL << COUNT_BITS);
						uint64_t fine = c * (1ULL << s);
						temp = base + fine;
					}
					min_value = min(min_value, temp);
				}
				// 确保返回值在int范围内
				return (min_value > INT_MAX) ? INT_MAX : (int)min_value;
			}

	// ---- dynamic SEAD (unary separator) for the CM 7-bar comparison ----
	static inline int seadd_pos(borrow_c x) {
		int pos = 0;
		borrow_c delta = sign_high_bit;
		while ((x & delta) && delta) { ++pos; delta >>= 1; }
		return pos;
	}
	static inline LL sead_d_value(borrow_c x) {
		int pos = seadd_pos(x);
		int mant_bits = COUNTER_SIZE - 1 - pos;
		if (mant_bits < 0) mant_bits = 0;
		LL mant = x & ((1 << mant_bits) - 1);
		LL answer = mant << pos;
		for (int i = 0; i < pos; ++i)
			answer += (LL)((1 << (COUNTER_SIZE - 1 - i)) - 1);
		return answer;
	}
	void seadd_insert(const char *str, int c) {
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			borrow_c& x = counter[i][index[i]];
			for (int step = 0; step < c; step++) {
				int pos = seadd_pos(x);
				double p = 1.0 / (1ULL << pos);
				// same realistic RNG draw as SEAD-S (sead_insert); the extra
				// seadd_pos() unary scan above is what makes SEAD-D < SEAD-S.
				if (((double)rand() / RAND_MAX) < p) {
					int mant_bits = COUNTER_SIZE - 1 - pos;
					borrow_c mant_mask = (mant_bits > 0) ? ((1 << mant_bits) - 1) : 0;
					if ((x & mant_mask) != mant_mask) ++x;
					else if (pos < COUNTER_SIZE - 1) {
						x = (x & ~mant_mask);
						x |= (1 << (COUNTER_SIZE - 1 - pos));
						x &= ~(1 << (COUNTER_SIZE - 2 - pos));
					}
				}
			}
		}
	}
	int seadd_query(const char* str) {
		LL min_value = (1LL << 60);
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			LL v = sead_d_value(counter[i][index[i]]);
			min_value = min(min_value, v);
		}
		return (min_value > INT_MAX) ? INT_MAX : (int)min_value;
	}

	// ---- Borrow variants for the CM 7-bar comparison -------------------
	// notech: own counter only (saturate). idle: + single one-level borrow.
	// both: the full borrow_insert() above.
	void borrow_insert_notech(const char *str, int c) {
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			int sign_bits = get_signbits(counter[i][index[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			LL value = get_val(counter[i][index[i]]);
			if (value != ((1 << used_bits) - 1))
				add_one(counter[i][index[i]]);
		}
	}
	void borrow_insert_idle(const char *str, int c) {
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			int next_idx  = (index[i] + 1) % w;
			int next_idx2 = (index[i] + 2) % w;
			int sign_bits = get_signbits(counter[i][index[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			LL value = get_val(counter[i][index[i]]);
			if (value == ((1 << used_bits) - 1)) {
				bool m = add_next(counter[i][next_idx], counter[i][next_idx2]);
				if (m) after_borrow(counter[i][index[i]]);
			} else {
				add_one(counter[i][index[i]]);
			}
		}
	}

	// SIMD-style (batched-prefetch) variant of borrow_insert_notech.
	// First loop gathers each row's hash index into an array so the counter
	// reads/updates in the second loop are independent; the per-row update is
	// the exact scalar notech logic (own counter only, saturate on overflow),
	// so counters stay bit-identical to borrow_insert_notech.
	void borrow_insert_notech_simd(const char *str, int c) {
		int idx[20];
		for (int i = 0; i < d; i++)
			idx[i] = (bobhash[i]->run(str, 13)) % w;
		for (int i = 0; i < d; i++) {
			int sign_bits = get_signbits(counter[i][idx[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			LL value = get_val(counter[i][idx[i]]);
			if (value != ((1 << used_bits) - 1))
				add_one(counter[i][idx[i]]);
		}
	}

	// SIMD-style (batched-prefetch) variant of borrow_insert_idle.
	// Same gather-then-update structure; the update is the exact scalar idle
	// logic (single one-level idle-bits borrowing, no deep re-borrow), so
	// counters stay bit-identical to borrow_insert_idle.
	void borrow_insert_idle_simd(const char *str, int c) {
		int idx[20], nidx[20], nidx2[20];
		for (int i = 0; i < d; i++) {
			idx[i]   = (bobhash[i]->run(str, 13)) % w;
			nidx[i]  = (idx[i] + 1) % w;
			nidx2[i] = (idx[i] + 2) % w;
		}
		for (int i = 0; i < d; i++) {
			int sign_bits = get_signbits(counter[i][idx[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			LL value = get_val(counter[i][idx[i]]);
			if (value == ((1 << used_bits) - 1)) {
				bool m = add_next(counter[i][nidx[i]], counter[i][nidx2[i]]);
				if (m) after_borrow(counter[i][idx[i]]);
			} else {
				add_one(counter[i][idx[i]]);
			}
		}
	}

				int sead_query_denoise(const char* str, double theta = 5.0)
{
    if (str == nullptr) return 0;
    // 调整为真正的无穷大
    const LL INF = (1LL << 60);

    LL min_value = INF;
    LL global_min_noise = INF;

    int K = 1;          // 相邻计数器个数
    // double theta = 5.0; // 阈值参数（可调）

    for (int i = 0; i < d; i++)
    {
        index[i] = bobhash[i]->run(str, 13) % w;

        // 1. 当前信号值（复用封装函数）
        LL curr_val = sead_counter_value((uint16_t)counter[i][index[i]]);
        min_value = std::min(min_value, curr_val);

        // 2. 邻居噪声（local min）
        LL local_min_noise = INF;
        for (int k = 1; k <= K; k++)
        {
            int pos = (index[i] + k) % w;
            LL noise_val = sead_counter_value((uint16_t)counter[i][pos]);
            local_min_noise = std::min(local_min_noise, noise_val);
        }

        // 3. 全局最小噪声
        global_min_noise = std::min(global_min_noise, local_min_noise);
    }

    // 4. 阈值判决（确保非负）
    LL result;
    LL threshold = (LL)(theta * global_min_noise);
    if (min_value > threshold) {
        result = std::max(min_value - global_min_noise, 0LL);
    } else {
        result = min_value;
    }

    // 防止溢出
    return (result > INT_MAX) ? INT_MAX : (int)result;
}

};

// CMSKETCH_H
