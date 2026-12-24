#pragma once
#include "core.h"
namespace ir {
enum class FileSort {Name, Modified, Size, Type, Dimensions};
struct BrowserFile {
 std::wstring path,name,type;
 uint64_t size=0,modified=0;
 unsigned width=0,height=0;
 bool directory=false,image=true;
};
struct BrowserFilter {std::wstring query,type;int shape=0;};
bool matchesBrowserFilter(const BrowserFile&,const BrowserFilter&);
bool browserLess(const BrowserFile&a,const BrowserFile&b,FileSort sort,bool descending);
void sortBrowserFiles(std::vector<BrowserFile>&files,FileSort sort,bool descending);
}
