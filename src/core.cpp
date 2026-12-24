#include "core.h"
#include "archive.h"
#include <shlwapi.h>
#include <cwctype>
namespace ir {
void View::zoom(double factor,double px,double py,double vw,double vh,double iw,double ih){
 double next=std::clamp(scale*factor,0.005,64.0);
 double dx=px-vw/2,dy=py-vh/2;
 double a=-rotation*3.141592653589793/180,rx=dx*cos(a)-dy*sin(a),ry=dx*sin(a)+dy*cos(a);
 cx+=rx*(1/scale-1/next)/iw;cy+=ry*(1/scale-1/next)/ih;scale=next;fitted=false;
}
void View::pan(double dx,double dy,double iw,double ih){
 double a=-rotation*3.141592653589793/180;
 cx-=(dx*cos(a)-dy*sin(a))/(scale*iw);cy-=(dx*sin(a)+dy*cos(a))/(scale*ih);fitted=false;
}
bool naturalLess(const std::wstring&a,const std::wstring&b){int c=StrCmpLogicalW(a.c_str(),b.c_str());return c?c<0:a<b;}
bool supported(const fs::path&p){auto e=p.extension().wstring();std::transform(e.begin(),e.end(),e.begin(),towlower);return e==L".jpg"||e==L".jpeg"||e==L".png"||e==L".bmp"||e==L".gif"||e==L".webp";}
std::wstring absolutePath(const std::wstring&p){std::error_code ec;auto a=fs::absolute(fs::path(p),ec);return ec?p:a.lexically_normal().wstring();}
std::wstring nativePath(const std::wstring&p){auto a=absolutePath(p);if(a.rfind(L"\\\\?\\",0)==0)return a;if(a.rfind(L"\\\\",0)==0)return L"\\\\?\\UNC\\"+a.substr(2);return L"\\\\?\\"+a;}
std::vector<std::wstring> directoryImages(const std::wstring&p,const std::function<bool()>&cancelled){
 std::vector<std::wstring> out;std::error_code ec;std::wstring archive,member;if(zipPath(p,archive,member)){for(auto&entry:zipDirectory(fs::path(p).parent_path().wstring(),cancelled).images){if(cancelled())return {};out.push_back(entry.path);}std::sort(out.begin(),out.end(),naturalLess);return out;}
 for(fs::directory_iterator it(fs::path(nativePath(p)).parent_path(),fs::directory_options::skip_permission_denied,ec),end;!ec&&it!=end;it.increment(ec)){
  if(cancelled())return {};if(it->is_regular_file(ec)&&supported(it->path())) {auto s=it->path().wstring();if(s.rfind(L"\\\\?\\UNC\\",0)==0)s=L"\\\\"+s.substr(8);else if(s.rfind(L"\\\\?\\",0)==0)s=s.substr(4);out.push_back(s);}
 }
 std::sort(out.begin(),out.end(),naturalLess);return out;
}
std::shared_ptr<Pixels> Cache::get(const std::wstring&key){std::lock_guard lock(mutex_);auto it=index_.find(key);if(it==index_.end())return {};lru_.splice(lru_.begin(),lru_,it->second);return it->second->data;}
void Cache::put(const std::wstring&key,std::shared_ptr<Pixels>p){std::lock_guard lock(mutex_);auto it=index_.find(key);if(it!=index_.end()){used_-=it->second->data->bytes();lru_.erase(it->second);index_.erase(it);}if(p->bytes()>budget_)return;while(used_+p->bytes()>budget_&&!lru_.empty()){used_-=lru_.back().data->bytes();index_.erase(lru_.back().key);lru_.pop_back();}used_+=p->bytes();lru_.push_front({key,std::move(p)});index_[key]=lru_.begin();}
size_t Cache::used()const{std::lock_guard lock(mutex_);return used_;}
}
