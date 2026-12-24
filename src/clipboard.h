#pragma once
#include "core.h"
namespace ir {
enum class CopyKind {Files,Paths};
// Files and directories use the same Windows file-copy clipboard format.
bool copyToClipboard(HWND owner,const std::vector<std::wstring>&paths,CopyKind kind,std::wstring&error);
}
