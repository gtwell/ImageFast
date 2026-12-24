#include "browser_model.h"
#include <shlwapi.h>
namespace ir {
bool matchesBrowserFilter(const BrowserFile&f,const BrowserFilter&filter){
 if(!filter.query.empty()&&!StrStrIW(f.name.c_str(),filter.query.c_str()))return false;
 if(f.directory)return true;
 if(!filter.type.empty()){
  bool jpeg=CompareStringOrdinal(filter.type.c_str(),-1,L".JPG",-1,TRUE)==CSTR_EQUAL;
  if(CompareStringOrdinal(f.type.c_str(),-1,filter.type.c_str(),-1,TRUE)!=CSTR_EQUAL&&!(jpeg&&CompareStringOrdinal(f.type.c_str(),-1,L".JPEG",-1,TRUE)==CSTR_EQUAL))return false;
 }
 if(filter.shape){if(!f.width||!f.height)return false;if(filter.shape==1&&f.width<=f.height)return false;if(filter.shape==2&&f.width>=f.height)return false;if(filter.shape==3&&f.width!=f.height)return false;}
 return true;
}
bool browserLess(const BrowserFile&a,const BrowserFile&b,FileSort sort,bool descending){
 if(a.directory!=b.directory)return a.directory;
 int order=0;
 auto numeric=[&](uint64_t x,uint64_t y){order=x<y?-1:x>y?1:0;};
 switch(sort){
 case FileSort::Modified:numeric(a.modified,b.modified);break;
 case FileSort::Size:numeric(a.size,b.size);break;
 case FileSort::Type:if(a.type!=b.type)order=naturalLess(a.type,b.type)?-1:1;break;
 case FileSort::Dimensions:numeric(uint64_t(a.width)*a.height,uint64_t(b.width)*b.height);if(!order)numeric(a.width,b.width);break;
 default:break;
 }
 if(!order&&a.name!=b.name)order=naturalLess(a.name,b.name)?-1:1;
 if(!order&&a.path!=b.path)order=a.path<b.path?-1:1;
 return descending?order>0:order<0;
}
void sortBrowserFiles(std::vector<BrowserFile>&files,FileSort sort,bool descending){std::sort(files.begin(),files.end(),[&](const auto&a,const auto&b){return browserLess(a,b,sort,descending);});}
}
