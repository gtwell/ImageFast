#pragma once
#include "archive.h"
namespace ir {
// Create a private temporary copy of only the requested ZIP member.
std::wstring prepareExternalZipFile(const std::wstring&,const std::function<bool()>&cancelled);
// Call after the extraction worker stops; locked files are retried on startup.
void cleanupExternalZipFiles(bool releaseActive=false);
bool launchExternalFile(HWND owner,const std::wstring&,std::wstring&error);
}
