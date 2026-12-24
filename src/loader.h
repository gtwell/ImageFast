#pragma once
#include "decoder.h"
#include <condition_variable>
#include <deque>
#include <thread>
namespace ir {
constexpr UINT WM_LOADED=WM_APP+1;
struct LoadResult {
 int slot=0;uint64_t generation=0;unsigned edge=0,frame=0;
 std::shared_ptr<Generation> token;
 std::wstring path;
 std::shared_ptr<Pixels> pixels;
 std::vector<std::wstring> directory;
 bool isDirectory=false;
 bool cached=false;
};
class Loader {
 struct Job {int slot;uint64_t generation;std::shared_ptr<Generation> token;std::wstring path;unsigned edge,frame;bool scan=false,prefetch=false;};
 HWND window_;Cache cache_;std::mutex mutex_;std::condition_variable cv_;
 std::deque<Job> jobs_;std::vector<LoadResult> results_;std::vector<std::thread> workers_;std::atomic<bool> stop_{false};
 void run();
public:
 explicit Loader(HWND window,size_t budget=256ull*1024*1024);~Loader();
 void image(int slot,std::shared_ptr<Generation> token,const std::wstring& path,unsigned edge=1600,unsigned frame=0,bool prefetch=false,bool supersede=false);
 void scan(std::shared_ptr<Generation> token,const std::wstring& path);
 std::vector<LoadResult> take();
};
}
