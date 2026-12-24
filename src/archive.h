#pragma once
#include "core.h"
#include <stdexcept>
namespace ir {
struct ZipEntry {std::wstring path,name;uint64_t size=0,modified=0;unsigned index=0;bool encrypted=false,readable=true;};
struct ZipDirectory {std::vector<ZipEntry> images,files;std::vector<std::wstring> folders;};
ZipDirectory zipDirectory(const std::wstring&,const std::function<bool()>&cancelled);
class ZipError:public std::runtime_error {public:std::wstring message;explicit ZipError(std::wstring text):std::runtime_error("zip"),message(std::move(text)){};};
bool zipFile(const fs::path&);
bool zipPath(const std::wstring&,std::wstring&archive,std::wstring&member);
bool zipMember(const std::wstring&);
std::wstring sourceFile(const std::wstring&);
std::vector<ZipEntry> zipImages(const std::wstring&,const std::function<bool()>&cancelled);
void readZipFileTo(const std::wstring&,const std::function<size_t(uint64_t,const void*,size_t)>&write,const std::function<bool()>&cancelled);
std::vector<uint8_t> readZipImage(const std::wstring&,const std::function<bool()>&cancelled);
}
