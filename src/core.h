#pragma once
#include <windows.h>
#include <objbase.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
namespace ir {
namespace fs = std::filesystem;
struct View {
 double scale=1, cx=.5, cy=.5;
 int rotation=0;
 bool fitted=true;
 void zoom(double factor,double px,double py,double viewportW,double viewportH,double imageW,double imageH);
 void pan(double dx,double dy,double imageW,double imageH);
};
struct Pixels {
 unsigned width=0,height=0,originalW=0,originalH=0,frame=0,frameCount=1,delay=100,loopCount=0;
 uint64_t fileBytes=0;
 bool hasAlpha=false;
 std::vector<uint8_t> bgra;
 std::wstring error;
 size_t bytes() const {return bgra.size();}
};
bool naturalLess(const std::wstring& a,const std::wstring& b);
bool supported(const fs::path& path);
std::wstring absolutePath(const std::wstring& path);
std::wstring nativePath(const std::wstring& path);
std::vector<std::wstring> directoryImages(const std::wstring& path,const std::function<bool()>& cancelled);
class Cache {
 struct Entry {std::wstring key;std::shared_ptr<Pixels> data;};
 size_t budget_,used_=0;
 std::list<Entry> lru_;
 std::unordered_map<std::wstring,std::list<Entry>::iterator> index_;
 mutable std::mutex mutex_;
public:
 explicit Cache(size_t budget=256ull*1024*1024):budget_(budget){}
 std::shared_ptr<Pixels> get(const std::wstring& key);
 void put(const std::wstring& key,std::shared_ptr<Pixels> data);
 size_t used() const;
};
struct Generation {
 std::atomic<uint64_t> value{0};
 uint64_t next(){return ++value;}
 bool accepts(uint64_t n) const{return value.load()==n;}
};
}
