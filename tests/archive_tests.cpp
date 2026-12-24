#include "archive.h"
#include "decoder.h"
#include "external_file.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace ir;
static int checks=0;
static void expect(bool ok,const char*text){++checks;if(!ok)throw std::runtime_error(text);}
int main(int argc,char**argv){CoInitializeEx(nullptr,COINIT_MULTITHREADED);int result=0;try{
 expect(argc>1,"fixtures path required");auto root=fs::absolute(fs::u8path(argv[1]));auto fixtures=root/L"zip-fixtures";auto cancel=[] {return false;};Decoder decoder;
 for(auto name:{L"压缩图片.zip",L"stored.zip"}){
  auto archive=(fixtures/name).wstring();expect(zipFile(archive),"zip detection");auto entries=zipImages(archive,cancel);expect(entries.size()==7,"recursive supported files only, unsafe paths excluded");
  auto order=directoryImages((fs::path(archive)/L"_").wstring(),cancel);expect(order.size()==5&&fs::path(order[0]).filename()==L"image2.jpg"&&fs::path(order[1]).filename()==L"image10.jpg","natural current directory navigation order");
  auto listing=zipDirectory(archive,cancel);expect(listing.images.size()==5&&listing.folders.size()==2,"root listing contains direct images and folders");auto nested=zipDirectory((fs::path(archive)/L"子目录").wstring(),cancel);expect(nested.images.size()==2&&nested.folders.empty(),"nested listing only direct images");auto nestedOrder=directoryImages((fs::path(archive)/L"子目录"/L"_").wstring(),cancel);expect(nestedOrder.size()==2,"nested image navigation stays within directory");auto empty=zipDirectory((fs::path(archive)/L"empty").wstring(),cancel);expect(empty.images.empty()&&empty.folders.empty(),"explicit empty ZIP directory");
  for(auto&entry:entries){auto bytes=readZipImage(entry.path,cancel);expect(bytes.size()==entry.size,"entry uncompressed bytes");auto p=decoder.read(entry.path,1600,0,cancel);expect(p&&p->error.empty()&&!p->bgra.empty(),"all archive image formats decode from memory");expect(p->fileBytes==entry.size,"image size is entry size");if(p->frameCount>1){auto next=decoder.read(entry.path,1600,1,cancel);expect(next&&next->error.empty()&&next->frame==1&&next->bgra!=p->bgra,"archive animation advances");}if(entry.name==L"方向.jpg")expect(p->originalW==60&&p->originalH==100,"archive EXIF orientation");if(entry.name==L"子目录\\透明.png")expect(p->hasAlpha,"archive PNG alpha");}
  expect(!decoder.read(entries[0].path,1600,0,[]{return true;}),"archive decode cancellation");expect(directoryImages((fs::path(archive)/L"_").wstring(),[]{return true;}).empty(),"archive list cancellation");
 }
 expect(zipImages((fixtures/L"empty.zip").wstring(),cancel).empty(),"empty archive");bool corrupt=false;try{zipImages((fixtures/L"corrupt.zip").wstring(),cancel);}catch(const ZipError&){corrupt=true;}expect(corrupt,"corrupt archive explicit error");
 for(auto name:{L"bad-crc.zip",L"encrypted.zip",L"oversize.zip",L"unsupported.zip"}){auto entries=zipImages((fixtures/name).wstring(),cancel);expect(entries.size()==1,"problem entry remains discoverable");auto p=decoder.read(entries[0].path,1600,0,cancel);expect(p&&!p->error.empty()&&p->bgra.empty(),"problem entry rejected safely");}
 auto zip64=zipImages((fixtures/L"zip64.zip").wstring(),cancel);expect(zip64.size()==1&&decoder.read(zip64[0].path,1600,0,cancel)->error.empty(),"ZIP64 local header");
 auto legacy=zipImages((fixtures/L"legacy.zip").wstring(),cancel);expect(legacy.size()==1,"legacy filename decode");if(GetACP()==936)expect(legacy[0].name==L"测试.png","legacy GBK filename");
 expect(!zipFile(fixtures/L"ordinary.zip"),"directory named zip is ordinary directory");auto normal=decoder.read((fixtures/L"ordinary.zip"/L"normal.png").wstring(),1600,0,cancel);expect(normal&&normal->error.empty(),"normal file under directory named zip");
 auto archived=decoder.read((fixtures/L"压缩图片.zip"/L"子目录"/L"透明.png").wstring(),1600,0,cancel);auto reference=decoder.read((root/L"transparent.png").wstring(),1600,0,cancel);expect(archived->bgra==reference->bgra,"decoded pixels exactly match original");
 auto hierarchy=(fixtures/L"层级.zip").wstring();auto top=zipDirectory(hierarchy,cancel);expect(top.images.empty()&&top.folders.size()==2,"implicit parent folders and explicit empty folder");auto middle=zipDirectory((fs::path(hierarchy)/L"one").wstring(),cancel);expect(middle.images.empty()&&middle.folders.size()==2,"nested implicit folder and text-only folder");auto leaf=zipDirectory((fs::path(hierarchy)/L"one"/L"two").wstring(),cancel);expect(leaf.images.size()==1&&leaf.folders.empty(),"deep folder contains direct image");bool missing=false;try{zipDirectory((fs::path(hierarchy)/L"missing").wstring(),cancel);}catch(const ZipError&){missing=true;}expect(missing,"missing virtual directory is an explicit error");
 expect(!fs::exists(fixtures/L"子目录")&&!fs::exists(fixtures/L"image2.jpg"),"viewing creates no extracted files");
 auto document=(fixtures/L"empty.zip"/L"readme.txt").wstring();
 auto copy=prepareExternalZipFile(document,cancel);auto copyFolder=fs::path(copy).parent_path();
 expect(fs::exists(copy)&&fs::file_size(copy)==5,"external open extracts requested document");
 {std::ifstream stream{fs::path(copy)};std::string bytes((std::istreambuf_iterator<char>(stream)),{});expect(bytes=="empty","external copy contents match ZIP member");}
 cleanupExternalZipFiles();expect(fs::exists(copy),"startup retry preserves copies belonging to a running instance");
 auto second=prepareExternalZipFile(document,cancel);expect(copy!=second&&fs::exists(copy),"repeated opens use independent private copies");
 cleanupExternalZipFiles(true);expect(!fs::exists(copyFolder)&&!fs::exists(second),"close deletes fresh copies immediately without a retention delay");
 auto locked=prepareExternalZipFile(document,cancel);auto lockedFolder=fs::path(locked).parent_path();
 HANDLE held=CreateFileW(nativePath(locked).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
 expect(held!=INVALID_HANDLE_VALUE,"simulate external reader holding a file");cleanupExternalZipFiles(true);
 expect(fs::exists(locked)&&fs::exists(lockedFolder/L".imagefast-open"),"locked file keeps cleanup marker for retry");CloseHandle(held);
 cleanupExternalZipFiles();expect(!fs::exists(lockedFolder),"next startup retries locked copies without waiting seven days");
 bool cancelled=false;try{prepareExternalZipFile(document,[]{return true;});}catch(const ZipError&){cancelled=true;}expect(cancelled,"cancelled external preparation rejects work");
 for(auto name:{L"bad-crc.zip",L"encrypted.zip",L"oversize.zip",L"unsupported.zip"}){bool failed=false;try{prepareExternalZipFile((fixtures/name/L"test.png").wstring(),cancel);}catch(const ZipError&){failed=true;}expect(failed,"external extraction rejects invalid member");}
 cleanupExternalZipFiles(true);
 std::cout<<"PASS: "<<checks<<" ZIP archive checks\n";
 }catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<"\n";result=1;}CoUninitialize();return result;}
