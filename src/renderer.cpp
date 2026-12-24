#include "renderer.h"
namespace ir {
template<class T>static void release(T*&p){if(p){p->Release();p=nullptr;}}
Renderer::Renderer(HWND hwnd):hwnd_(hwnd){D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&factory_);DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(&write_));if(write_){write_->CreateTextFormat(L"Microsoft YaHei UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,13,L"zh-cn",&text_);write_->CreateTextFormat(L"Segoe MDL2 Assets",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,17,L"en-us",&iconText_);}}
Renderer::~Renderer(){discard();release(iconText_);release(text_);release(write_);release(factory_);}
uint32_t Renderer::color(uint32_t value)const{
 if(!light_)return value;
 int red=(value>>16)&255,green=(value>>8)&255,blue=value&255;
 int luminance=(red*54+green*183+blue*19)/256;
 // A muted light palette reduces glare while keeping the original accent hue.
 auto channel=[&](int component){double result;if(luminance<128)result=235-luminance*.18+(component-luminance)*.18;else result=72+(255-luminance)*.15+(component-luminance)*.20;return std::clamp(int(result),0,255);};
 return uint32_t(channel(red)<<16|channel(green)<<8|channel(blue));
}
void Renderer::discard(){for(auto&[_,s]:surfaces_)for(auto&[__,t]:s.tiles)release(t.bitmap);surfaces_.clear();gpuBytes_=0;release(brush_);release(target_);}
bool Renderer::create(){if(target_)return true;if(!factory_)return false;RECT r;GetClientRect(hwnd_,&r);auto props=D2D1::RenderTargetProperties(software_?D2D1_RENDER_TARGET_TYPE_SOFTWARE:D2D1_RENDER_TARGET_TYPE_HARDWARE);props.dpiX=props.dpiY=96;HRESULT hr=factory_->CreateHwndRenderTarget(props,D2D1::HwndRenderTargetProperties(hwnd_,D2D1::SizeU(std::max(1L,r.right),std::max(1L,r.bottom)),D2D1_PRESENT_OPTIONS_IMMEDIATELY),&target_);if(FAILED(hr)&&!software_){software_=true;return create();}if(FAILED(hr))return false;hr=target_->CreateSolidColorBrush(D2D1::ColorF(0xffffff),&brush_);if(FAILED(hr)){discard();return false;}return true;}
void Renderer::resize(){if(target_){RECT r;GetClientRect(hwnd_,&r);if(FAILED(target_->Resize(D2D1::SizeU(std::max(1L,r.right),std::max(1L,r.bottom)))))discard();}}
bool Renderer::begin(){if(!create())return false;++tick_;target_->BeginDraw();target_->SetTransform(D2D1::Matrix3x2F::Identity());target_->Clear(D2D1::ColorF(color(0x15181f)));return true;}
bool Renderer::end(){HRESULT hr=target_->EndDraw();if(FAILED(hr)){discard();return false;}for(auto it=surfaces_.begin();it!=surfaces_.end();){if(it->second.source.expired()){for(auto&[_,t]:it->second.tiles){auto z=t.bitmap->GetPixelSize();gpuBytes_-=size_t(z.width)*z.height*4;release(t.bitmap);}it=surfaces_.erase(it);}else ++it;}return true;}
void Renderer::fill(D2D1_RECT_F r,uint32_t c,float alpha){brush_->SetColor(D2D1::ColorF(color(c),alpha));target_->FillRectangle(r,brush_);}
void Renderer::fillRaw(D2D1_RECT_F r,uint32_t c,float alpha){brush_->SetColor(D2D1::ColorF(c,alpha));target_->FillRectangle(r,brush_);}
void Renderer::outline(D2D1_RECT_F r,uint32_t c,float width){brush_->SetColor(D2D1::ColorF(color(c)));target_->DrawRectangle(r,brush_,width);}
void Renderer::outlineRaw(D2D1_RECT_F r,uint32_t c,float width){brush_->SetColor(D2D1::ColorF(c));target_->DrawRectangle(r,brush_,width);}
void Renderer::text(const std::wstring&s,D2D1_RECT_F r,uint32_t c,float size,bool centered){if(!text_)return;IDWriteTextLayout*layout=nullptr;if(SUCCEEDED(write_->CreateTextLayout(s.c_str(),UINT32(s.size()),text_,std::max(1.f,r.right-r.left),std::max(1.f,r.bottom-r.top),&layout))){layout->SetFontSize(size,{0,UINT32(s.size())});layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);if(centered){layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);}brush_->SetColor(D2D1::ColorF(color(c)));target_->DrawTextLayout(D2D1::Point2F(r.left,r.top),layout,brush_,D2D1_DRAW_TEXT_OPTIONS_CLIP);layout->Release();}}
void Renderer::textRaw(const std::wstring&s,D2D1_RECT_F r,uint32_t c,float size,bool centered){if(!text_)return;IDWriteTextLayout*layout=nullptr;if(SUCCEEDED(write_->CreateTextLayout(s.c_str(),UINT32(s.size()),text_,std::max(1.f,r.right-r.left),std::max(1.f,r.bottom-r.top),&layout))){layout->SetFontSize(size,{0,UINT32(s.size())});layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);if(centered){layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);}brush_->SetColor(D2D1::ColorF(c));target_->DrawTextLayout(D2D1::Point2F(r.left,r.top),layout,brush_,D2D1_DRAW_TEXT_OPTIONS_CLIP);layout->Release();}}
void Renderer::icon(const std::wstring&s,D2D1_RECT_F r,uint32_t c,float size){if(!iconText_)return;IDWriteTextLayout*layout=nullptr;if(SUCCEEDED(write_->CreateTextLayout(s.c_str(),UINT32(s.size()),iconText_,std::max(1.f,r.right-r.left),std::max(1.f,r.bottom-r.top),&layout))){layout->SetFontSize(size,{0,UINT32(s.size())});layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);brush_->SetColor(D2D1::ColorF(color(c)));target_->DrawTextLayout(D2D1::Point2F(r.left,r.top),layout,brush_,D2D1_DRAW_TEXT_OPTIONS_CLIP);layout->Release();}}
void Renderer::checker(D2D1_RECT_F r){fill(r,0x262a32);const float n=16;for(float y=r.top;y<r.bottom;y+=n)for(float x=r.left;x<r.right;x+=n)if((int((x-r.left)/n)+int((y-r.top)/n))%2)fill(D2D1::RectF(x,y,std::min(x+n,r.right),std::min(y+n,r.bottom)),0x30353e);}
void Renderer::imageBackground(const std::shared_ptr<Pixels>&p,View v,D2D1_RECT_F r){
 if(!p||!p->hasAlpha||p->bgra.empty())return;double a=v.rotation*3.141592653589793/180;
 double dx=(.5-v.cx)*p->originalW*v.scale,dy=(.5-v.cy)*p->originalH*v.scale,cx=(r.left+r.right)/2+dx*cos(a)-dy*sin(a),cy=(r.top+r.bottom)/2+dx*sin(a)+dy*cos(a);
 double w=(v.rotation%180?p->originalH:p->originalW)*v.scale,h=(v.rotation%180?p->originalW:p->originalH)*v.scale;
 auto clip=D2D1::RectF(std::max(r.left,float(cx-w/2)),std::max(r.top,float(cy-h/2)),std::min(r.right,float(cx+w/2)),std::min(r.bottom,float(cy+h/2)));if(clip.right>clip.left&&clip.bottom>clip.top)checker(clip);
}
void Renderer::image(const std::shared_ptr<Pixels>&p,View v,D2D1_RECT_F r,float opacity,float ox,float oy){
 if(!p||p->bgra.empty())return;
 auto&surface=surfaces_[p.get()];if(surface.source.expired()&&!surface.tiles.empty()){for(auto&[_,t]:surface.tiles){auto z=t.bitmap->GetPixelSize();gpuBytes_-=size_t(z.width)*z.height*4;release(t.bitmap);}surface.tiles.clear();}surface.source=p;
 // Tiles are uploaded only when visible, bounded to 128 MiB across all surfaces.
 unsigned tile=std::min(1024u,target_->GetMaximumBitmapSize());if(!tile)return;
 float sx=float(double(p->originalW)/p->width*v.scale),sy=float(double(p->originalH)/p->height*v.scale);
 auto matrix=D2D1::Matrix3x2F::Translation(float(-v.cx*p->width),float(-v.cy*p->height))*D2D1::Matrix3x2F::Scale(sx,sy)*D2D1::Matrix3x2F::Rotation(float(v.rotation))*D2D1::Matrix3x2F::Translation((r.left+r.right)/2+ox,(r.top+r.bottom)/2+oy);
 auto inverse=matrix;if(!inverse.Invert())return;D2D1_POINT_2F corners[]={inverse.TransformPoint(D2D1::Point2F(r.left,r.top)),inverse.TransformPoint(D2D1::Point2F(r.right,r.top)),inverse.TransformPoint(D2D1::Point2F(r.left,r.bottom)),inverse.TransformPoint(D2D1::Point2F(r.right,r.bottom))};
 float minX=corners[0].x,maxX=minX,minY=corners[0].y,maxY=minY;for(auto c:corners){minX=std::min(minX,c.x);maxX=std::max(maxX,c.x);minY=std::min(minY,c.y);maxY=std::max(maxY,c.y);}
 int x0=std::max(0,int(floor(minX/tile))),y0=std::max(0,int(floor(minY/tile))),x1=std::min(int((p->width-1)/tile),int(floor(maxX/tile))),y1=std::min(int((p->height-1)/tile),int(floor(maxY/tile)));
 target_->PushAxisAlignedClip(r,D2D1_ANTIALIAS_MODE_ALIASED);target_->SetTransform(matrix);
 for(int ty=y0;ty<=y1;++ty)for(int tx=x0;tx<=x1;++tx){
  uint64_t key=(uint64_t(ty)<<32)|unsigned(tx);auto&t=surface.tiles[key];unsigned x=tx*tile,y=ty*tile,w=std::min(tile,p->width-x),h=std::min(tile,p->height-y);
  if(!t.bitmap){
   if(gpuBytes_+size_t(w)*h*4>128ull*1024*1024){for(auto&[_,s]:surfaces_)for(auto it=s.tiles.begin();it!=s.tiles.end();){if(it->second.bitmap&&it->second.tick+1<tick_){auto z=it->second.bitmap->GetPixelSize();gpuBytes_-=size_t(z.width)*z.height*4;release(it->second.bitmap);it=s.tiles.erase(it);}else ++it;}}
   HRESULT hr=target_->CreateBitmap(D2D1::SizeU(w,h),p->bgra.data()+(size_t(y)*p->width+x)*4,p->width*4,D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&t.bitmap);if(FAILED(hr))continue;gpuBytes_+=size_t(w)*h*4;
  }
  t.tick=tick_;target_->DrawBitmap(t.bitmap,D2D1::RectF(float(x),float(y),float(x+w),float(y+h)),opacity,v.scale>=4?D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR:D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
 }
 target_->SetTransform(D2D1::Matrix3x2F::Identity());target_->PopAxisAlignedClip();
}
}
