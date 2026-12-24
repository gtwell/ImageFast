#include "core.h"
#include "decoder.h"
#include "browser_model.h"
#include <iostream>
#include <stdexcept>
using namespace ir;
static int assertions=0;
static void expect(bool value,const char*message){++assertions;if(!value)throw std::runtime_error(message);}
static bool closeEnough(double a,double b){return std::abs(a-b)<1e-8;}
int main(int argc,char**argv){
 CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 try {
  std::vector<std::wstring> paths={L"图10.png",L"图2.png",L"图1.png"};std::sort(paths.begin(),paths.end(),naturalLess);expect(paths[0]==L"图1.png"&&paths[1]==L"图2.png","natural sorting");expect(!naturalLess(L"a1",L"a1"),"strict comparator");
  View v;v.scale=.5;v.zoom(2,750,250,1000,500,2000,1000);expect(closeEnough(v.scale,1)&&closeEnough(v.cx,.625)&&closeEnough(v.cy,.5),"cursor anchored zoom");v.pan(100,-50,2000,1000);expect(closeEnough(v.cx,.575)&&closeEnough(v.cy,.55),"pixel pan");
  std::vector<BrowserFile> browserFiles={{L"c/a10.png",L"a10.png",L".PNG",10,30,100,50},{L"c/a2.jpg",L"a2.jpg",L".JPG",30,10,50,50},{L"c/a1.png",L"a1.png",L".PNG",20,20,200,50}};
  sortBrowserFiles(browserFiles,FileSort::Name,false);expect(browserFiles[0].name==L"a1.png"&&browserFiles[2].name==L"a10.png","browser natural name order");
  sortBrowserFiles(browserFiles,FileSort::Modified,true);expect(browserFiles[0].modified==30&&browserFiles[2].modified==10,"browser modified descending");
  sortBrowserFiles(browserFiles,FileSort::Size,false);expect(browserFiles[0].size==10&&browserFiles[2].size==30,"browser file size order");
  sortBrowserFiles(browserFiles,FileSort::Dimensions,true);expect(browserFiles[0].width==200&&browserFiles[2].width==50,"browser pixel area order");
  sortBrowserFiles(browserFiles,FileSort::Type,false);expect(browserFiles[0].type==L".JPG","browser type order");
  for(int mode=0;mode<5;++mode)for(bool desc:{false,true})for(auto&a:browserFiles){expect(!browserLess(a,a,FileSort(mode),desc),"browser strict sort");for(auto&b:browserFiles)expect(!(browserLess(a,b,FileSort(mode),desc)&&browserLess(b,a,FileSort(mode),desc)),"browser sort antisymmetry");}
  expect(matchesBrowserFilter(browserFiles[0],{}),"empty filter includes all");
  BrowserFile filterFile{L"c/假期_A10.JPEG",L"假期_A10.JPEG",L".JPEG",0,0,400,200};
  expect(matchesBrowserFilter(filterFile,{L"假期_a10",L".JPG",1}),"combined Chinese case insensitive search jpeg alias and landscape");
  expect(!matchesBrowserFilter(filterFile,{L"A2",L"",0}),"search excludes nonmatching names");
  expect(!matchesBrowserFilter(filterFile,{L"",L".PNG",0}),"format filter excludes other formats");
  expect(!matchesBrowserFilter(filterFile,{L"",L"",2}),"portrait excludes landscape");
  expect(!matchesBrowserFilter(filterFile,{L"",L"",3}),"square excludes landscape");
  filterFile.width=100;filterFile.height=200;expect(matchesBrowserFilter(filterFile,{L"",L"",2}),"portrait filter");
  filterFile.width=200;expect(matchesBrowserFilter(filterFile,{L"",L"",3}),"square filter");
  filterFile.width=0;expect(!matchesBrowserFilter(filterFile,{L"",L"",3}),"unknown dimensions excluded by shape filter");
  BrowserFile folderFile{L"zip/folder",L"folder",L"文件夹",0,0,0,0,true};
  for(bool desc:{false,true}){expect(browserLess(folderFile,filterFile,FileSort::Name,desc),"folders stay ahead of pictures in either sort direction");expect(!browserLess(filterFile,folderFile,FileSort::Name,desc),"picture never sorts before folder");}
  expect(matchesBrowserFilter(folderFile,{L"",L".PNG",2}),"image format and orientation filters retain navigation folders");
  expect(!matchesBrowserFilter(folderFile,{L"missing",L"",0}),"filename search can hide nonmatching folder");
  View rotated;rotated.rotation=90;rotated.pan(100,0,1000,2000);expect(closeEnough(rotated.cx,.5)&&closeEnough(rotated.cy,.55),"rotated pan");rotated.zoom(2,700,400,1000,800,1000,2000);expect(closeEnough(rotated.cx,.5)&&closeEnough(rotated.cy,.5),"rotated zoom anchor");
  Cache cache(24);auto make=[](size_t bytes){auto p=std::make_shared<Pixels>();p->bgra.resize(bytes);return p;};cache.put(L"a",make(12));cache.put(L"b",make(12));expect(cache.used()==24,"cache bytes");expect(bool(cache.get(L"a")),"cache hit");cache.put(L"c",make(12));expect(!cache.get(L"b")&&cache.get(L"a"),"LRU eviction");cache.put(L"c",make(4));expect(cache.used()==16,"replacement accounting");cache.put(L"huge",make(100));expect(!cache.get(L"huge")&&cache.used()==16,"oversized entry");
  Generation gen;auto old=gen.next();auto next=gen.next();expect(!gen.accepts(old)&&gen.accepts(next),"stale result isolation");expect(supported(L"A.WEBP")&&!supported(L"A.txt"),"extensions");expect(nativePath(L"C:\\测试\\a.png").rfind(L"\\\\?\\",0)==0,"extended path");
  Decoder decoder;auto bad=decoder.read(L"Z:\\image-reader-missing-test.png",1600,0,[]{return false;});expect(bad&&!bad->error.empty(),"missing file handling");expect(!decoder.read(L"anything",1600,0,[]{return true;}),"cancel before I/O");
  if(argc>1){
   auto root=fs::u8path(argv[1]);
   for(auto name:{L"image1.jpg",L"image2.jpg",L"transparent.png",L"static.webp",L"sample.bmp",L"animated.gif",L"animated.webp",L"orientation6.jpg"}){
    auto p=decoder.read((root/name).wstring(),1600,0,[]{return false;});expect(p&&p->error.empty()&&!p->bgra.empty(),"fixture decode");expect(p->width<=1600&&p->height<=1600,"preview dimensions");
    if(std::wstring(name)==L"orientation6.jpg")expect(p->originalW==60&&p->originalH==100,"EXIF orientation");
    if(p->frameCount>1){auto f=decoder.read((root/name).wstring(),1600,1,[]{return false;});expect(f&&f->frame==1&&f->bgra!=p->bgra,"animation advances");auto loop=decoder.read((root/name).wstring(),1600,0,[]{return false;});expect(loop&&loop->bgra==p->bgra,"animation loops");}
    if(std::wstring(name)==L"transparent.png"){bool alpha=false;for(size_t i=0;i<p->bgra.size();i+=4){expect(p->bgra[i]<=p->bgra[i+3]&&p->bgra[i+1]<=p->bgra[i+3]&&p->bgra[i+2]<=p->bgra[i+3],"premultiplied alpha");if(p->bgra[i+3]<255)alpha=true;}expect(alpha,"transparency preserved");}
   }
   auto corrupt=decoder.read((root/L"corrupt.png").wstring(),1600,0,[]{return false;});expect(corrupt&&!corrupt->error.empty(),"corrupt image");
   auto transparentGif=decoder.read((root/L"transparent.gif").wstring(),0,0,[]{return false;});expect(transparentGif->error.empty()&&transparentGif->hasAlpha,"GIF boolean transparency metadata");expect(transparentGif->bgra[3]==0,"GIF transparent canvas background");
   for(int n=1;n<=8;++n){auto a=decoder.read((root/(L"exif"+std::to_wstring(n)+L".jpg")).wstring(),0,0,[]{return false;});auto b=decoder.read((root/(L"exif"+std::to_wstring(n)+L"-reference.png")).wstring(),0,0,[]{return false;});expect(a->width==b->width&&a->height==b->height,"all EXIF dimensions");int difference=0;for(size_t i=0;i<a->bgra.size();++i)difference=std::max(difference,std::abs(int(a->bgra[i])-int(b->bgra[i])));if(difference>12)std::cerr<<"EXIF "<<n<<" max delta "<<difference<<"\n";expect(difference<=12,"all EXIF pixel orientation");}
   for(unsigned n=0;n<8;++n){auto a=decoder.read((root/L"finite.gif").wstring(),0,n,[]{return false;});auto b=decoder.read((root/(L"gif-frame"+std::to_wstring(n)+L".png")).wstring(),0,0,[]{return false;});expect(a->loopCount==2,"finite GIF loops");if(a->bgra!=b->bgra){size_t diff=0;for(size_t j=0;j<a->bgra.size();++j)if(a->bgra[j]!=b->bgra[j]){if(!diff)std::cerr<<"first diff x/y "<<(j/4)%a->width<<","<<(j/4)/a->width<<" channel "<<j%4<<" values "<<int(a->bgra[j])<<","<<int(b->bgra[j])<<"\n";++diff;}std::cerr<<"GIF frame "<<n<<" differing bytes "<<diff<<" first "<<int(a->bgra[0])<<","<<int(b->bgra[0])<<"\n";}expect(a->bgra==b->bgra,"GIF disposal 3 matches reference");}
   auto huge=decoder.read((root/L"wide.png").wstring(),1600,0,[]{return false;});expect(huge&&huge->originalW==20000&&huge->width==1600,"wide preview");auto full=decoder.read((root/L"wide.png").wstring(),0,0,[]{return false;});expect(full&&full->width==20000,"large native decode");
   auto files=directoryImages((root/L"image1.jpg").wstring(),[]{return false;});expect(!files.empty(),"directory scan");expect(directoryImages((root/L"image1.jpg").wstring(),[]{return true;}).empty(),"directory cancellation");
  }
  std::cout<<"PASS: "<<assertions<<" assertions\n";
 }catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<"\n";CoUninitialize();return 1;}
 CoUninitialize();return 0;
}
