#include "archive.h"
#include <miniz.h>
#include <shlwapi.h>
#include <cstdlib>
#include <cstddef>
#include <cstring>
#include <map>
#include <set>
#include <limits>
namespace ir {
namespace {
constexpr size_t IndexLimit=64ull*1024*1024,ImageLimit=512ull*1024*1024;
struct alignas(std::max_align_t) Allocation {size_t size;};
struct Budget {size_t used=0;};
void* allocate(void*opaque,size_t count,size_t size){auto&budget=*static_cast<Budget*>(opaque);if(size&&count>IndexLimit/size)return nullptr;size_t bytes=count*size;if(bytes>IndexLimit-budget.used)return nullptr;auto*p=static_cast<Allocation*>(malloc(sizeof(Allocation)+bytes));if(!p)return nullptr;p->size=bytes;budget.used+=bytes;return p+1;}
void release(void*opaque,void*ptr){if(!ptr)return;auto*p=static_cast<Allocation*>(ptr)-1;static_cast<Budget*>(opaque)->used-=p->size;free(p);}
void* resizeAllocation(void*opaque,void*ptr,size_t count,size_t size){if(!ptr)return allocate(opaque,count,size);if(size&&count>IndexLimit/size)return nullptr;auto*p=static_cast<Allocation*>(ptr)-1;auto&budget=*static_cast<Budget*>(opaque);size_t bytes=count*size,previous=p->size;if(bytes>IndexLimit-(budget.used-previous))return nullptr;auto*q=static_cast<Allocation*>(realloc(p,sizeof(Allocation)+bytes));if(!q)return nullptr;q->size=bytes;budget.used=budget.used-previous+bytes;return q+1;}
std::wstring decodeName(const std::string&raw,bool utf8){
 if(raw.find('\0')!=std::string::npos)return {};
 auto convert=[&](UINT page,DWORD flags){int count=MultiByteToWideChar(page,flags,raw.data(),int(raw.size()),nullptr,0);if(count<=0)return std::wstring{};std::wstring text(count,0);MultiByteToWideChar(page,flags,raw.data(),int(raw.size()),text.data(),count);return text;};
 auto text=convert(CP_UTF8,MB_ERR_INVALID_CHARS);if(text.empty()&&!utf8)text=convert(GetACP()==936?936:437,0);if(text.empty())return {};
 std::replace(text.begin(),text.end(),L'/',L'\\');if(text.front()==L'\\'||text.find_first_of(L":*?\"<>|")!=std::wstring::npos)return {};
 for(const auto&part:fs::path(text))if(part==L".."||part==L".")return {};
 return fs::path(text).lexically_normal().wstring();
}
class ZipArchive {
 HANDLE handle_=INVALID_HANDLE_VALUE;Budget budget_;mz_zip_archive zip_{};std::function<bool()> cancelled_;bool initialized_=false;
 static size_t read(void*opaque,mz_uint64 offset,void*buffer,size_t length){auto*self=static_cast<ZipArchive*>(opaque);if(self->cancelled_&&self->cancelled_())return 0;if(offset>uint64_t(std::numeric_limits<LONGLONG>::max())||length>MAXDWORD)return 0;LARGE_INTEGER position;position.QuadPart=LONGLONG(offset);DWORD got=0;if(!SetFilePointerEx(self->handle_,position,nullptr,FILE_BEGIN)||!ReadFile(self->handle_,buffer,DWORD(length),&got,nullptr))return 0;return got;}
public:
 std::mutex mutex;std::vector<ZipEntry> entries;std::map<std::wstring,size_t> names;std::set<std::wstring> directories;
 ~ZipArchive(){if(initialized_)mz_zip_reader_end(&zip_);if(handle_!=INVALID_HANDLE_VALUE)CloseHandle(handle_);}
 void open(const std::wstring&path,const std::function<bool()>&cancelled){
  cancelled_=cancelled;handle_=CreateFileW(nativePath(path).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);LARGE_INTEGER size{};
  if(handle_==INVALID_HANDLE_VALUE||!GetFileSizeEx(handle_,&size))throw ZipError(L"无法读取 ZIP，请检查文件是否存在或可访问。");
  zip_.m_pAlloc=allocate;zip_.m_pFree=release;zip_.m_pRealloc=resizeAllocation;zip_.m_pAlloc_opaque=&budget_;zip_.m_pRead=read;zip_.m_pIO_opaque=this;
  if(!mz_zip_reader_init(&zip_,uint64_t(size.QuadPart),0))throw ZipError(L"ZIP 文件损坏、目录过大，或不是受支持的 ZIP 压缩包。");initialized_=true;
  if(mz_zip_reader_get_num_files(&zip_)>100000)throw ZipError(L"ZIP 项目数量超过限制（100000 项）。");
  size_t directoryChars=0;
  for(mz_uint i=0;i<mz_zip_reader_get_num_files(&zip_);++i){
   if(cancelled())throw ZipError(L"已取消读取 ZIP。");mz_zip_archive_file_stat stat{};if(!mz_zip_reader_file_stat(&zip_,i,&stat))throw ZipError(L"ZIP 目录损坏，无法读取图片列表。");
   auto count=mz_zip_reader_get_filename(&zip_,i,nullptr,0);if(count<2||count>32768)continue;std::string raw(count,0);if(mz_zip_reader_get_filename(&zip_,i,raw.data(),count)!=count)continue;raw.pop_back();auto name=decodeName(raw,(stat.m_bit_flag&0x800)!=0);if(name.empty())continue;
   while(!name.empty()&&name.back()==L'\\')name.pop_back();if(name.empty())continue;
   auto folder=stat.m_is_directory?fs::path(name):fs::path(name).parent_path();while(!folder.empty()){auto inserted=directories.insert(folder.wstring());if(inserted.second)directoryChars+=folder.wstring().size();if(directories.size()>100000||directoryChars>IndexLimit/sizeof(wchar_t))throw ZipError(L"ZIP 文件夹数量或层级超过目录索引限制。");folder=folder.parent_path();}
   if(stat.m_is_directory||names.count(name))continue;
   ZipEntry entry;entry.path=(fs::path(path)/name).wstring();entry.name=name;entry.index=i;entry.size=stat.m_uncomp_size;entry.encrypted=stat.m_is_encrypted!=0;entry.readable=stat.m_is_supported!=0;
   if(stat.m_time>=0)entry.modified=(uint64_t(stat.m_time)+11644473600ull)*10000000ull;names[name]=entries.size();entries.push_back(std::move(entry));
  }
  cancelled_={};
 }
 void extractTo(const std::wstring&member,const std::function<size_t(uint64_t,const void*,size_t)>&writer,const std::function<bool()>&cancelled){
  std::lock_guard lock(mutex);auto found=names.find(member);if(found==names.end())throw ZipError(L"ZIP 内找不到此文件，文件可能已被替换。");auto&entry=entries[found->second];
  if(entry.encrypted)throw ZipError(L"此 ZIP 文件已加密，暂不支持密码压缩包。");if(!entry.readable)throw ZipError(L"此 ZIP 使用了不支持的压缩方式，仅支持存储与 Deflate。");if(entry.size>ImageLimit)throw ZipError(L"ZIP 内单个文件超过 512 MiB，无法打开。");
  struct Output {const std::function<size_t(uint64_t,const void*,size_t)>&write;const std::function<bool()>&cancelled;uint64_t size;};Output output{writer,cancelled,entry.size};
  auto write=[](void*opaque,mz_uint64 offset,const void*data,size_t length)->size_t{auto&out=*static_cast<Output*>(opaque);if(out.cancelled()||offset>out.size||length>out.size-offset)return 0;try{return out.write(offset,data,length);}catch(...){return 0;}};
  struct Reset {std::function<bool()>&value;~Reset(){value={};}} reset{cancelled_};cancelled_=cancelled;bool ok=mz_zip_reader_extract_to_callback(&zip_,entry.index,write,&output,0)!=0;
  if(cancelled())throw ZipError(L"已取消打开文件。");if(!ok)throw ZipError(L"ZIP 文件数据损坏、CRC 校验失败，或临时文件写入失败。");
 }
 std::vector<uint8_t> extract(const std::wstring&member,const std::function<bool()>&cancelled){
  std::lock_guard lock(mutex);auto found=names.find(member);if(found==names.end())throw ZipError(L"ZIP 内找不到此图片，文件可能已被替换。");auto&entry=entries[found->second];
  if(entry.encrypted)throw ZipError(L"此 ZIP 图片已加密，暂不支持密码压缩包。");if(!entry.readable)throw ZipError(L"此 ZIP 使用了不支持的压缩方式，仅支持存储与 Deflate。");if(entry.size>ImageLimit)throw ZipError(L"ZIP 内单张图片超过 512 MiB，无法读取。");
  struct Output {std::vector<uint8_t> bytes;const std::function<bool()>&cancelled;};Output output{{},cancelled};output.bytes.resize(size_t(entry.size));
  auto write=[](void*opaque,mz_uint64 offset,const void*data,size_t length)->size_t{auto&out=*static_cast<Output*>(opaque);if(out.cancelled()||offset>out.bytes.size()||length>out.bytes.size()-size_t(offset))return 0;memcpy(out.bytes.data()+size_t(offset),data,length);return length;};
  cancelled_=cancelled;bool ok=mz_zip_reader_extract_to_callback(&zip_,entry.index,write,&output,0)!=0;cancelled_={};if(cancelled())return {};if(!ok)throw ZipError(L"ZIP 内图片数据损坏或 CRC 校验失败。");return std::move(output.bytes);
 }
};
struct CachedArchive {std::wstring path;uint64_t size=0,stamp=0;std::shared_ptr<ZipArchive> data;};
std::shared_ptr<ZipArchive> archive(const std::wstring&input,const std::function<bool()>&cancelled){
 auto path=absolutePath(input);WIN32_FILE_ATTRIBUTE_DATA info{};if(!GetFileAttributesExW(nativePath(path).c_str(),GetFileExInfoStandard,&info))throw ZipError(L"ZIP 文件不存在或无法访问。");uint64_t size=uint64_t(info.nFileSizeHigh)<<32|info.nFileSizeLow,stamp=uint64_t(info.ftLastWriteTime.dwHighDateTime)<<32|info.ftLastWriteTime.dwLowDateTime;
 static std::mutex mutex;static std::list<CachedArchive> cache;std::lock_guard lock(mutex);
 for(auto it=cache.begin();it!=cache.end();){if(it->path==path){if(it->size==size&&it->stamp==stamp){auto data=it->data;cache.splice(cache.begin(),cache,it);return data;}it=cache.erase(it);}else ++it;}
 auto data=std::make_shared<ZipArchive>();data->open(path,cancelled);cache.push_front({path,size,stamp,data});while(cache.size()>2)cache.pop_back();return data;
}
}
bool zipFile(const fs::path&path){auto ext=path.extension().wstring();if(CompareStringOrdinal(ext.c_str(),-1,L".zip",-1,TRUE)!=CSTR_EQUAL)return false;auto attributes=GetFileAttributesW(nativePath(path.wstring()).c_str());return attributes!=INVALID_FILE_ATTRIBUTES&&!(attributes&FILE_ATTRIBUTE_DIRECTORY);}
bool zipPath(const std::wstring&input,std::wstring&zip,std::wstring&member){if(!StrStrIW(input.c_str(),L".zip")){zip.clear();member.clear();return false;}auto full=fs::path(absolutePath(input));for(auto p=full;!p.empty();){if(zipFile(p)){zip=p.wstring();member=full==p?L"":full.lexically_relative(p).wstring();return true;}auto parent=p.parent_path();if(parent==p)break;p=std::move(parent);}zip.clear();member.clear();return false;}
bool zipMember(const std::wstring&input){std::wstring zip,member;return zipPath(input,zip,member)&&!member.empty();}
std::wstring sourceFile(const std::wstring&input){std::wstring zip,member;return zipPath(input,zip,member)?zip:input;}
std::vector<ZipEntry> zipImages(const std::wstring&path,const std::function<bool()>&cancelled){if(cancelled())return {};auto data=archive(sourceFile(path),cancelled);std::vector<ZipEntry> images;for(auto&entry:data->entries){if(cancelled())return {};if(supported(entry.name))images.push_back(entry);}return images;}
ZipDirectory zipDirectory(const std::wstring&path,const std::function<bool()>&cancelled){
 ZipDirectory out;if(cancelled())return out;std::wstring zip,member;if(!zipPath(path,zip,member))throw ZipError(L"无效的 ZIP 目录路径。");auto data=archive(zip,cancelled);if(cancelled())return out;
 if(!member.empty()&&!data->directories.count(member))throw ZipError(L"ZIP 内找不到此文件夹，路径可能不存在或已被替换。");
 for(auto&folder:data->directories){if(cancelled())return {};if(fs::path(folder).parent_path().wstring()==member)out.folders.push_back((fs::path(zip)/folder).wstring());}
 for(auto&entry:data->entries){if(cancelled())return {};if(fs::path(entry.name).parent_path().wstring()==member){out.files.push_back(entry);if(supported(entry.name))out.images.push_back(entry);}}
 std::sort(out.folders.begin(),out.folders.end(),naturalLess);return out;
}
void readZipFileTo(const std::wstring&path,const std::function<size_t(uint64_t,const void*,size_t)>&write,const std::function<bool()>&cancelled){if(cancelled())throw ZipError(L"已取消打开文件。");std::wstring zip,member;if(!zipPath(path,zip,member)||member.empty())throw ZipError(L"无效的 ZIP 文件路径。");archive(zip,cancelled)->extractTo(member,write,cancelled);}
std::vector<uint8_t> readZipImage(const std::wstring&path,const std::function<bool()>&cancelled){if(cancelled())return {};std::wstring zip,member;if(!zipPath(path,zip,member)||member.empty())throw ZipError(L"无效的 ZIP 图片路径。");return archive(zip,cancelled)->extract(member,cancelled);}
}
