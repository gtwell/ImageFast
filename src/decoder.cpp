#include "decoder.h"
#include "archive.h"
#include <wincodec.h>
#include <propvarutil.h>
#include <webp/decode.h>
#include <webp/demux.h>
#include <fstream>
#include <stdexcept>
#include <cstring>
namespace ir {
template<class T> struct Com {
 T* p=nullptr;~Com(){if(p)p->Release();} T** out(){if(p)p->Release();p=nullptr;return &p;}T* operator->()const{return p;}
};
static void check(HRESULT hr){if(FAILED(hr))throw std::runtime_error("decode");}
static unsigned metadata(IWICMetadataQueryReader*r,const wchar_t*key,unsigned fallback=0){PROPVARIANT v;PropVariantInit(&v);unsigned n=fallback;if(r&&SUCCEEDED(r->GetMetadataByName(key,&v))){if(v.vt==VT_UI1)n=v.bVal;else if(v.vt==VT_UI2)n=v.uiVal;else if(v.vt==VT_UI4)n=v.ulVal;else if(v.vt==VT_BOOL)n=v.boolVal!=VARIANT_FALSE;}PropVariantClear(&v);return n;}
static void dimensions(unsigned w,unsigned h,unsigned edge,unsigned&dw,unsigned&dh){
 if(!w||!h||w>1000000||h>1000000)throw std::runtime_error("dimensions");
 double ratio=edge?std::min(1.,double(edge)/std::max(w,h)):1.;
 // Bound one decoded surface to 512 MiB; rendering still uses small GPU tiles.
 ratio=std::min(ratio,sqrt((512.*1024*1024)/(double(w)*h*4)));
 dw=std::max(1u,unsigned(w*ratio));dh=std::max(1u,unsigned(h*ratio));
}
static void premultiply(std::vector<uint8_t>&b){for(size_t i=0;i<b.size();i+=4){unsigned a=b[i+3];b[i]=uint8_t((b[i]*a+127)/255);b[i+1]=uint8_t((b[i+1]*a+127)/255);b[i+2]=uint8_t((b[i+2]*a+127)/255);}}
struct Decoder::Impl {
 Com<IWICImagingFactory> factory;
 std::wstring current;
 Com<IWICBitmapDecoder> wic;Com<IWICStream> stream;std::vector<uint8_t> archiveBytes;int64_t stamp=0;uint64_t sourceBytes=0;
 std::vector<uint8_t> compressed,canvas,previous;
 WebPAnimDecoder* webp=nullptr;
 unsigned nextFrame=0,disposal=0,left=0,top=0,fw=0,fh=0,canvasW=0,canvasH=0;
 uint32_t background=0;
 int timestamp=0;
 ~Impl(){if(webp)WebPAnimDecoderDelete(webp);}
 void reset(){current.clear();if(webp){WebPAnimDecoderDelete(webp);webp=nullptr;}wic.out();stream.out();archiveBytes.clear();sourceBytes=0;compressed.clear();canvas.clear();previous.clear();nextFrame=0;timestamp=0;disposal=0;}
};
Decoder::Decoder():impl_(std::make_unique<Impl>()){}
Decoder::~Decoder()=default;
void Decoder::reset(){impl_->reset();}
std::shared_ptr<Pixels> Decoder::read(const std::wstring&path,unsigned edge,unsigned frame,const std::function<bool()>&cancelled){
 auto result=std::make_shared<Pixels>();auto&s=*impl_;
 try {
  if(cancelled())return {};
  std::error_code ec;std::wstring archive,member;bool archived=zipPath(path,archive,member)&&!member.empty();auto backing=archived?archive:path;auto stamp=fs::last_write_time(nativePath(backing),ec).time_since_epoch().count();if(ec)throw std::runtime_error("file");result->fileBytes=archived?s.sourceBytes:fs::file_size(nativePath(path),ec);if(ec)throw std::runtime_error("file");
  if(!s.factory.p)check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(s.factory.out())));
  if(s.current!=path||s.stamp!=stamp){
   s.reset();auto ext=fs::path(path).extension().wstring();std::transform(ext.begin(),ext.end(),ext.begin(),towlower);
   if(archived){
    s.archiveBytes=readZipImage(path,cancelled);if(cancelled())return {};result->fileBytes=s.archiveBytes.size();if(s.archiveBytes.empty())throw ZipError(L"ZIP 内图片为空，无法读取。");
    if(ext==L".webp")s.compressed=std::move(s.archiveBytes);
    else{check(s.factory->CreateStream(s.stream.out()));check(s.stream->InitializeFromMemory(s.archiveBytes.data(),DWORD(s.archiveBytes.size())));check(s.factory->CreateDecoderFromStream(s.stream.p,nullptr,WICDecodeMetadataCacheOnDemand,s.wic.out()));}
   }else if(ext==L".webp"){
    if(result->fileBytes>512ull*1024*1024)throw std::runtime_error("file too big");
    std::ifstream in(fs::path(nativePath(path)),std::ios::binary);s.compressed.resize(size_t(result->fileBytes));if(!in.read(reinterpret_cast<char*>(s.compressed.data()),s.compressed.size()))throw std::runtime_error("read");
   }else check(s.factory->CreateDecoderFromFilename(nativePath(path).c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,s.wic.out()));
   s.current=path;s.stamp=stamp;s.sourceBytes=result->fileBytes;
  }
  if(!s.compressed.empty()){
   WebPBitstreamFeatures feat{};if(WebPGetFeatures(s.compressed.data(),s.compressed.size(),&feat)!=VP8_STATUS_OK)throw std::runtime_error("webp");
   result->originalW=feat.width;result->originalH=feat.height;dimensions(feat.width,feat.height,edge,result->width,result->height);
   if(feat.has_animation){
    if(uint64_t(feat.width)*feat.height*4>512ull*1024*1024)throw std::runtime_error("animation too big");
    if(!s.webp){WebPAnimDecoderOptions o;WebPAnimDecoderOptionsInit(&o);o.color_mode=MODE_BGRA;o.use_threads=1;WebPData d{s.compressed.data(),s.compressed.size()};s.webp=WebPAnimDecoderNew(&d,&o);if(!s.webp)throw std::runtime_error("animation");}
    WebPAnimInfo info{};WebPAnimDecoderGetInfo(s.webp,&info);result->frameCount=info.frame_count;result->loopCount=info.loop_count;frame%=result->frameCount;
    if(frame<s.nextFrame){WebPAnimDecoderReset(s.webp);s.nextFrame=0;s.timestamp=0;}
    uint8_t* buf=nullptr;int stamp=0;unsigned delay=100;
    while(s.nextFrame<=frame){if(cancelled())return {};if(!WebPAnimDecoderGetNext(s.webp,&buf,&stamp))throw std::runtime_error("frame");delay=std::max(10,stamp-s.timestamp);s.timestamp=stamp;++s.nextFrame;}
    result->delay=delay;result->frame=frame;result->bgra.resize(size_t(result->width)*result->height*4);
    for(unsigned y=0;y<result->height;++y)for(unsigned x=0;x<result->width;++x)memcpy(&result->bgra[(size_t(y)*result->width+x)*4],buf+(size_t(uint64_t(y)*feat.height/result->height)*feat.width+uint64_t(x)*feat.width/result->width)*4,4);
   }else{
    WebPDecoderConfig c;if(!WebPInitDecoderConfig(&c))throw std::runtime_error("webp config");c.output.colorspace=MODE_BGRA;c.options.use_threads=1;c.options.use_scaling=result->width!=unsigned(feat.width)||result->height!=unsigned(feat.height);c.options.scaled_width=result->width;c.options.scaled_height=result->height;
    result->bgra.resize(size_t(result->width)*result->height*4);c.output.is_external_memory=1;c.output.u.RGBA.rgba=result->bgra.data();c.output.u.RGBA.stride=result->width*4;c.output.u.RGBA.size=result->bgra.size();auto status=WebPDecode(s.compressed.data(),s.compressed.size(),&c);WebPFreeDecBuffer(&c.output);if(status!=VP8_STATUS_OK)throw std::runtime_error("webp decode");
   }
   premultiply(result->bgra);
  }else{
   UINT count=1;check(s.wic->GetFrameCount(&count));GUID format{};s.wic->GetContainerFormat(&format);bool gif=IsEqualGUID(format,GUID_ContainerFormatGif);if(!gif)count=1;result->frameCount=count;frame%=count;result->frame=frame;
   Com<IWICBitmapFrameDecode> source;check(s.wic->GetFrame(frame,source.out()));UINT w,h;check(source->GetSize(&w,&h));
   if(gif){
    Com<IWICMetadataQueryReader> global; s.wic->GetMetadataQueryReader(global.out());w=metadata(global.p,L"/logscrdesc/Width",w);h=metadata(global.p,L"/logscrdesc/Height",h);
    result->loopCount=1;PROPVARIANT loop;PropVariantInit(&loop);if(global.p&&SUCCEEDED(global->GetMetadataByName(L"/appext/data",&loop))&&loop.vt==(VT_VECTOR|VT_UI1)&&loop.caub.cElems>=4&&loop.caub.pElems[0]>=3&&loop.caub.pElems[1]==1){unsigned repeats=loop.caub.pElems[2]|unsigned(loop.caub.pElems[3])<<8;result->loopCount=repeats?repeats+1:0;}PropVariantClear(&loop);
    if(uint64_t(w)*h*4>512ull*1024*1024)throw std::runtime_error("gif too large");
    if(frame<s.nextFrame||s.canvas.empty()){
     s.background=0;Com<IWICBitmapFrameDecode> first;check(s.wic->GetFrame(0,first.out()));Com<IWICMetadataQueryReader> fm;first->GetMetadataQueryReader(fm.out());
     if(!metadata(fm.p,L"/grctlext/TransparencyFlag")){Com<IWICPalette> palette;if(SUCCEEDED(s.factory->CreatePalette(palette.out()))&&SUCCEEDED(s.wic->CopyPalette(palette.p))){WICColor colors[256]{};UINT actual=0;if(SUCCEEDED(palette->GetColors(256,colors,&actual))){unsigned index=metadata(global.p,L"/logscrdesc/BackgroundColorIndex");if(index<actual)s.background=colors[index];}}}
     s.canvas.assign(size_t(w)*h*4,0);if(s.background)for(size_t i=0;i<s.canvas.size();i+=4)memcpy(s.canvas.data()+i,&s.background,4);s.previous.clear();s.nextFrame=0;s.disposal=0;
    }
    for(unsigned f=s.nextFrame;f<=frame;++f){
     if(cancelled())return {};
     if(s.disposal==2){for(unsigned y=s.top;y<std::min(h,s.top+s.fh);++y)for(unsigned x=s.left;x<std::min(w,s.left+s.fw);++x)memcpy(&s.canvas[(size_t(y)*w+x)*4],&s.background,4);}
     else if(s.disposal==3&&!s.previous.empty())s.canvas=s.previous;
     check(s.wic->GetFrame(f,source.out()));Com<IWICMetadataQueryReader> m;source->GetMetadataQueryReader(m.out());s.left=metadata(m.p,L"/imgdesc/Left");s.top=metadata(m.p,L"/imgdesc/Top");source->GetSize(&s.fw,&s.fh);s.disposal=metadata(m.p,L"/grctlext/Disposal");result->delay=std::max(20u,metadata(m.p,L"/grctlext/Delay",10)*10);if(s.disposal==3)s.previous=s.canvas;else s.previous.clear();
     Com<IWICFormatConverter> conv;check(s.factory->CreateFormatConverter(conv.out()));check(conv->Initialize(source.p,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
     if(uint64_t(s.fw)*s.fh*4>512ull*1024*1024)throw std::runtime_error("gif frame too large");
     std::vector<uint8_t> b(size_t(s.fw)*s.fh*4);check(conv->CopyPixels(nullptr,s.fw*4,UINT(b.size()),b.data()));
     for(unsigned y=0;y<s.fh&&y+s.top<h;++y)for(unsigned x=0;x<s.fw&&x+s.left<w;++x){auto src=&b[(size_t(y)*s.fw+x)*4];if(src[3])memcpy(&s.canvas[(size_t(y+s.top)*w+x+s.left)*4],src,4);}
     s.nextFrame=f+1;
    }
    result->originalW=w;result->originalH=h;dimensions(w,h,edge,result->width,result->height);result->bgra.resize(size_t(result->width)*result->height*4);
    for(unsigned y=0;y<result->height;++y)for(unsigned x=0;x<result->width;++x)memcpy(&result->bgra[(size_t(y)*result->width+x)*4],&s.canvas[(size_t(uint64_t(y)*h/result->height)*w+uint64_t(x)*w/result->width)*4],4);
   }else{
    Com<IWICMetadataQueryReader> meta;source->GetMetadataQueryReader(meta.out());unsigned orientation=metadata(meta.p,L"/app1/ifd/{ushort=274}",metadata(meta.p,L"/ifd/{ushort=274}",1));
    WICBitmapTransformOptions transforms[]={WICBitmapTransformRotate0,WICBitmapTransformRotate0,WICBitmapTransformFlipHorizontal,WICBitmapTransformRotate180,WICBitmapTransformFlipVertical,WICBitmapTransformOptions(WICBitmapTransformRotate270|WICBitmapTransformFlipHorizontal),WICBitmapTransformRotate90,WICBitmapTransformOptions(WICBitmapTransformRotate90|WICBitmapTransformFlipHorizontal),WICBitmapTransformRotate270};
    Com<IWICBitmapFlipRotator> rot;IWICBitmapSource* input=source.p;
    if(orientation>=2&&orientation<=8){check(s.factory->CreateBitmapFlipRotator(rot.out()));check(rot->Initialize(source.p,transforms[orientation]));input=rot.p;check(input->GetSize(&w,&h));}
    result->originalW=w;result->originalH=h;dimensions(w,h,edge,result->width,result->height);
    Com<IWICBitmapScaler> scaler;if(result->width!=w||result->height!=h){check(s.factory->CreateBitmapScaler(scaler.out()));check(scaler->Initialize(input,result->width,result->height,WICBitmapInterpolationModeFant));input=scaler.p;}
    Com<IWICFormatConverter> conv;check(s.factory->CreateFormatConverter(conv.out()));check(conv->Initialize(input,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));result->bgra.resize(size_t(result->width)*result->height*4);check(conv->CopyPixels(nullptr,result->width*4,UINT(result->bgra.size()),result->bgra.data()));
   }
  }
  for(size_t i=3;i<result->bgra.size();i+=4)if(result->bgra[i]!=255){result->hasAlpha=true;break;}
  if(cancelled())return {};
 }catch(const ZipError&error){s.reset();if(cancelled())return {};result->bgra.clear();result->error=error.message;}catch(...){s.reset();result->bgra.clear();result->error=L"无法读取图片：文件损坏、不受支持，或图片超出可用资源。";}
 return result;
}
}
