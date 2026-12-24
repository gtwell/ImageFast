#include "external_file.h"
#include <shellapi.h>
#include <shlobj.h>
#include <cstring>
#include <cwctype>
namespace ir {
namespace {
std::vector<HANDLE> activeMarkers;
constexpr char Marker[]="ImageFast temporary ZIP member\r\n";
struct Handle {HANDLE value=INVALID_HANDLE_VALUE;~Handle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}};
bool ordinaryDirectory(const std::wstring&path){auto a=GetFileAttributesW(nativePath(path).c_str());return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);}
void createDirectory(const std::wstring&path){if(!CreateDirectoryW(nativePath(path).c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)throw ZipError(L"无法创建打开文件所需的临时目录。");if(!ordinaryDirectory(path))throw ZipError(L"临时目录不可用。");}
bool guidName(const std::wstring&name){if(name.size()!=38||name.front()!=L'{'||name.back()!=L'}')return false;for(size_t i=1;i<37;++i){if(i==9||i==14||i==19||i==24){if(name[i]!=L'-')return false;}else if(!iswxdigit(name[i]))return false;}return true;}
void cleanCopies(const std::wstring&root,const std::function<bool()>&cancelled){
 if(!ordinaryDirectory(root))return;WIN32_FIND_DATAW data{};auto pattern=(fs::path(nativePath(root))/L"*").wstring();HANDLE find=FindFirstFileW(pattern.c_str(),&data);if(find==INVALID_HANDLE_VALUE)return;
 do{
  if(cancelled())break;std::wstring name=data.cFileName;if(!guidName(name)||!(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(data.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))continue;
  auto folder=(fs::path(root)/name).wstring(),marker=(fs::path(folder)/L".imagefast-open").wstring();DWORD markerAttributes=GetFileAttributesW(nativePath(marker).c_str());if(markerAttributes==INVALID_FILE_ATTRIBUTES||(markerAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))continue;
  bool owned=false;{Handle h;h.value=CreateFileW(nativePath(marker).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);char bytes[sizeof(Marker)]{};DWORD got=0;if(h.value!=INVALID_HANDLE_VALUE&&ReadFile(h.value,bytes,sizeof(Marker)-1,&got,nullptr))owned=got==sizeof(Marker)-1&&!memcmp(bytes,Marker,got);}if(!owned)continue;
  std::vector<std::wstring> files;bool safe=true;WIN32_FIND_DATAW item{};auto all=(fs::path(nativePath(folder))/L"*").wstring();HANDLE child=FindFirstFileW(all.c_str(),&item);if(child==INVALID_HANDLE_VALUE)continue;
  do{std::wstring leaf=item.cFileName;if(leaf==L"."||leaf==L".."||leaf==L".imagefast-open")continue;if(item.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)){safe=false;break;}files.push_back((fs::path(folder)/leaf).wstring());}while(FindNextFileW(child,&item));FindClose(child);
  if(!safe)continue;for(auto&file:files)if(!DeleteFileW(nativePath(file).c_str()))safe=false;if(safe&&DeleteFileW(nativePath(marker).c_str()))RemoveDirectoryW(nativePath(folder).c_str());
 }while(FindNextFileW(find,&data));FindClose(find);
}
std::wstring safeName(const std::wstring&member){
 auto name=fs::path(member).filename().wstring();if(name.empty()||name.back()==L'.'||name.back()==L' '||std::any_of(name.begin(),name.end(),[](wchar_t c){return c<32;}))throw ZipError(L"此文件名无法交给 Windows 外部程序打开。");
 auto base=name.substr(0,name.find(L'.'));auto upper=base;std::transform(upper.begin(),upper.end(),upper.begin(),towupper);
 bool reserved=upper==L"CON"||upper==L"PRN"||upper==L"AUX"||upper==L"NUL"||(upper.size()==4&&(upper.substr(0,3)==L"COM"||upper.substr(0,3)==L"LPT")&&(iswdigit(upper[3])||upper[3]==L'\u00b9'||upper[3]==L'\u00b2'||upper[3]==L'\u00b3'));
 if(reserved||name==L".imagefast-open")name=L"file-"+name;if(name.size()>120){auto ext=fs::path(name).extension().wstring();if(ext.size()>32)throw ZipError(L"文件扩展名过长，无法用外部程序打开。");name=fs::path(name).stem().wstring().substr(0,120-ext.size())+ext;}return name;
}
void copyZone(const std::wstring&archive,const std::wstring&destination){
 Handle source;source.value=CreateFileW((nativePath(archive)+L":Zone.Identifier").c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
 if(source.value==INVALID_HANDLE_VALUE){auto error=GetLastError();if(error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND||error==ERROR_INVALID_NAME)return;throw ZipError(L"无法读取压缩包的文件来源信息。");}
 LARGE_INTEGER size{};if(!GetFileSizeEx(source.value,&size)||size.QuadPart<0||size.QuadPart>65536)throw ZipError(L"压缩包的文件来源信息无效。");std::vector<char> bytes(size_t(size.QuadPart));DWORD got=0;if(!ReadFile(source.value,bytes.data(),DWORD(bytes.size()),&got,nullptr)||got!=bytes.size())throw ZipError(L"无法读取压缩包的文件来源信息。");
 Handle target;target.value=CreateFileW((nativePath(destination)+L":Zone.Identifier").c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);DWORD written=0;if(target.value==INVALID_HANDLE_VALUE||!WriteFile(target.value,bytes.data(),got,&written,nullptr)||written!=got)throw ZipError(L"无法保留文件来源信息，未打开临时文件。");
}
}
std::wstring prepareExternalZipFile(const std::wstring&path,const std::function<bool()>&cancelled){
 if(cancelled())throw ZipError(L"已取消打开文件。");std::wstring archive,member;if(!zipPath(path,archive,member)||member.empty())throw ZipError(L"无效的 ZIP 文件路径。");auto name=safeName(member);
 wchar_t buffer[32768]{};DWORD length=GetTempPathW(32768,buffer);if(!length||length>=32768)throw ZipError(L"无法获取 Windows 临时目录。");auto app=(fs::path(buffer)/L"ImageFast").wstring(),root=(fs::path(app)/L"ZipOpen").wstring();createDirectory(app);createDirectory(root);
 cleanCopies(root,cancelled);GUID guid{};wchar_t id[40]{};if(FAILED(CoCreateGuid(&guid))||!StringFromGUID2(guid,id,40))throw ZipError(L"无法创建临时文件标识。");auto folder=(fs::path(root)/id).wstring();if(!CreateDirectoryW(nativePath(folder).c_str(),nullptr))throw ZipError(L"无法创建临时文件目录。");
 auto destination=(fs::path(folder)/name).wstring(),marker=(fs::path(folder)/L".imagefast-open").wstring();
 struct Cleanup {std::wstring file,marker,folder;bool keep=false;~Cleanup(){if(!keep){DeleteFileW(nativePath(file).c_str());DeleteFileW(nativePath(marker).c_str());RemoveDirectoryW(nativePath(folder).c_str());}}} cleanup{destination,marker,folder};
 Handle markerHandle;markerHandle.value=CreateFileW(nativePath(marker).c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_HIDDEN,nullptr);DWORD markerWritten=0;if(markerHandle.value==INVALID_HANDLE_VALUE||!WriteFile(markerHandle.value,Marker,sizeof(Marker)-1,&markerWritten,nullptr)||markerWritten!=sizeof(Marker)-1)throw ZipError(L"无法创建临时文件标记。");
 {Handle output;output.value=CreateFileW(nativePath(destination).c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);if(output.value==INVALID_HANDLE_VALUE)throw ZipError(L"无法创建临时文件。");uint64_t position=0;
  readZipFileTo(path,[&](uint64_t offset,const void*bytes,size_t count)->size_t{if(cancelled()||offset!=position||count>MAXDWORD)return 0;DWORD written=0;if(!WriteFile(output.value,bytes,DWORD(count),&written,nullptr))return 0;position+=written;return written;},cancelled);
 }
 if(cancelled())throw ZipError(L"已取消打开文件。");copyZone(archive,destination);if(cancelled())throw ZipError(L"已取消打开文件。");activeMarkers.push_back(markerHandle.value);markerHandle.value=INVALID_HANDLE_VALUE;cleanup.keep=true;return destination;
}
void cleanupExternalZipFiles(bool releaseActive){
 if(releaseActive){for(auto handle:activeMarkers)CloseHandle(handle);activeMarkers.clear();}
 wchar_t buffer[32768]{};DWORD length=GetTempPathW(32768,buffer);if(!length||length>=32768)return;
 auto app=(fs::path(buffer)/L"ImageFast").wstring();if(!ordinaryDirectory(app))return;
 cleanCopies((fs::path(app)/L"ZipOpen").wstring(),[]{return false;});
}
bool launchExternalFile(HWND owner,const std::wstring&path,std::wstring&error){
 auto directory=fs::path(path).parent_path().wstring();SHELLEXECUTEINFOW info{sizeof(info)};info.hwnd=owner;info.fMask=SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI;info.lpFile=path.c_str();info.lpDirectory=directory.c_str();info.nShow=SW_SHOWNORMAL;
 if(ShellExecuteExW(&info))return true;auto code=GetLastError();if(code==ERROR_CANCELLED)return false;
 if(code==ERROR_NO_ASSOCIATION||reinterpret_cast<INT_PTR>(info.hInstApp)==SE_ERR_NOASSOC){OPENASINFO open{};open.pcszFile=path.c_str();open.oaifInFlags=OAIF_EXEC;auto result=SHOpenWithDialog(owner,&open);if(SUCCEEDED(result))return true;if(result==HRESULT_FROM_WIN32(ERROR_CANCELLED))return false;}
 error=L"Windows 无法打开此文件，请检查是否安装了对应程序。";return false;
}
}
