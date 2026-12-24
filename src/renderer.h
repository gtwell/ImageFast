#pragma once
#include "core.h"
#include <d2d1.h>
#include <dwrite.h>
#include <map>
namespace ir {
class Renderer {
 HWND hwnd_;ID2D1Factory*factory_=nullptr;IDWriteFactory*write_=nullptr;IDWriteTextFormat*text_=nullptr,*iconText_=nullptr;
 ID2D1HwndRenderTarget*target_=nullptr;ID2D1SolidColorBrush*brush_=nullptr;
 struct Tile {ID2D1Bitmap*bitmap=nullptr;uint64_t tick=0;};
 struct Surface {std::weak_ptr<Pixels> source;std::map<uint64_t,Tile> tiles;};
 std::map<const Pixels*,Surface> surfaces_;uint64_t tick_=0;size_t gpuBytes_=0;
 bool software_=false,light_=false;
 uint32_t color(uint32_t value)const;
 bool create();
public:
 explicit Renderer(HWND hwnd);~Renderer();
 void discard();void resize();bool begin();bool end();
 void setLight(bool value){light_=value;}
 void fill(D2D1_RECT_F rect,uint32_t color,float alpha=1);
 void fillRaw(D2D1_RECT_F rect,uint32_t color,float alpha=1);
 void outline(D2D1_RECT_F rect,uint32_t color,float width=1);
 void outlineRaw(D2D1_RECT_F rect,uint32_t color,float width=1);
 void text(const std::wstring&s,D2D1_RECT_F rect,uint32_t color=0xe1e5ed,float size=13,bool centered=false);
 void textRaw(const std::wstring&s,D2D1_RECT_F rect,uint32_t color=0xe1e5ed,float size=13,bool centered=false);
 void icon(const std::wstring&s,D2D1_RECT_F rect,uint32_t color=0xe1e5ed,float size=17);
 void checker(D2D1_RECT_F rect);
 void imageBackground(const std::shared_ptr<Pixels>&p,View view,D2D1_RECT_F viewport);
 void image(const std::shared_ptr<Pixels>&p,View view,D2D1_RECT_F viewport,float opacity=1,float offsetX=0,float offsetY=0);
 bool software()const{return software_;}
 void forceSoftware(){discard();software_=true;}
};
}
