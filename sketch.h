#pragma once
#include <string>

//base class to make experimet function and main function simple and clear

class class_sketches {
public:
	virtual void Insert(const char * str, int c) {}
	virtual int Query(const char *str) = 0;
	virtual void borrow_insert(const char *str, int c) {}
	virtual void borrow_insert_simd(const char *str, int c) { borrow_insert(str, c); }
	virtual int borrow_query(const char *str) = 0;
	virtual int borrow_query_with_noise(const char *str, double theta = 5.0) = 0;
	virtual void int_Buckets(){}
	virtual void borrow_Buckets(){}
	virtual void check(const char* str) {}
	virtual void Insert1(const char * str){}
	virtual int Query1(const char *str) = 0;
	virtual int Query_denoise(const char *str, double theta = 5.0) = 0;
	virtual void Delete(const char *str){}
	virtual int sead_query(const char* str) = 0;
	virtual	void sead_insert(const char *str, int c){}
	virtual int sead_query_denoise(const char* str, double theta = 5.0) = 0;
	virtual long long get_borrow_count() { return 0; }
	virtual long long get_high_only_count() { return 0; }
	virtual long long get_total_insert_count() { return 0; }
	virtual long long get_depth_count(int depth) { return 0; }
	virtual void reset_stats() {}
	virtual void stats_borrow_flags(const std::string& filename) {}
};
