#include "clipboard.h"
#include <shellapi.h>
#include <iostream>
#include <stdexcept>
#include <cstring>
using namespace ir;
static void expect(bool ok,const char*label){if(!ok)throw std::runtime_error(label);}
int main(int argc,char**argv){
 // Keep all clipboard writes on a private window station and desktop.
 auto station=CreateWindowStationW(nullptr,0,WINSTA_ALL_ACCESS,nullptr);
 if(!station||!SetProcessWindowStation(station)){std::cerr<<"Cannot create isolated clipboard station\n";return 1;}
 auto desktop=CreateDesktopW(L"ImageFastClipboardTests",nullptr,nullptr,0,GENERIC_ALL,nullptr);
 if(!desktop||!SetThreadDesktop(desktop)){std::cerr<<"Cannot create isolated clipboard desktop\n";return 1;}
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 auto owner=CreateWindowExW(0,L"STATIC",L"Clipboard tests",0,0,0,1,1,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
 int code=0;
 try{
  expect(owner!=nullptr,"clipboard owner window");expect(argc>1,"fixture directory required");auto root=fs::absolute(fs::u8path(argv[1]));
  std::vector<std::wstring> files={(root/L"transparent.png").wstring(),(root/L"image1.jpg").wstring()};std::wstring error;
  expect(copyToClipboard(owner,files,CopyKind::Paths,error),"copy paths");expect(OpenClipboard(owner),"open paths clipboard");
  auto text=static_cast<const wchar_t*>(GlobalLock(GetClipboardData(CF_UNICODETEXT)));expect(text&&std::wstring(text)==files[0]+L"\r\n"+files[1],"multi path unicode text");GlobalUnlock(GetClipboardData(CF_UNICODETEXT));CloseClipboard();
  expect(copyToClipboard(owner,files,CopyKind::Files,error),"copy files");expect(OpenClipboard(owner),"open files clipboard");auto drop=static_cast<HDROP>(GetClipboardData(CF_HDROP));expect(DragQueryFileW(drop,0xffffffff,nullptr,0)==2,"two file drop");wchar_t path[32768]{};DragQueryFileW(drop,1,path,32768);expect(path==files[1],"file drop path");auto effect=static_cast<DWORD*>(GlobalLock(GetClipboardData(RegisterClipboardFormatW(L"Preferred DropEffect"))));expect(effect&&*effect==DROPEFFECT_COPY,"copy effect");GlobalUnlock(GetClipboardData(RegisterClipboardFormatW(L"Preferred DropEffect")));CloseClipboard();
  auto folder=root/L"复制 文件夹";fs::create_directories(folder);CopyFileW(files[0].c_str(),(folder/L"nested.png").c_str(),FALSE);
  expect(copyToClipboard(owner,{folder.wstring()},CopyKind::Files,error),"copy folder");expect(OpenClipboard(owner),"open folder clipboard");drop=static_cast<HDROP>(GetClipboardData(CF_HDROP));expect(DragQueryFileW(drop,0xffffffff,nullptr,0)==1,"one folder drop");DragQueryFileW(drop,0,path,32768);expect(path==folder.wstring(),"unicode folder drop path");CloseClipboard();expect(fs::exists(folder/L"nested.png"),"folder contents preserved");
  expect(copyToClipboard(owner,{folder.wstring()},CopyKind::Paths,error),"copy folder path");expect(OpenClipboard(owner),"open folder path clipboard");text=static_cast<const wchar_t*>(GlobalLock(GetClipboardData(CF_UNICODETEXT)));expect(text&&std::wstring(text)==folder.wstring(),"unicode folder path text");GlobalUnlock(GetClipboardData(CF_UNICODETEXT));CloseClipboard();
  expect(copyToClipboard(owner,{files[0],folder.wstring()},CopyKind::Files,error),"copy mixed files and folders");expect(OpenClipboard(owner),"open mixed clipboard");drop=static_cast<HDROP>(GetClipboardData(CF_HDROP));expect(DragQueryFileW(drop,0xffffffff,nullptr,0)==2,"mixed file and folder drop");CloseClipboard();
  expect(!copyToClipboard(owner,{(root/L"missing-copy-file.png").wstring()},CopyKind::Files,error),"missing file refused");expect(IsClipboardFormatAvailable(CF_HDROP),"failed copy preserves clipboard");
  expect(!copyToClipboard(owner,{},CopyKind::Paths,error),"empty selection refused");expect(IsClipboardFormatAvailable(CF_HDROP),"empty selection preserves clipboard");
  std::cout<<"PASS: isolated clipboard files, Unicode folder paths, mixed file/folder copy and failure preservation\n";
 }catch(const std::exception&e){CloseClipboard();std::cerr<<"FAIL: "<<e.what()<<"\n";code=1;}
 DestroyWindow(owner);CoUninitialize();return code;
}
