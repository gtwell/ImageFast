#include "loader.h"
#include "archive.h"
namespace ir {
Loader::Loader(HWND w,size_t budget):window_(w),cache_(budget){for(int i=0;i<2;++i)workers_.emplace_back([this]{run();});}
Loader::~Loader(){stop_=true;cv_.notify_all();for(auto&t:workers_)t.join();}
void Loader::image(int slot,std::shared_ptr<Generation> token,const std::wstring&path,unsigned edge,unsigned frame,bool prefetch,bool supersede){
 std::lock_guard lock(mutex_);Job j{slot,token->value.load(),token,path,edge,frame,false,prefetch};
 jobs_.erase(std::remove_if(jobs_.begin(),jobs_.end(),[](const Job&x){return !x.token->accepts(x.generation);}),jobs_.end());
 if(supersede)jobs_.erase(std::remove_if(jobs_.begin(),jobs_.end(),[&](const Job&x){return x.token==token&&((!x.prefetch&&!x.scan)||x.slot==slot);}),jobs_.end());
 if(prefetch)jobs_.push_back(std::move(j));else jobs_.push_front(std::move(j));cv_.notify_one();
}
void Loader::scan(std::shared_ptr<Generation> token,const std::wstring&path){std::lock_guard lock(mutex_);jobs_.push_back({-1,token->value.load(),token,path,0,0,true,false});cv_.notify_one();}
std::vector<LoadResult> Loader::take(){std::lock_guard lock(mutex_);std::vector<LoadResult> out;out.swap(results_);return out;}
void Loader::run(){
 CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 {Decoder decoder;
 while(!stop_){
  Job j;{std::unique_lock lock(mutex_);cv_.wait(lock,[this]{return stop_||!jobs_.empty();});if(stop_)break;j=std::move(jobs_.front());jobs_.pop_front();}
  auto cancelled=[&]{return stop_||!j.token->accepts(j.generation);};if(cancelled())continue;
  LoadResult r;r.slot=j.slot;r.path=j.path;r.generation=j.generation;r.token=j.token;r.edge=j.edge;r.frame=j.frame;r.isDirectory=j.scan;
  try {
   if(j.scan)r.directory=directoryImages(j.path,cancelled);
   else {
    std::error_code ec;auto stamp=fs::last_write_time(nativePath(sourceFile(j.path)),ec).time_since_epoch().count();
    auto key=j.path+L"|"+std::to_wstring(static_cast<long long>(stamp))+L"|"+std::to_wstring(j.edge)+L"|"+std::to_wstring(j.frame);
    r.pixels=cache_.get(key);r.cached=bool(r.pixels);if(!r.pixels){r.pixels=decoder.read(j.path,j.edge,j.frame,cancelled);if(r.pixels&&r.pixels->error.empty()&&!cancelled())cache_.put(key,r.pixels);}
   }
  }catch(...){r.pixels=std::make_shared<Pixels>();r.pixels->error=L"图片加载失败，内存不足或文件不可访问。";}
  if(cancelled()||(j.prefetch&&j.slot<0))continue;
  {std::lock_guard lock(mutex_);results_.push_back(std::move(r));}PostMessageW(window_,WM_LOADED,0,0);
 }
 }CoUninitialize();
}
}
