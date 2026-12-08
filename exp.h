#pragma once

#include <iostream>
#include <math.h>
#include "sketch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unordered_map>
#include <fstream>
#include "borrow.h"
#include "cmsketch.h"
#include "cusketch.h"
#include "csketch.h"
#include "asketch.h"
#include "bobhash.h"
#include <limits>
#include <time.h>
#include <chrono>
#include "pcmsketch.h"
#include "BIT_CM_ver2.h"
#include "bitmatcher.h"
#include "Tailored.h"
#include "SSVS.h"
#include <algorithm>
#include <vector>

using namespace std;

char insert[30000000 + 30000000 / 5][15];
#define threshold 0.0001
#define LOOP_NUM 5

bool comp(pair<string, int> &a1, pair<string, int> &a2)
{
	return a1.second < a2.second;
}

void CAIDA_experiment(int number, double mem, int arr, double& ret_error, long double& sigma, int sketch, 
	double& ret_aae, long double& aae_sig, double& ret_ele_error, long double& ele_error_sig, 
	double& ret_ele_aae, long double& ele_aae_sig, double& ret_recall, double& ret_precision, double& ret_F1_Score, double theta = 5.0, double heavy_threshold_val = 0.0)
{
	cout << "Running Sketch ID: " << sketch << " with memory: " << mem << "KB, Theta: " << theta << endl;
	class_sketches *s[20];
	unordered_map<string, int> unmp[20];
	
	double error[25], error_aae[25], ele_error[25], ele_error_aae[25];
    int ele_tp[25], ele_reported_p[25], ele_reported_tp[25];
    double ele_precision[25], ele_recall[25], ele_f1_score[25]; 

	// 1. 初始化算法
	for (int i = 0; i < LOOP_NUM; ++i)
	{
		if (sketch == 8 || sketch == 9) s[i] = new CMSketch(mem * 1024 * 8 / COUNTER_SIZE / arr, arr);
		else if (sketch == 10) s[i] = new PCMSketch(mem * 1024 * 8 / (64 * 2), 4, 64);
		else if (sketch == 11) s[i] = new CMSketch(mem * 1024 / 4 / arr, arr);
		else if (sketch == 12 || sketch == 13) {
			s[i] = new CodingSketch(mem * 1024, arr);
		}
		else if (sketch == 14) {
			s[i] = new Tailored(mem * 1024, arr);
		}
		else if (sketch == 15) {
			s[i] = new SSVS(mem * 1024, arr);
		}
		else if (sketch == 16) {
			s[i] = new Tailored(mem * 1024, arr);
		}
		else if (sketch == 17) {
			s[i] = new SSVS(mem * 1024, arr);
		}
		else {
			s[i] = new CMSketch(mem * 1024 / 4 / arr, arr);
		}
	}

	// 2. 核心实验循环：读取 -> 插入 -> 查询
	double total_time_insert = 0, total_time_query = 0;
	ret_error = 0; ret_aae = 0; ret_ele_error = 0; ret_ele_aae = 0;
	ret_precision = 0; ret_recall = 0; ret_F1_Score = 0;

	const char* filename_data = "d:\\Borrow\\pyramid_denoise\\caida18.dat";
	FILE *file_stream = fopen(filename_data, "rb");
	if (!file_stream) { 
        cerr << "CRITICAL ERROR: Could not open data file: " << filename_data << endl; 
        return; 
    }
    cout << "Successfully opened data file." << endl;
	for (int m = 0; m < LOOP_NUM; ++m)
	{
		fseek(file_stream, 0, SEEK_SET);
		int package_num = 0;
		unmp[m].clear();
		while(fread(insert[package_num], 13, 1, file_stream) && package_num < number)
		{
			unmp[m][string(insert[package_num])]++;  // null-terminated, matching original Exp-1 behavior
			package_num++;
		}
		cout << "Loop " << m << ": Data loaded (" << package_num << " packets)." << endl;

		// 插入
		auto start_insert = chrono::system_clock::now();
		for (int i = 0; i < package_num; ++i)
		{
			if (sketch == 8 || sketch == 9 || sketch == 15) s[m]->borrow_insert(insert[i], 1);
			else if (sketch == 10) s[m]->Insert1(insert[i]);
			else if (sketch == 11) s[m]->sead_insert(insert[i], 1);
			else if (sketch == 13 || sketch == 12 || sketch == 14) s[m]->Insert(insert[i], 1);
			else s[m]->Insert(insert[i], 1);
		}
		auto end_insert = chrono::system_clock::now();
		total_time_insert += chrono::duration<double>(end_insert - start_insert).count();

		// 统计当前轮次
		ele_tp[m] = 0; ele_reported_p[m] = 0; ele_reported_tp[m] = 0;
		error[m] = 0; error_aae[m] = 0; ele_error[m] = 0; ele_error_aae[m] = 0;
		double threshold_val = heavy_threshold_val > 0 ? heavy_threshold_val : (threshold * package_num);

		// 按频率从小到大排序，与 Exp-1 一致：ARE 只统计 top 1% 且 >= threshold 的流
		int flow_num = (int)unmp[m].size();
		vector<pair<string, int>> flows_vec(unmp[m].begin(), unmp[m].end());
		sort(flows_vec.begin(), flows_vec.end(), comp);
		int ele_flow_num = 0;
		int c = 0;

		cerr << "[DBG] m=" << m << " insert done, starting query (" << flow_num << " flows)" << endl;
		auto start_query = chrono::system_clock::now();
		for (auto const& [flow_key, real_val] : flows_vec)
		{
			int est_val = 0;
			if (sketch == 8) est_val = s[m]->borrow_query_with_noise(flow_key.c_str(), theta);
			else if (sketch == 9) est_val = s[m]->borrow_query(flow_key.c_str());
			else if (sketch == 10) est_val = s[m]->Query_denoise(flow_key.c_str(), theta);
			else if (sketch == 11) est_val = s[m]->sead_query_denoise(flow_key.c_str(), theta);
			else if (sketch == 14 || sketch == 15) est_val = s[m]->Query_denoise(flow_key.c_str(), theta);
			else if (sketch == 16 || sketch == 17) est_val = s[m]->Query(flow_key.c_str());
			else est_val = s[m]->Query(flow_key.c_str());

			double diff = abs(est_val - real_val);
			error[m] += diff / (double)real_val;
			error_aae[m] += diff;

			// 精确率/召回率：所有流按 threshold 判断
			if (real_val >= threshold_val) ele_tp[m]++;
			if (est_val >= threshold_val) {
				ele_reported_p[m]++;
				if (real_val >= threshold_val) ele_reported_tp[m]++;
			}

			// ARE：仅统计 top 1% 中 >= threshold 的流（与 Exp-1 一致）
			if (c++ >= (int)(0.99 * flow_num)) {
				if ((double)real_val >= threshold_val) {
					ele_flow_num++;
					ele_error[m] += diff / (double)real_val;
					ele_error_aae[m] += diff;
				}
			}
		}
		auto end_query = chrono::system_clock::now();
		total_time_query += chrono::duration<double>(end_query - start_query).count();
		cerr << "[DBG] m=" << m << " query done, ele_flow_num=" << ele_flow_num << endl;

		// 汇总单轮结果
		error[m] /= flow_num;
		error_aae[m] /= flow_num;
		ele_recall[m] = (ele_tp[m] > 0) ? (ele_reported_tp[m] / (double)ele_tp[m]) : 0;
		ele_precision[m] = (ele_reported_p[m] > 0) ? (ele_reported_tp[m] / (double)ele_reported_p[m]) : 0;
		ele_f1_score[m] = (ele_recall[m] + ele_precision[m] > 0) ? (2 * ele_recall[m] * ele_precision[m] / (ele_recall[m] + ele_precision[m])) : 0;
		if (ele_flow_num > 0) { ele_error[m] /= ele_flow_num; ele_error_aae[m] /= ele_flow_num; }

		ret_error += error[m]; ret_aae += error_aae[m];
		ret_ele_error += ele_error[m]; ret_ele_aae += ele_error_aae[m];
		ret_precision += ele_precision[m]; ret_recall += ele_recall[m]; ret_F1_Score += ele_f1_score[m];
		unordered_map<string, int>().swap(unmp[m]);
	}
	cerr << "[DBG] A: fclose" << endl;
	fclose(file_stream);

	// 5. 汇总平均结果
	cerr << "[DBG] B: averaging" << endl;
	ret_error /= LOOP_NUM; ret_aae /= LOOP_NUM;
	ret_ele_error /= LOOP_NUM; ret_ele_aae /= LOOP_NUM;
	ret_precision /= LOOP_NUM; ret_recall /= LOOP_NUM; ret_F1_Score /= LOOP_NUM;

	cerr << "[DBG] C: sigma loop" << endl;
	for (int i = 0; i < LOOP_NUM; ++i) {
		sigma += pow(error[i] - ret_error, 2);
		aae_sig += pow(error_aae[i] - ret_aae, 2);
		ele_error_sig += pow(ele_error[i] - ret_ele_error, 2);
		ele_aae_sig += pow(ele_error_aae[i] - ret_ele_aae, 2);
	}
	cerr << "[DBG] D: sigma sqrt" << endl;
	sigma = sqrt(sigma / (LOOP_NUM - 1));
	aae_sig = sqrt(aae_sig / (LOOP_NUM - 1));
	ele_error_sig = sqrt(ele_error_sig / (LOOP_NUM - 1));
	ele_aae_sig = sqrt(ele_aae_sig / (LOOP_NUM - 1));

	// 输出 borrow flags 统计结果（暂时跳过，在 LOOP_NUM>1 时 s[0] 已被 swap 清空导致崩溃）
	cerr << "[DBG] E: skipping stats_borrow_flags" << endl;
	// if (sketch == 8 || sketch == 9 || sketch == 15) {
	// 	s[0]->stats_borrow_flags("borrow_flags_stats.txt");
	// }

	cerr << "[DBG] F: printf throughput" << endl;
	printf("Throughput: Insert %.2f Mpps, Query %.2f Mpps\n", (number * LOOP_NUM) / (total_time_insert * 1000000), (number * LOOP_NUM) / (total_time_query * 1000000));
	cerr << "[DBG] G: done" << endl;
}
