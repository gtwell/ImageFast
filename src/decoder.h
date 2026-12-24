#pragma once
#include "core.h"
namespace ir {
// Each session is owned by one worker; animated formats retain their compositing state.
class Decoder {
 struct Impl;
 std::unique_ptr<Impl> impl_;
public:
 Decoder();~Decoder();
 void reset();
 std::shared_ptr<Pixels> read(const std::wstring& path,unsigned maxEdge,unsigned frame,const std::function<bool()>& cancelled);
};
}
