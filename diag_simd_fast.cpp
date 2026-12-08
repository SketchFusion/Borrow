#include <iostream>
#include <vector>
#include <string>
#include <unordered_map>
#include "cmsketch.h"
#include "params.h"
using namespace std;

static vector<string> load(const char* fn, int n){
    vector<string> v; FILE* f=fopen(fn,"rb"); if(!f) return v;
    char b[15]; int k=0; while(fread(b,13,1,f)&&k<n){v.emplace_back(b,13);k++;} fclose(f); return v;
}
// returns mismatches between two insert modes run as separate sketches
template<class FA, class FB>
long long cmp(vector<string>& pk, int w, int arr, FA fa, FB fb){
    CMSketch A(w,arr), B(w,arr);
    unordered_map<string,int> gt;
    for(auto& p:pk){ fa(A,p); fb(B,p); gt[p]++; }
    long long m=0;
    for(auto& kv:gt) if(A.borrow_query(kv.first.c_str())!=B.borrow_query(kv.first.c_str())) m++;
    return m;
}
int main(){
    auto pk = load("d:\\Borrow\\pyramid_denoise\\caida18.dat", 200000);
    int arr=4; double mem=200.0; int w=(int)(mem*1024*8/COUNTER_SIZE/arr);
    cout<<"flows~ "<<pk.size()<<" packets, 200KB\n";
    auto SC=[](CMSketch&s,const string&p){s.borrow_insert(p.c_str(),1);};
    auto SI=[](CMSketch&s,const string&p){s.borrow_insert_simd(p.c_str(),1);};
    auto FA=[](CMSketch&s,const string&p){s.borrow_insert_simd_fast(p.c_str(),1);};
    cout<<"scalar vs simd      : "<<cmp(pk,w,arr,SC,SI)<<"\n";
    cout<<"scalar vs simd_fast : "<<cmp(pk,w,arr,SC,FA)<<"\n";
    cout<<"simd   vs simd_fast : "<<cmp(pk,w,arr,SI,FA)<<"\n";
    cout<<"scalar vs scalar    : "<<cmp(pk,w,arr,SC,SC)<<"  (RNG-divergence floor)\n";
    return 0;
}
