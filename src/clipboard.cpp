#include "clipboard.h"
#include "archive.h"
#include <shellapi.h>
#include <shlobj.h>
#include <cstring>
namespace ir {
namespace {
HGLOBAL block(const void*data,size_t bytes){auto h=GlobalAlloc(GMEM_MOVEABLE,bytes);if(!h)return nullptr;auto p=GlobalLock(h);if(!p){GlobalFree(h);return nullptr;}memcpy(p,data,bytes);GlobalUnlock(h);return h;}
}
bool copyToClipboard(HWND owner,const std::vector<std::wstring>&paths,CopyKind kind,std::wstring&error){
 error.clear();if(paths.empty()){error=L"请先选择文件或文件夹。";return false;}
 std::vector<std::pair<UINT,HGLOBAL>> formats;
 auto add=[&](UINT format,const void*data,size_t bytes){auto h=block(data,bytes);if(h)formats.push_back({format,h});return h!=nullptr;};
 bool ready=false;
 if(kind==CopyKind::Paths){std::wstring text;for(auto&p:paths){if(!text.empty())text+=L"\r\n";text+=p;}ready=add(CF_UNICODETEXT,text.c_str(),(text.size()+1)*sizeof(wchar_t));}
 else if(kind==CopyKind::Files){
  if(std::any_of(paths.begin(),paths.end(),zipMember)){error=L"ZIP 内图片暂不支持直接复制文件；可复制路径，或先使用压缩软件解压此图片。";return false;}
  std::wstring names;for(auto&p:paths){if(GetFileAttributesW(nativePath(p).c_str())==INVALID_FILE_ATTRIBUTES){error=L"所选文件或文件夹已经不存在或无法访问。";return false;}names+=p;names.push_back(0);}names.push_back(0);
  std::vector<uint8_t> data(sizeof(DROPFILES)+names.size()*sizeof(wchar_t));auto*drop=reinterpret_cast<DROPFILES*>(data.data());drop->pFiles=sizeof(DROPFILES);drop->fWide=TRUE;memcpy(data.data()+sizeof(DROPFILES),names.data(),names.size()*sizeof(wchar_t));ready=add(CF_HDROP,data.data(),data.size());DWORD effect=DROPEFFECT_COPY;ready=add(RegisterClipboardFormatW(L"Preferred DropEffect"),&effect,sizeof(effect))&&ready;
 }
 if(!ready){for(auto&f:formats)GlobalFree(f.second);error=L"内存不足，无法准备剪贴板内容。";return false;}
 if(!OpenClipboard(owner)){for(auto&f:formats)GlobalFree(f.second);error=L"剪贴板正在被其他程序使用，请重试。";return false;}
 bool ok=EmptyClipboard()!=FALSE;for(auto&f:formats){if(!ok||!SetClipboardData(f.first,f.second)){GlobalFree(f.second);ok=false;}}CloseClipboard();if(!ok)error=L"无法写入剪贴板，请重试。";return ok;
}
}
