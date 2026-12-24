#include "loader.h"
#include "renderer.h"
#include "browser.h"
#include <windowsx.h>
#include <commctrl.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <array>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <chrono>
#include <cwctype>
using namespace ir;
using Clock=std::chrono::steady_clock;
static const auto processStart=Clock::now();
static double elapsed(){
 static const double startupOffset=[] {FILETIME created{},exit{},kernel{},user{},now{};GetProcessTimes(GetCurrentProcess(),&created,&exit,&kernel,&user);GetSystemTimePreciseAsFileTime(&now);ULARGE_INTEGER a{},b{};a.LowPart=now.dwLowDateTime;a.HighPart=now.dwHighDateTime;b.LowPart=created.dwLowDateTime;b.HighPart=created.dwHighDateTime;return double(a.QuadPart-b.QuadPart)/10000.-std::chrono::duration<double,std::milli>(Clock::now()-processStart).count();}();
 return startupOffset+std::chrono::duration<double,std::milli>(Clock::now()-processStart).count();
}
static bool systemLightTheme(){DWORD value=0,size=sizeof(value);return RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&value,&size)==ERROR_SUCCESS&&value!=0;}
enum Command {Open=100,Add,Prev,Next,Fit,Actual,Rotate,Full,Side,Overlay,Flicker,Sync,PairA,PairB,Alpha,Interval,Play,Swap,Replace,Remove,Info,Browse,Theme,FolderCompare,NavLink,RenameFile,RecycleFile,CopyFiles,CopyPaths};
struct Slot {
 std::wstring path,error;std::shared_ptr<Pixels> pixels;
 std::shared_ptr<Generation> generation=std::make_shared<Generation>();
 View view;bool refining=false,pending=false;unsigned edge=1600,loops=0;ULONGLONG due=0;
 std::array<View,3> savedViews{};std::array<bool,3> savedViewValid{};
 bool cached=false;
};
class App {
 struct FolderPrompt {App*app=nullptr;HWND window=nullptr,left=nullptr,right=nullptr;std::wstring leftPath,rightPath;bool accepted=false;};
 HWND window_=nullptr,themeTip_=nullptr;HANDLE frameTimer_=nullptr;std::unique_ptr<Renderer> renderer_;std::unique_ptr<Loader> loader_;
 std::unique_ptr<Browser> browser_;bool browsing_=false;
 std::vector<Slot> slots_;std::vector<std::wstring> directory_;std::shared_ptr<Generation> directoryGeneration_=std::make_shared<Generation>();
 std::array<std::vector<std::wstring>,2> folderDirectories_;std::array<std::wstring,2> folderPaths_;std::array<int,2> folderIndices_{0,0};
 std::array<std::shared_ptr<Generation>,2> folderGenerations_{std::make_shared<Generation>(),std::make_shared<Generation>()};std::array<bool,2> folderScansReady_{false,false};
 std::map<int,HWND> controls_;HFONT font_=nullptr,iconFont_=nullptr;HBRUSH background_=CreateSolidBrush(RGB(31,35,44));
 int selected_=0,mode_=0,pairA_=0,pairB_=1,alpha_=50,interval_=500,wheelDelta_=0,wheelSide_=-1;bool sync_=true,playing_=true,alternate_=false,fullscreen_=false,fullscreenReturnsToBrowser_=false,dragging_=false,aligning_=false,light_=false,folderCompare_=false,folderNavLinked_=true;
 POINT last_{};WINDOWPLACEMENT placement_{sizeof(WINDOWPLACEMENT)};float dpi_=1,offsetX_=0,offsetY_=0;ULONGLONG nextAlternate_=0;
 std::wstring ini_,notice_;ULONGLONG noticeUntil_=0;std::vector<std::wstring> initial_;
 std::wstring benchReport_;double interactive_=0,firstPaint_=0,switchStart_=0,switchMs_=0;int benchPhase_=0,benchFrames_=0;std::vector<double> renderTimes_;ULONGLONG benchDue_=0;bool benchSwitchRequested_=false,forceViewer_=false;
 std::vector<double> frameIntervals_;double lastBenchPaint_=0;
 float width_=1100,height_=760;
 float u(float v)const{return v*dpi_;}
 bool compare()const{return slots_.size()>1;}
 bool immersive()const{return fullscreen_&&!browsing_;}
 int toolbarExtra()const{return width_/dpi_<810?40:0;}
 bool showBrowserTray()const{return browser_&&(browsing_||!browser_->trayEmpty());}
 int browserReserve()const{return showBrowserTray()?browser_->trayHeight()+(browsing_?18:64):62;}
 bool compactCompare()const{return width_/dpi_<940&&mode_!=0;}
 D2D1_RECT_F canvas()const{if(immersive())return D2D1::RectF(0,0,width_,height_);return D2D1::RectF(u(browser_?274.f:12.f),u(float((compare()?98:56)+toolbarExtra()+(compare()&&compactCompare()?36:0))),width_-u(12),height_-u(float(browserReserve())));}
 D2D1_RECT_F pane(int i)const{
  auto r=canvas();if(!compare()||mode_!=0)return r;float gap=u(immersive()?2.f:4.f),height=(r.bottom-r.top-gap*(slots_.size()>2))/float(slots_.size()>2?2:1),label=u(immersive()?22.f:26.f),desired[2]={0,0};
  for(size_t n=0;n<slots_.size();++n){auto p=slots_[n].pixels;double aspect=1;if(p&&p->originalW&&p->originalH){bool rotated=slots_[n].view.rotation%180!=0;aspect=double(rotated?p->originalH:p->originalW)/double(rotated?p->originalW:p->originalH);}desired[n%2]=std::max(desired[n%2],float(aspect*std::max(1.f,height-label)));}
  float available=r.right-r.left-gap;if(desired[0]<=0)desired[0]=available/2;if(desired[1]<=0)desired[1]=available/2;float total=desired[0]+desired[1];if(total>available){float scale=available/total;desired[0]*=scale;desired[1]*=scale;total=available;}float left=r.left+(available-total)/2;
  int column=i%2,row=i/2;float x=left+(column?desired[0]+gap:0),y=r.top+row*(height+gap);return D2D1::RectF(x,y,x+desired[column],y+height);
 }
 D2D1_RECT_F imageArea(int i)const{auto r=pane(i);if(immersive()&&!compare())return r;r.top+=u(immersive()?22.f:30.f);r.left+=immersive()?0:1;r.right-=immersive()?0:1;r.bottom-=immersive()?0:1;return r;}
 void redraw(){InvalidateRect(window_,nullptr,FALSE);}
 void notify(const std::wstring&s){notice_=s;noticeUntil_=GetTickCount64()+4500;redraw();}
 void applyTheme(){
  if(renderer_)renderer_->setLight(light_);if(browser_)browser_->setLight(light_);
  if(background_)DeleteObject(background_);background_=CreateSolidBrush(light_?RGB(225,229,235):RGB(31,35,44));
  if(controls_.count(Theme))SetWindowTextW(controls_[Theme],light_?L"切换到深色主题":L"切换到浅色主题");BOOL dark=!light_;if(FAILED(DwmSetWindowAttribute(window_,20,&dark,sizeof(dark))))DwmSetWindowAttribute(window_,19,&dark,sizeof(dark));COLORREF caption=light_?RGB(225,229,235):RGB(31,35,44),captionText=light_?RGB(43,52,65):RGB(226,233,243);DwmSetWindowAttribute(window_,35,&caption,sizeof(caption));DwmSetWindowAttribute(window_,36,&captionText,sizeof(captionText));
  RedrawWindow(window_,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);layout();
 }
 void button(int id,const wchar_t*label){controls_[id]=CreateWindowW(L"BUTTON",label,WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|BS_OWNERDRAW,0,0,1,1,window_,reinterpret_cast<HMENU>(INT_PTR(id)),nullptr,nullptr);}
 void setControl(int id,int x,int y,int w,int h,bool visible=true){auto hWnd=controls_[id];ShowWindow(hWnd,visible?SW_SHOW:SW_HIDE);MoveWindow(hWnd,int(u(float(x))),int(u(float(y))),int(u(float(w))),int(u(float(h))),TRUE);}
 void layout(){
  RECT r;GetClientRect(window_,&r);width_=float(r.right);height_=float(r.bottom);if(renderer_)renderer_->resize();
  ShowWindow(controls_[Browse],SW_HIDE);
  ShowWindow(controls_[FolderCompare],SW_HIDE);ShowWindow(controls_[NavLink],SW_HIDE);
  const int ids[]={Open,Add,Prev,Next,Fit,Actual,Rotate,Full,Side,Overlay,Flicker};const int sizes[]={76,110,40,40,80,58,62,62,64,64,64};int x=12;
  int row=12;for(int i=0;i<11;++i){bool visible=!browsing_&&ids[i]!=Prev&&ids[i]!=Next&&(compare()?(ids[i]!=Add&&ids[i]!=Open):(ids[i]!=Side&&ids[i]!=Overlay&&ids[i]!=Flicker&&ids[i]!=Add))&&!(folderCompare_&&(ids[i]==Side||ids[i]==Overlay||ids[i]==Flicker));if(!visible){ShowWindow(controls_[ids[i]],SW_HIDE);continue;}if(x+sizes[i]>width_/dpi_-58){x=12;row+=40;}setControl(ids[i],x,row,sizes[i],32);x+=sizes[i]+6;}
  int cy=56+toolbarExtra();bool compact=compactCompare();int sy=cy+(compact?36:0);
  setControl(Sync,12,cy,104,28,compare());setControl(PairA,122,cy,126,200,compare()&&mode_!=0);setControl(PairB,258,cy,126,200,compare()&&mode_!=0);
  setControl(Alpha,compact?76:436,sy,180,28,compare()&&mode_==1);setControl(Interval,compact?76:436,sy,180,28,compare()&&mode_==2);
  setControl(Play,compact?264:624,sy,64,28,compare()&&mode_==2);setControl(Swap,compact?334:694,sy,64,28,compare()&&mode_==2);
  setControl(Replace,mode_?(compact?406:766):128,mode_?sy:cy,80,28,compare()&&!folderCompare_);setControl(Remove,mode_?(compact?492:852):214,mode_?sy:cy,64,28,compare()&&!folderCompare_);
  int logicalWidth=int(width_/dpi_);setControl(Theme,std::max(12,logicalWidth-48),12,36,32);if(browsing_){setControl(Open,12,12,76,28);setControl(FolderCompare,94,12,92,28);}
  if(folderCompare_)setControl(NavLink,std::max(12,logicalWidth/2-18),12,36,30);
  if(browsing_)for(int id:{Sync,PairA,PairB,Alpha,Interval,Play,Swap,Replace,Remove})ShowWindow(controls_[id],SW_HIDE);
  if(browser_&&!immersive()){ShowWindow(browser_->window(),SW_SHOW);bool trayVisible=showBrowserTray();ShowWindow(browser_->trayWindow(),trayVisible?SW_SHOW:SW_HIDE);int y=browsing_?int(u(12)):int(canvas().top),reserve=browserReserve();browser_->resize(int(u(12)),y,browsing_?int(width_-u(24)):int(u(250)),std::max(1,int(height_-u(float(reserve)))-y),dpi_);if(trayVisible){int trayHeight=browser_->trayHeight(),trayBottom=browsing_?12:58;browser_->resizeTray(int(u(12)),int(height_-u(float(trayHeight+trayBottom))),int(width_-u(24)),int(u(float(trayHeight))));}}else if(browser_){ShowWindow(browser_->window(),SW_HIDE);ShowWindow(browser_->trayWindow(),SW_HIDE);}
  if(immersive()){for(auto&[_,control]:controls_)ShowWindow(control,SW_HIDE);if(folderCompare_){ShowWindow(controls_[NavLink],SW_SHOW);SetWindowPos(controls_[NavLink],HWND_TOPMOST,int(width_/2-u(18)),int(u(8)),int(u(36)),int(u(30)),SWP_NOACTIVATE);}}
  else{SetWindowPos(controls_[Theme],HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);if(browsing_){for(int id:{FolderCompare,Open}){SetWindowPos(controls_[id],HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);RedrawWindow(controls_[id],nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);}}}
  for(auto&[_,h]:controls_)SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(font_),TRUE);
  refit();redraw();
 }
 void pairControls(){
  pairA_=std::clamp(pairA_,0,std::max(0,int(slots_.size())-1));pairB_=std::clamp(pairB_,0,std::max(0,int(slots_.size())-1));if(pairA_==pairB_&&slots_.size()>1)pairB_=(pairA_+1)%int(slots_.size());
  for(int id:{PairA,PairB}){SendMessageW(controls_[id],CB_RESETCONTENT,0,0);for(size_t i=0;i<slots_.size();++i){auto label=std::to_wstring(i+1)+L" · "+fs::path(slots_[i].path).filename().wstring();SendMessageW(controls_[id],CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));}SendMessageW(controls_[id],CB_SETCURSEL,id==PairA?pairA_:pairB_,0);}
 }
 double fitScale(int i)const{
  auto&p=slots_[i].pixels;if(!p||!p->originalW||!p->originalH)return 1;auto r=imageArea(i);bool rotated=slots_[i].view.rotation%180!=0;double w=rotated?p->originalH:p->originalW,h=rotated?p->originalW:p->originalH;return std::max(.005,std::min({1.,(r.right-r.left)/w,(r.bottom-r.top)/h}));
 }
 void refit(){
  double common=1;bool has=false;for(size_t i=0;i<slots_.size();++i)if(slots_[i].pixels&&(mode_==0||int(i)==pairA_||int(i)==pairB_)){common=std::min(common,fitScale(int(i)));has=true;}
  for(size_t i=0;i<slots_.size();++i)if(slots_[i].view.fitted){auto&v=slots_[i].view;v.scale=(compare()&&(sync_||mode_!=0)&&has)?common:fitScale(int(i));v.cx=v.cy=.5;}
 }
 void synchronize(){if(slots_.empty())return;if(compare()&&(sync_||mode_!=0)){auto v=slots_[selected_].view;for(auto&s:slots_)s.view=v;}refine();}
 void refine(){for(size_t i=0;i<slots_.size();++i){auto&s=slots_[i];if(s.pixels&&!s.pending&&!s.refining&&s.edge&&s.pixels->originalW&&s.view.scale>double(s.pixels->width)/s.pixels->originalW*1.05){s.refining=true;s.pending=true;unsigned edge=s.view.scale>=1?0:unsigned(std::ceil(std::max(s.pixels->originalW,s.pixels->originalH)*s.view.scale*1.5));loader_->image(int(i),s.generation,s.path,edge,compare()?0:s.pixels->frame);}}}
 void beginSlot(int i,const std::wstring&path){auto&s=slots_[i];s.generation->next();s.path=absolutePath(path);s.error.clear();s.pixels.reset();s.view=View{};s.savedViewValid.fill(false);s.pending=true;s.refining=false;s.edge=1600;s.loops=0;loader_->image(i,s.generation,s.path);}
 void invalidateDirectory(){directoryGeneration_->next();directory_.clear();if(slots_.size()==1)loader_->scan(directoryGeneration_,slots_[0].path);}
 void openPaths(const std::vector<std::wstring>&paths,bool append=false,bool replace=false){
  if(paths.empty())return;
  folderCompare_=false;for(auto&generation:folderGenerations_)generation->next();folderScansReady_={false,false};
  if(!replace)fullscreenReturnsToBrowser_=false;
  browsing_=false;if(browser_)browser_->dock(true);
  if(replace&&!slots_.empty()){beginSlot(selected_,paths.front());if(browser_&&slots_.size()==1)browser_->follow(slots_[0].path);pairControls();invalidateDirectory();layout();return;}
  if(!append){for(auto&s:slots_)s.generation->next();slots_.clear();selected_=0;offsetX_=offsetY_=0;pairA_=0;pairB_=1;}
  bool wasCompare=compare();size_t available=4-slots_.size();if(paths.size()>available)notify(L"最多同时对比 4 张图片，多余图片未加入。");
  for(size_t i=0;i<std::min(available,paths.size());++i){slots_.emplace_back();beginSlot(int(slots_.size())-1,paths[i]);}
  if(!wasCompare&&compare()){for(size_t i=0;i<slots_.size();++i){auto&s=slots_[i];s.generation->next();if(s.pending||(s.pixels&&s.pixels->frame)){s.pending=true;loader_->image(int(i),s.generation,s.path,s.edge,0);}}}
  if(browser_&&slots_.size()==1)browser_->follow(slots_[0].path);invalidateDirectory();pairControls();layout();
 }
 void showSingleBrowser(const std::wstring&path,bool preserveBrowserView=false){
  if(path.empty())return;
  for(auto&s:slots_)s.generation->next();slots_.clear();selected_=0;directoryGeneration_->next();directory_.clear();
  folderCompare_=false;for(auto&generation:folderGenerations_)generation->next();folderScansReady_={false,false};fullscreenReturnsToBrowser_=false;
  if(fullscreen_)fullscreen();ensureBrowser();browsing_=true;if(browser_){browser_->dock(false);if(zipFile(path))browser_->viewArchive(path);else if(preserveBrowserView)browser_->follow(path);else browser_->viewSingle(path);}layout();
 }
 void openDialog(bool append,bool replace=false){
  IFileOpenDialog*d=nullptr;if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&d)))){notify(L"无法打开文件选择器。");return;}
  DWORD opts;d->GetOptions(&opts);d->SetOptions(opts|FOS_FORCEFILESYSTEM|FOS_FILEMUSTEXIST|(replace?0:FOS_ALLOWMULTISELECT));COMDLG_FILTERSPEC types[]={{replace?L"图片":L"图片和 ZIP 压缩包",replace?L"*.jpg;*.jpeg;*.png;*.bmp;*.webp;*.gif":L"*.jpg;*.jpeg;*.png;*.bmp;*.webp;*.gif;*.zip"},{L"所有文件",L"*.*"}};d->SetFileTypes(2,types);d->SetTitle(replace?L"替换当前图片":append?L"添加对比图片（可来自任意文件夹）":L"打开图片或 ZIP 压缩包");
  std::vector<std::wstring> paths;if(SUCCEEDED(d->Show(window_))){IShellItemArray*items=nullptr;if(SUCCEEDED(d->GetResults(&items))){DWORD n=0;items->GetCount(&n);for(DWORD i=0;i<n;++i){IShellItem*item=nullptr;if(SUCCEEDED(items->GetItemAt(i,&item))){PWSTR p=nullptr;if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&p))){paths.emplace_back(p);CoTaskMemFree(p);}item->Release();}}items->Release();}}d->Release();if(paths.empty())return;if(!replace&&(append||paths.size()>1)){ensureBrowser();if(browser_){browser_->stage(paths);if(!browsing_)toggleBrowser();}}else if(replace)openPaths(paths,false,true);else showSingleBrowser(paths.front());
 }
 std::wstring folderDialog(const wchar_t*title,HWND owner=nullptr){
  IFileOpenDialog*d=nullptr;if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&d)))){notify(L"无法打开文件夹选择器。");return {};}
  DWORD options=0;d->GetOptions(&options);d->SetOptions(options|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);d->SetTitle(title);std::wstring path;
  if(SUCCEEDED(d->Show(owner?owner:window_))){IShellItem*item=nullptr;if(SUCCEEDED(d->GetResult(&item))){PWSTR value=nullptr;if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&value))){path=value;CoTaskMemFree(value);}item->Release();}}d->Release();return path;
 }
 void startFolderCompare(const std::wstring&left,const std::wstring&right){
  if(left.empty()||right.empty())return;for(auto&s:slots_)s.generation->next();slots_.clear();folderCompare_=true;folderPaths_={absolutePath(left),absolutePath(right)};folderIndices_={0,0};folderScansReady_={false,false};browsing_=false;if(browser_)browser_->dock(true);
  for(int i=0;i<2;++i){folderDirectories_[i].clear();folderGenerations_[i]->next();loader_->scan(folderGenerations_[i],(fs::path(folderPaths_[i])/L".imagefast-folder-scan").wstring());}
  if(!fullscreen_)fullscreen();else layout();
 }
 static std::wstring editText(HWND edit){int length=GetWindowTextLengthW(edit);std::wstring value(size_t(length)+1,0);GetWindowTextW(edit,value.data(),length+1);value.resize(length);while(!value.empty()&&iswspace(value.front()))value.erase(value.begin());while(!value.empty()&&iswspace(value.back()))value.pop_back();if(value.size()>1&&value.front()==L'"'&&value.back()==L'"')value=value.substr(1,value.size()-2);return value;}
 static LRESULT CALLBACK folderPromptProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){auto*p=reinterpret_cast<FolderPrompt*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));if(msg==WM_NCCREATE){p=static_cast<FolderPrompt*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);p->window=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));}if(!p)return DefWindowProcW(hwnd,msg,wp,lp);auto app=p->app;switch(msg){
  case WM_CREATE:{float scale=float(GetDpiForWindow(hwnd))/96;auto px=[scale](int value){return int(value*scale);};auto add=[&](const wchar_t*cls,const wchar_t*text,DWORD style,int id,int x,int y,int w,int h){HWND child=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,px(x),px(y),px(w),px(h),hwnd,reinterpret_cast<HMENU>(INT_PTR(id)),nullptr,nullptr);SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(app->font_),TRUE);return child;};add(L"STATIC",L"左侧文件夹",SS_LEFT,0,18,18,100,24);p->left=add(L"EDIT",p->leftPath.c_str(),WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL,1001,18,43,560,30);add(L"BUTTON",L"浏览…",WS_TABSTOP|BS_OWNERDRAW,1003,586,43,76,30);add(L"STATIC",L"右侧文件夹",SS_LEFT,0,18,83,100,24);p->right=add(L"EDIT",p->rightPath.c_str(),WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL,1002,18,108,560,30);add(L"BUTTON",L"浏览…",WS_TABSTOP|BS_OWNERDRAW,1004,586,108,76,30);add(L"STATIC",L"可直接粘贴完整路径，也可以点击“浏览…”。",SS_LEFT,0,18,148,420,24);add(L"BUTTON",L"开始对比",WS_TABSTOP|BS_OWNERDRAW,IDOK,492,174,82,30);add(L"BUTTON",L"取消",WS_TABSTOP|BS_OWNERDRAW,IDCANCEL,580,174,82,30);BOOL dark=!app->light_;DwmSetWindowAttribute(hwnd,20,&dark,sizeof(dark));return 0;}
  case WM_COMMAND:{int id=LOWORD(wp);if(id==1003||id==1004){auto path=app->folderDialog(id==1003?L"选择左侧文件夹":L"选择右侧文件夹",hwnd);if(!path.empty())SetWindowTextW(id==1003?p->left:p->right,path.c_str());return 0;}if(id==IDCANCEL){DestroyWindow(hwnd);return 0;}if(id==IDOK){auto left=editText(p->left),right=editText(p->right);std::error_code a,b;if(left.empty()||!fs::is_directory(fs::path(nativePath(left)),a)){MessageBoxW(hwnd,L"左侧目录不存在或无法读取。",L"双目录对比",MB_OK|MB_ICONINFORMATION);SetFocus(p->left);return 0;}if(right.empty()||!fs::is_directory(fs::path(nativePath(right)),b)){MessageBoxW(hwnd,L"右侧目录不存在或无法读取。",L"双目录对比",MB_OK|MB_ICONINFORMATION);SetFocus(p->right);return 0;}p->leftPath=absolutePath(left);p->rightPath=absolutePath(right);p->accepted=true;DestroyWindow(hwnd);return 0;}break;}
  case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:{SetBkColor(reinterpret_cast<HDC>(wp),app->light_?RGB(225,229,235):RGB(31,35,44));SetTextColor(reinterpret_cast<HDC>(wp),app->light_?RGB(43,52,65):RGB(226,233,243));return reinterpret_cast<LRESULT>(app->background_);}
  case WM_DRAWITEM:{auto*d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);bool primary=d->CtlID==IDOK,pressed=(d->itemState&ODS_SELECTED)!=0;COLORREF color=app->light_?(primary?RGB(73,126,194):RGB(207,214,223)):(primary?RGB(55,111,184):RGB(44,51,63));if(pressed)color=app->light_?RGB(161,190,225):RGB(65,88,120);HBRUSH brush=CreateSolidBrush(color);FillRect(d->hDC,&d->rcItem,brush);DeleteObject(brush);SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,primary?RGB(245,248,252):(app->light_?RGB(43,52,65):RGB(226,233,243)));SelectObject(d->hDC,app->font_);wchar_t label[32]{};GetWindowTextW(d->hwndItem,label,32);DrawTextW(d->hDC,label,-1,&d->rcItem,DT_CENTER|DT_VCENTER|DT_SINGLELINE);if(d->itemState&ODS_FOCUS)DrawFocusRect(d->hDC,&d->rcItem);return TRUE;}
  case WM_ERASEBKGND:{RECT r;GetClientRect(hwnd,&r);FillRect(reinterpret_cast<HDC>(wp),&r,app->background_);return 1;}
  case WM_CLOSE:DestroyWindow(hwnd);return 0;
 }return DefWindowProcW(hwnd,msg,wp,lp);}
 void chooseFolderCompare(){ensureBrowser();FolderPrompt prompt;prompt.app=this;if(browser_)prompt.leftPath=browser_->folder();WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=folderPromptProc;wc.hInstance=GetModuleHandleW(nullptr);wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(101));wc.lpszClassName=L"ImageFastFolderComparePrompt";RegisterClassExW(&wc);RECT owner;GetWindowRect(window_,&owner);int width=int(u(700)),height=int(u(250)),x=owner.left+(owner.right-owner.left-width)/2,y=owner.top+(owner.bottom-owner.top-height)/2;HWND dialog=CreateWindowExW(WS_EX_DLGMODALFRAME,wc.lpszClassName,L"双目录对比",WS_POPUP|WS_CAPTION|WS_SYSMENU,x,y,width,height,window_,nullptr,wc.hInstance,&prompt);if(!dialog)return;EnableWindow(window_,FALSE);ShowWindow(dialog,SW_SHOW);UpdateWindow(dialog);MSG msg;bool quit=false;while(IsWindow(dialog)){BOOL result=GetMessageW(&msg,nullptr,0,0);if(result<=0){quit=result==0;break;}if(!IsDialogMessageW(dialog,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}if(IsWindow(dialog))DestroyWindow(dialog);EnableWindow(window_,TRUE);SetActiveWindow(window_);if(quit)PostQuitMessage(int(msg.wParam));if(prompt.accepted)startFolderCompare(prompt.leftPath,prompt.rightPath);}
 void finishFolderCompare(){
  if(!folderScansReady_[0]||!folderScansReady_[1])return;if(folderDirectories_[0].empty()||folderDirectories_[1].empty()){MessageBoxW(window_,L"所选文件夹中至少有一个没有支持的图片。",L"双目录对比",MB_OK|MB_ICONINFORMATION);folderCompare_=false;if(fullscreen_)fullscreen();browsing_=true;if(browser_)browser_->dock(false);layout();return;}
  for(auto&s:slots_)s.generation->next();slots_.clear();slots_.resize(2);selected_=0;mode_=0;pairA_=0;pairB_=1;offsetX_=offsetY_=0;folderCompare_=true;folderNavLinked_=true;SetWindowTextW(controls_[NavLink],L"双目录联动已开启");
  beginSlot(0,folderDirectories_[0][0]);beginSlot(1,folderDirectories_[1][0]);directoryGeneration_->next();directory_.clear();browsing_=false;if(browser_)browser_->dock(true);pairControls();if(!fullscreen_)fullscreen();else layout();
 }
 void prefetchFolder(int side){if(side<0||side>1||!folderCompare_)return;int index=folderIndices_[side];for(int next:{index-1,index+1})if(next>=0&&next<int(folderDirectories_[side].size()))loader_->image(-1,slots_[side].generation,folderDirectories_[side][next],1600,0,true);}
 void navigateFolders(int side,int delta,bool linked){
  if(!folderCompare_||side<0||side>1)return;std::array<int,2> next=folderIndices_;if(linked){for(int i=0;i<2;++i){next[i]+=delta;if(next[i]<0||next[i]>=int(folderDirectories_[i].size()))return;}}else{next[side]+=delta;if(next[side]<0||next[side]>=int(folderDirectories_[side].size()))return;}
  for(int i=0;i<2;++i)if(next[i]!=folderIndices_[i]){folderIndices_[i]=next[i];beginSlot(i,folderDirectories_[i][next[i]]);prefetchFolder(i);}selected_=side;redraw();
 }
 void navigate(int delta){
  if(folderCompare_){navigateFolders(selected_,delta,folderNavLinked_);return;}if(compare()){notify(L"对比模式中不翻目录；请使用“替换”更换图片。");return;}if(slots_.empty()||directory_.empty())return;
  auto it=std::find(directory_.begin(),directory_.end(),slots_[0].path);if(it==directory_.end())return;int index=int(it-directory_.begin())+delta;if(index<0||index>=int(directory_.size())){if(browser_)browser_->advanceContinuous(delta);return;}beginSlot(0,directory_[index]);if(browser_)browser_->follow(slots_[0].path);redraw();
 }
 void prefetch(){if(slots_.size()!=1||directory_.empty())return;auto it=std::find(directory_.begin(),directory_.end(),slots_[0].path);if(it==directory_.end())return;int i=int(it-directory_.begin());for(int k:{i-1,i+1})if(k>=0&&k<int(directory_.size()))loader_->image(-1,slots_[0].generation,directory_[k],1600,0,true);}
 void loaded(){
  for(auto&r:loader_->take()){
   if(r.isDirectory){bool handled=false;for(int i=0;i<2;++i)if(r.token==folderGenerations_[i]&&folderGenerations_[i]->accepts(r.generation)){folderDirectories_[i]=std::move(r.directory);folderScansReady_[i]=true;handled=true;}if(handled){finishFolderCompare();continue;}if(r.token==directoryGeneration_&&directoryGeneration_->accepts(r.generation)){directory_=std::move(r.directory);prefetch();}continue;}
   if(r.slot<0||r.slot>=int(slots_.size()))continue;auto&s=slots_[r.slot];if(s.generation!=r.token||!s.generation->accepts(r.generation)||s.path!=r.path||!r.pixels)continue;
   if(r.edge&&s.edge==0&&s.pixels)continue;
   s.pending=false;s.refining=false;s.edge=r.edge;s.pixels=r.pixels;s.cached=r.cached;s.error=r.pixels->error;s.due=GetTickCount64()+r.pixels->delay;
   if(r.edge&&std::max(r.pixels->width,r.pixels->height)<r.edge&&std::max(r.pixels->originalW,r.pixels->originalH)>r.edge)s.edge=0;
   if(r.frame==0){if(folderCompare_)prefetchFolder(r.slot);else prefetch();}
  }
  refit();refine();redraw();
 }
 void fullscreen(){fullscreen_=!fullscreen_;if(fullscreen_){GetWindowPlacement(window_,&placement_);MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromWindow(window_,MONITOR_DEFAULTTONEAREST),&m);SetWindowLongPtrW(window_,GWL_STYLE,GetWindowLongPtrW(window_,GWL_STYLE)&~WS_OVERLAPPEDWINDOW);SetWindowPos(window_,HWND_TOP,m.rcMonitor.left,m.rcMonitor.top,m.rcMonitor.right-m.rcMonitor.left,m.rcMonitor.bottom-m.rcMonitor.top,SWP_FRAMECHANGED);}else{SetWindowLongPtrW(window_,GWL_STYLE,GetWindowLongPtrW(window_,GWL_STYLE)|WS_OVERLAPPEDWINDOW);SetWindowPlacement(window_,&placement_);SetWindowPos(window_,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);}layout();}
 void ensureBrowser(){
  if(browser_||!benchReport_.empty())return;
  browser_=std::make_unique<Browser>(window_,[this](std::vector<std::wstring> paths,bool comparison,std::vector<std::wstring> order,bool directFullscreen){
   if(comparison)mode_=0;
   openPaths(paths,false);
   if(comparison&&!fullscreen_)fullscreen();
   if(!comparison&&slots_.size()==1){directoryGeneration_->next();directory_=std::move(order);prefetch();}
   if(directFullscreen&&!fullscreen_){fullscreenReturnsToBrowser_=true;fullscreen();}
  });
  browser_->onBrowseRequested([this]{browsing_=true;browser_->dock(false);layout();});
  browser_->onLayoutRequested([this]{layout();});
  browser_->onContinuousOpened([this](const std::wstring&path){if(!browsing_&&!compare())openPaths({path},false,true);});
  browser_->onFileOperation([this](bool starting){
   if(starting){for(auto&slot:slots_){slot.generation->next();slot.pending=false;}loader_.reset();loader_=std::make_unique<Loader>(window_);}
   else{for(size_t i=0;i<slots_.size();++i){auto&slot=slots_[i];slot.pending=true;loader_->image(int(i),slot.generation,slot.path,slot.edge,slot.pixels?slot.pixels->frame:0);}if(slots_.size()==1&&directory_.empty())loader_->scan(directoryGeneration_,slots_[0].path);}
  });
  browser_->onFileChanged([this](const std::wstring&oldPath,const std::wstring&newPath){
   if(!newPath.empty()){for(auto&slot:slots_)if(CompareStringOrdinal(slot.path.c_str(),-1,oldPath.c_str(),-1,TRUE)==CSTR_EQUAL)slot.path=newPath;for(auto&path:directory_)if(CompareStringOrdinal(path.c_str(),-1,oldPath.c_str(),-1,TRUE)==CSTR_EQUAL)path=newPath;for(auto&list:folderDirectories_)for(auto&path:list)if(CompareStringOrdinal(path.c_str(),-1,oldPath.c_str(),-1,TRUE)==CSTR_EQUAL)path=newPath;pairControls();redraw();return;}
   for(size_t i=slots_.size();i--;)if(CompareStringOrdinal(slots_[i].path.c_str(),-1,oldPath.c_str(),-1,TRUE)==CSTR_EQUAL){slots_[i].generation->next();slots_.erase(slots_.begin()+i);}directory_.erase(std::remove_if(directory_.begin(),directory_.end(),[&](const auto&path){return CompareStringOrdinal(path.c_str(),-1,oldPath.c_str(),-1,TRUE)==CSTR_EQUAL;}),directory_.end());selected_=std::min(selected_,std::max(0,int(slots_.size())-1));if(slots_.empty()){if(fullscreen_)fullscreen();browsing_=true;browser_->dock(false);}else if(slots_.size()==1&&!folderCompare_){auto path=slots_[0].path;showSingleBrowser(path);}else pairControls();layout();
  });
  browser_->settings(GetPrivateProfileIntW(L"browser",L"view",0,ini_.c_str()),GetPrivateProfileIntW(L"browser",L"sort",0,ini_.c_str()),GetPrivateProfileIntW(L"browser",L"descending",0,ini_.c_str())!=0,GetPrivateProfileIntW(L"browser",L"sidebar",1,ini_.c_str())!=0,GetPrivateProfileIntW(L"browser",L"sidebarWidth",250,ini_.c_str()),GetPrivateProfileIntW(L"browser",L"continuousFolders",0,ini_.c_str())!=0);
  browser_->setLight(light_);wchar_t saved[32768]{};GetPrivateProfileStringW(L"browser",L"folder",L"",saved,32768,ini_.c_str());std::wstring folder=saved;std::error_code folderError;if(folder.empty()||(!fs::is_directory(fs::path(nativePath(folder)),folderError)&&!zipFile(folder)&&!zipMember(folder))){PWSTR path=nullptr;if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Pictures,KF_FLAG_DONT_VERIFY,nullptr,&path))){folder=path;CoTaskMemFree(path);}else folder=fs::path(ini_).parent_path().wstring();}
  if(slots_.size()==1)browser_->follow(slots_[0].path);else browser_->browse(folder);browser_->dock(!browsing_);
 }
 void toggleBrowser(){
  if(browsing_&&slots_.size()<=1)return;
  browsing_=!browsing_;ensureBrowser();if(browser_)browser_->dock(!browsing_);layout();
 }
 void command(int id){
  if(id==Browse){toggleBrowser();return;}
  if(id==Theme){light_=!light_;applyTheme();return;}
  if(id==FolderCompare){chooseFolderCompare();return;}
  if(id==NavLink){folderNavLinked_=!folderNavLinked_;SetWindowTextW(controls_[NavLink],folderNavLinked_?L"双目录联动已开启":L"双目录独立切换");notify(folderNavLinked_?L"翻图联动已开启":L"现在只切换鼠标所在一侧");redraw();return;}
  if(browsing_&&(id==Side||id==Overlay||id==Flicker)&&compare()){browsing_=false;browser_->dock(true);}
  if(id==Open){openDialog(false);return;}if(id==Add){openDialog(true);return;}if(id==Full){if(slots_.empty())return;if(fullscreen_){bool preserveBrowserView=fullscreenReturnsToBrowser_;bool back=preserveBrowserView||(!folderCompare_&&slots_.size()==1&&!forceViewer_&&benchReport_.empty());std::wstring path=slots_.size()==1?slots_[0].path:L"";fullscreenReturnsToBrowser_=false;fullscreen();if(back&&!path.empty())showSingleBrowser(path,preserveBrowserView);return;}if(browsing_){browsing_=false;if(browser_)browser_->dock(true);}fullscreenReturnsToBrowser_=false;fullscreen();return;}
  if(id==RenameFile||id==RecycleFile){if(slots_.empty()||folderCompare_)return;ensureBrowser();auto path=slots_[selected_].path;loader_.reset();loader_=std::make_unique<Loader>(window_);if(id==RenameFile)browser_->renameFile(path);else browser_->deleteFile(path);return;}
  if(id==Prev||id==Next){navigate(id==Prev?-1:1);return;}
  if(id==Side||id==Overlay||id==Flicker){if(!compare()){notify(L"请先添加至少两张图片，支持跨文件夹选择。");return;}int destination=id-Side;for(auto&slot:slots_){slot.savedViews[mode_]=slot.view;slot.savedViewValid[mode_]=true;if(slot.savedViewValid[destination])slot.view=slot.savedViews[destination];}mode_=destination;alternate_=false;nextAlternate_=GetTickCount64()+interval_;if(mode_)selected_=pairA_;layout();return;}
  if(slots_.empty())return;
  auto&s=slots_[selected_];
  switch(id){
   case Fit:if(compare()&&(sync_||mode_))for(auto&slot:slots_)slot.view.fitted=true;else s.view.fitted=true;refit();break;
   case Actual:s.view.scale=1;s.view.fitted=false;synchronize();break;
   case Rotate:s.view.rotation=(s.view.rotation+90)%360;synchronize();refit();break;
   case Sync:sync_=!sync_;SetWindowTextW(controls_[Sync],sync_?L"✓ 同步视图":L"独立视图");if(sync_)synchronize();break;
   case Replace:openDialog(false,true);return;
   case Remove:{if(folderCompare_){notify(L"双目录对比使用滚轮切换图片，无需移除当前项。");return;}if(slots_.size()==1){auto path=s.path;showSingleBrowser(path);return;}s.generation->next();slots_.erase(slots_.begin()+selected_);selected_=std::min(selected_,std::max(0,int(slots_.size())-1));if(slots_.size()==1){auto path=slots_[0].path;showSingleBrowser(path);return;}for(size_t i=0;i<slots_.size();++i){auto&v=slots_[i];v.generation->next();if(v.pending){loader_->image(int(i),v.generation,v.path,v.edge,compare()?0:v.pixels?v.pixels->frame:0);}}pairControls();invalidateDirectory();layout();break;}
   case Play:playing_=!playing_;if(playing_&&slots_.size()==1&&s.pixels&&s.pixels->loopCount&&s.loops>=s.pixels->loopCount){s.loops=0;s.pending=true;loader_->image(0,s.generation,s.path,s.edge,0);}SetWindowTextW(controls_[Play],playing_?L"暂停":L"播放");break;
   case Swap:alternate_=!alternate_;nextAlternate_=GetTickCount64()+interval_;break;
   case CopyFiles:case CopyPaths:{std::wstring error;if(copyToClipboard(window_,{s.path},id==CopyFiles?CopyKind::Files:CopyKind::Paths,error))notify(id==CopyFiles?L"已复制文件":L"已复制路径");else MessageBoxW(window_,error.c_str(),L"无法复制",MB_OK|MB_ICONINFORMATION);break;}
   case Info:{auto p=s.pixels;std::wstring info=s.path;if(p)info+=L"\n\n"+std::to_wstring(p->originalW)+L" × "+std::to_wstring(p->originalH)+L" 像素\n"+std::to_wstring(p->fileBytes)+L" 字节\n"+std::to_wstring(p->frameCount)+L" 帧";MessageBoxW(window_,info.c_str(),L"图片信息",MB_OK);break;}
  }redraw();
 }
 void zoom(double factor,float x,float y){if(slots_.empty())return;auto&s=slots_[selected_];if(!s.pixels||s.pixels->bgra.empty())return;auto r=imageArea(selected_);s.view.zoom(factor,x-r.left,y-r.top,r.right-r.left,r.bottom-r.top,s.pixels->originalW,s.pixels->originalH);synchronize();redraw();}
 void timer(){
  auto now=GetTickCount64();if(noticeUntil_&&now>=noticeUntil_){noticeUntil_=0;redraw();}
  if(!browsing_&&compare()&&mode_==2&&playing_&&now>=nextAlternate_){alternate_=!alternate_;nextAlternate_=now+interval_;redraw();}
  if(!browsing_&&slots_.size()==1&&playing_){auto&s=slots_[0];if(s.pixels&&s.pixels->frameCount>1&&!s.pending&&now>=s.due){unsigned f=(s.pixels->frame+1)%s.pixels->frameCount;if(!f)++s.loops;if(s.pixels->loopCount&&s.loops>=s.pixels->loopCount){playing_=false;return;}s.pending=true;loader_->image(0,s.generation,s.path,s.edge,f);}}
  if(!benchReport_.empty())benchmarkTick(now);
 }
 void benchmarkTick(ULONGLONG now){
  if(now>benchDue_&&benchPhase_==0&&firstPaint_){benchPhase_=1;if(slots_.size()==1&&directory_.size()>1){switchStart_=elapsed();benchSwitchRequested_=true;auto it=std::find(directory_.begin(),directory_.end(),slots_[0].path);navigate(it!=directory_.end()&&it+1!=directory_.end()?1:-1);}else switchMs_=-1;benchDue_=now+200;}
  if(benchPhase_==1&&now>benchDue_){benchPhase_=2;benchFrames_=0;if(slots_.size()==1&&!initial_.empty())beginSlot(0,initial_[0]);}
  if(benchPhase_==2&&benchFrames_<120){double fit=1;for(size_t i=0;i<slots_.size();++i)fit=std::min(fit,fitScale(int(i)));for(auto&s:slots_){s.view.scale=fit*(1.+.15*sin(benchFrames_*.1));s.view.cx=.5+.04*sin(benchFrames_*.07);s.view.fitted=false;}redraw();}
  if(benchPhase_==2&&benchFrames_>=120){
   std::ofstream out(fs::path(benchReport_),std::ios::app);auto sorted=renderTimes_;std::sort(sorted.begin(),sorted.end());double p95=sorted.empty()?0:sorted[size_t((sorted.size()-1)*.95)];std::sort(frameIntervals_.begin(),frameIntervals_.end());double interval95=frameIntervals_.empty()?0:frameIntervals_[size_t((frameIntervals_.size()-1)*.95)];out<<std::fixed<<std::setprecision(3)<<interactive_<<","<<firstPaint_<<","<<switchMs_<<","<<p95<<","<<(renderer_->software()?1:0)<<","<<interval95<<"\n";benchPhase_=3;PostMessageW(window_,WM_CLOSE,0,0);
  }
  if(elapsed()>20000&&benchPhase_!=3){std::ofstream out(fs::path(benchReport_),std::ios::app);out<<"-1,-1,-1,-1,-1,-1\n";PostMessageW(window_,WM_CLOSE,0,0);}
 }
 void drawPane(int i){
  auto&r=*renderer_;auto rect=pane(i),area=imageArea(i);r.fill(rect,0x1d222b);r.fill(area,0x15181f);auto&s=slots_[i];r.imageBackground(s.pixels,s.view,area);
  if(!s.error.empty())r.text(s.error,D2D1::RectF(area.left+u(20),area.top+u(30),area.right-u(20),area.bottom),0xffab91,u(13));
  else if(!s.pixels)r.text(L"正在加载…",D2D1::RectF(area.left+u(20),area.top+u(30),area.right,area.bottom),0x9da9bb,u(14));
  else r.image(s.pixels,s.view,area);
  if(immersive()&&!compare()){
   std::wstring label;auto current=std::find(directory_.begin(),directory_.end(),s.path);if(current!=directory_.end())label=std::to_wstring(current-directory_.begin()+1)+L" / "+std::to_wstring(directory_.size())+L"   ";label+=fs::path(s.path).filename().wstring();
   float left=u(12),top=u(12),desired=u(24.f+float(label.size())*8.f),right=std::min(width_-u(12),left+std::min(desired,std::min(width_*.62f,u(720.f)))),bottom=top+u(32);r.fillRaw(D2D1::RectF(left,top,right,bottom),0x10151d,.76f);r.textRaw(label,D2D1::RectF(left+u(11),top+u(7),right-u(11),bottom-u(4)),0xf5f7fa,u(13));
  }else{std::wstring label;if(folderCompare_&&i<2)label=fs::path(folderPaths_[i]).filename().wstring()+L"   "+std::to_wstring(folderIndices_[i]+1)+L" / "+std::to_wstring(folderDirectories_[i].size())+L"   ·   ";label+=std::to_wstring(i+1)+L"  "+fs::path(s.path).filename().wstring();float labelLeft=rect.left+u(folderCompare_&&i==1?30.f:10.f),labelRight=rect.right-u(folderCompare_&&i==0?30.f:10.f);r.text(label,D2D1::RectF(labelLeft,rect.top+u(5),labelRight,area.top),0xd3dbe8,u(12));r.outline(rect,i==selected_?0x6aa6ff:0x343c49,i==selected_?2.f:1.f);}
 }
 void paint(){
  PAINTSTRUCT ps;BeginPaint(window_,&ps);auto start=Clock::now();bool drew=false;
  if(renderer_->begin()){
   auto&r=*renderer_;r.fill(D2D1::RectF(0,0,width_,u(float(48+toolbarExtra()))),0x1f232c);
   if(browsing_){}
   else if(slots_.empty()){
    auto c=canvas();float mid=(c.top+c.bottom)/2;if(folderCompare_){r.text(L"正在读取两个文件夹…",D2D1::RectF(width_/2-u(150),mid-u(20),width_/2+u(180),mid+u(20)),0xe5ecf8,u(22));}else{r.text(L"把图片拖到这里",D2D1::RectF(width_/2-u(125),mid-u(45),width_/2+u(200),mid+u(5)),0xe5ecf8,u(26));r.text(L"打开一张图片浏览，或加入 2–4 张图片对比",D2D1::RectF(width_/2-u(183),mid+u(8),width_/2+u(220),mid+u(40)),0x97a5ba,u(14));r.text(L"支持 JPG · PNG · WebP · BMP · GIF",D2D1::RectF(width_/2-u(158),mid+u(43),width_/2+u(190),mid+u(70)),0x697a92,u(12));}
   }else if(!compare()||mode_==0){for(size_t i=0;i<slots_.size();++i)drawPane(int(i));}
   else {
    auto rect=canvas(),area=imageArea(pairA_);r.fill(rect,0x1d222b);r.checker(area);auto&a=slots_[pairA_];auto&b=slots_[pairB_];
    auto v=a.view;
    if(mode_==1){double angle=v.rotation*3.141592653589793/180;float ox=float((offsetX_*cos(angle)-offsetY_*sin(angle))*v.scale),oy=float((offsetX_*sin(angle)+offsetY_*cos(angle))*v.scale);r.image(a.pixels,v,area);r.image(b.pixels,v,area,alpha_/100.f,ox,oy);}else r.image(alternate_?b.pixels:a.pixels,v,area);
    std::wstring label=(mode_==1?L"叠加  ":L"交替  ")+std::to_wstring(pairA_+1)+L" ↔ "+std::to_wstring(pairB_+1);if(mode_==2)label+=L"  当前："+std::to_wstring((alternate_?pairB_:pairA_)+1);else label+=L"  · Shift + 拖动对齐上层";
    r.text(label,D2D1::RectF(rect.left+u(10),rect.top+u(5),rect.right-u(10),area.top),0xd3dbe8,u(12));r.outline(rect,0x6aa6ff,2);
    if(!a.error.empty()||!b.error.empty())r.text(L"部分图片加载失败，请选择对应图片后替换。",D2D1::RectF(area.left+u(20),area.top+u(30),area.right,area.bottom),0xffab91,u(14));
    else if(!a.pixels||!b.pixels)r.text(L"正在加载对比图片…",D2D1::RectF(area.left+u(20),area.top+u(30),area.right,area.bottom),0x9da9bb,u(14));
    float labelX=compactCompare()?16.f:390.f,labelY=float(60+toolbarExtra()+(compactCompare()?36:0));r.text(mode_==1?std::to_wstring(alpha_)+L"%":std::to_wstring(interval_)+L"ms",D2D1::RectF(u(labelX),u(labelY),u(labelX+60),u(labelY+26)),0xb4c2d6,u(11));
   }
   if(!immersive()&&!browsing_){r.fill(D2D1::RectF(0,height_-u(51),width_,height_),0x1f232c);
   if(!slots_.empty()){
    auto&s=slots_[selected_];auto p=s.pixels;std::wstring status=fs::path(s.path).filename().wstring();if(p&&!p->bgra.empty()){std::wostringstream v;v<<L"   "<<p->originalW<<L" × "<<p->originalH<<L"   "<<fs::path(s.path).extension().wstring()<<L"   "<<std::fixed<<std::setprecision(1)<<double(p->fileBytes)/1024<<L" KB   "<<std::setprecision(0)<<s.view.scale*100<<L"%";status+=v.str();if(p->frameCount>1)status+=compare()?L"   首帧":playing_?L"   动画播放 · 空格暂停":L"   动画暂停 · 空格播放";if(s.refining)status+=L"   正在加载高清…";}
    r.text(status,D2D1::RectF(u(14),height_-u(47),width_-u(14),height_-u(24)),0xd8e1ee,u(12));r.text(s.path,D2D1::RectF(u(14),height_-u(24),width_-u(14),height_-u(2)),0x8c9cb2,u(11));
   }else r.text(L"Ctrl+O 打开   /   滚轮切图   /   Ctrl+滚轮缩放   /   双击或 F11 全屏",D2D1::RectF(u(14),height_-u(35),width_,height_),0x8c9cb2,u(12));
   if(noticeUntil_){r.fill(D2D1::RectF(u(18),height_-u(108),width_-u(18),height_-u(70)),0x314664);r.text(notice_,D2D1::RectF(u(30),height_-u(101),width_-u(30),height_-u(70)),0xe5efff,u(13));}}
   // Mirror owner-drawn button visuals in the GPU surface. Native buttons remain
   // the input/accessibility controls, without synchronous GDI repaint per frame.
   for(const auto&[id,control]:controls_)if(IsWindowVisible(control)&&(id<PairA||id>Interval)){
    RECT bounds;GetWindowRect(control,&bounds);MapWindowPoints(nullptr,window_,reinterpret_cast<POINT*>(&bounds),2);auto rect=D2D1::RectF(float(bounds.left),float(bounds.top),float(bounds.right),float(bounds.bottom));
    bool chosen=(id==Side&&mode_==0&&compare())||(id==Overlay&&mode_==1&&compare())||(id==Flicker&&mode_==2&&compare())||(id==Sync&&sync_)||(id==NavLink&&folderNavLinked_);r.fill(rect,chosen?0x34537b:(id==Open||id==FolderCompare)?0x376fb8:0x2c333f);if(id==Theme)r.icon(light_?L"\xE708":L"\xE706",rect,0xe2e9f3,u(17));else if(id==NavLink)r.icon(L"\xE71B",rect,0xe2e9f3,u(17));else{wchar_t label[128];GetWindowTextW(control,label,128);r.text(label,rect,0xe2e9f3,u(13),true);}
   }
   drew=r.end();if(!drew)redraw();
  }else {FillRect(ps.hdc,&ps.rcPaint,background_);SetTextColor(ps.hdc,light_?RGB(35,42,54):RGB(230,230,230));SetBkMode(ps.hdc,TRANSPARENT);TextOutW(ps.hdc,20,130,L"无法初始化图形设备，请重新打开程序。",20);}
  EndPaint(window_,&ps);
  if(drew)for(const auto&[id,control]:controls_)if(id>=PairA&&id<=Interval&&IsWindowVisible(control))RedrawWindow(control,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
  if(drew&&!slots_.empty()&&std::all_of(slots_.begin(),slots_.end(),[](const Slot&s){return s.pixels&&!s.pixels->bgra.empty();})){
   if(!firstPaint_){firstPaint_=elapsed();benchDue_=GetTickCount64()+700;}
   if(benchSwitchRequested_&&!slots_[0].pending){switchMs_=slots_[0].cached?elapsed()-switchStart_:-1;benchSwitchRequested_=false;}
   if(benchPhase_==2){renderTimes_.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());double now=elapsed();if(lastBenchPaint_)frameIntervals_.push_back(now-lastBenchPaint_);lastBenchPaint_=now;++benchFrames_;}
  }
 }
 void drawButton(DRAWITEMSTRUCT*di){
  int id=int(di->CtlID);bool chosen=(id==Side&&mode_==0&&compare())||(id==Overlay&&mode_==1&&compare())||(id==Flicker&&mode_==2&&compare())||(id==Sync&&sync_)||(id==NavLink&&folderNavLinked_);COLORREF bg=light_?(chosen?RGB(174,199,229):(id==Open||id==FolderCompare)?RGB(73,126,194):RGB(207,214,223)):(chosen?RGB(52,83,123):(id==Open||id==FolderCompare)?RGB(55,111,184):RGB(44,51,63));if(di->itemState&ODS_SELECTED)bg=light_?RGB(161,190,225):RGB(65,88,120);HBRUSH b=CreateSolidBrush(bg);FillRect(di->hDC,&di->rcItem,b);DeleteObject(b);SetBkMode(di->hDC,TRANSPARENT);SetTextColor(di->hDC,(id==Open||id==FolderCompare)?RGB(245,248,252):(light_?RGB(43,52,65):RGB(226,233,243)));bool icon=id==Theme||id==NavLink;SelectObject(di->hDC,icon&&iconFont_?iconFont_:font_);const wchar_t*glyph=id==Theme?(light_?L"\xE708":L"\xE706"):id==NavLink?L"\xE71B":nullptr;wchar_t label[128];if(!glyph){GetWindowTextW(di->hwndItem,label,128);glyph=label;}DrawTextW(di->hDC,glyph,-1,&di->rcItem,DT_CENTER|DT_VCENTER|DT_SINGLELINE);if(di->itemState&ODS_FOCUS)DrawFocusRect(di->hDC,&di->rcItem);
 }
 void changeDpi(UINT dpi){dpi_=float(dpi)/96;if(font_)DeleteObject(font_);if(iconFont_)DeleteObject(iconFont_);font_=CreateFontW(-int(u(13)),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");iconFont_=CreateFontW(-int(u(17)),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe MDL2 Assets");}
 void create(){
  changeDpi(GetDpiForWindow(window_));renderer_=std::make_unique<Renderer>(window_);loader_=std::make_unique<Loader>(window_);
  button(Browse,L"浏览文件夹");button(Theme,light_?L"切换到深色主题":L"切换到浅色主题");
  button(FolderCompare,L"双目录对比");button(NavLink,L"切换双目录联动");
  button(Open,L"打开…");button(Add,L"＋ 添加对比");button(Prev,L"‹");button(Next,L"›");button(Fit,L"适应窗口");button(Actual,L"1:1");button(Rotate,L"旋转");button(Full,L"全屏");button(Side,L"并排");button(Overlay,L"叠加");button(Flicker,L"交替");button(Sync,sync_?L"✓ 同步视图":L"独立视图");button(Play,L"暂停");button(Swap,L"切换");button(Replace,L"替换…");button(Remove,L"移除");
  for(int id:{PairA,PairB})controls_[id]=CreateWindowW(WC_COMBOBOXW,L"",WS_CHILD|CBS_DROPDOWNLIST|WS_VSCROLL,0,0,1,1,window_,reinterpret_cast<HMENU>(INT_PTR(id)),nullptr,nullptr);
  for(int id:{Alpha,Interval})controls_[id]=CreateWindowW(TRACKBAR_CLASSW,L"",WS_CHILD|TBS_HORZ|TBS_NOTICKS|TBS_TOOLTIPS,0,0,1,1,window_,reinterpret_cast<HMENU>(INT_PTR(id)),nullptr,nullptr);
  SendMessageW(controls_[Alpha],TBM_SETRANGE,TRUE,MAKELPARAM(0,100));SendMessageW(controls_[Alpha],TBM_SETPOS,TRUE,alpha_);SendMessageW(controls_[Interval],TBM_SETRANGE,TRUE,MAKELPARAM(100,2000));SendMessageW(controls_[Interval],TBM_SETPOS,TRUE,interval_);SendMessageW(controls_[Interval],TBM_SETLINESIZE,0,50);
  themeTip_=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,window_,nullptr,GetModuleHandleW(nullptr),nullptr);TOOLINFOW themeTool{sizeof(themeTool)};themeTool.uFlags=TTF_IDISHWND|TTF_SUBCLASS;themeTool.hwnd=window_;themeTool.uId=reinterpret_cast<UINT_PTR>(controls_[Theme]);themeTool.lpszText=const_cast<wchar_t*>(L"切换浅色 / 深色主题");SendMessageW(themeTip_,TTM_ADDTOOLW,0,reinterpret_cast<LPARAM>(&themeTool));
  themeTool.uId=reinterpret_cast<UINT_PTR>(controls_[FolderCompare]);themeTool.lpszText=const_cast<wchar_t*>(L"选择两个文件夹并全屏对比");SendMessageW(themeTip_,TTM_ADDTOOLW,0,reinterpret_cast<LPARAM>(&themeTool));themeTool.uId=reinterpret_cast<UINT_PTR>(controls_[NavLink]);themeTool.lpszText=const_cast<wchar_t*>(L"切换两侧同步翻图 / 单侧翻图 (L)");SendMessageW(themeTip_,TTM_ADDTOOLW,0,reinterpret_cast<LPARAM>(&themeTool));
  DragAcceptFiles(window_,TRUE);applyTheme();
  // A waitable timer avoids WM_TIMER's coarse/coalesced pacing without changing
  // the system-wide multimedia timer resolution. Older Windows falls back.
  frameTimer_=CreateWaitableTimerExW(nullptr,nullptr,0x00000002,TIMER_ALL_ACCESS);
  if(!frameTimer_)frameTimer_=CreateWaitableTimerExW(nullptr,nullptr,0,TIMER_ALL_ACCESS);
  LARGE_INTEGER due;due.QuadPart=-160000;
  if(frameTimer_&&!SetWaitableTimer(frameTimer_,&due,16,nullptr,nullptr,FALSE)){CloseHandle(frameTimer_);frameTimer_=nullptr;}
  if(!frameTimer_)SetTimer(window_,1,10,nullptr);
  layout();if(initial_.size()==2&&fs::is_directory(fs::path(nativePath(initial_[0])))&&fs::is_directory(fs::path(nativePath(initial_[1])))){ensureBrowser();startFolderCompare(initial_[0],initial_[1]);}else if(initial_.size()==1&&benchReport_.empty()&&!forceViewer_)showSingleBrowser(initial_[0]);else if(!initial_.empty()){openPaths(initial_);ensureBrowser();if(browser_&&initial_.size()>1)browser_->stage(initial_);layout();}else if(benchReport_.empty())toggleBrowser();interactive_=elapsed();
 }
 void save(){if(browser_){WritePrivateProfileStringW(L"browser",L"view",std::to_wstring(browser_->view()).c_str(),ini_.c_str());WritePrivateProfileStringW(L"browser",L"sort",std::to_wstring(browser_->sort()).c_str(),ini_.c_str());WritePrivateProfileStringW(L"browser",L"descending",browser_->descending()?L"1":L"0",ini_.c_str());WritePrivateProfileStringW(L"browser",L"sidebar",browser_->sidebar()?L"1":L"0",ini_.c_str());WritePrivateProfileStringW(L"browser",L"sidebarWidth",std::to_wstring(browser_->sidebarWidth()).c_str(),ini_.c_str());WritePrivateProfileStringW(L"browser",L"continuousFolders",browser_->continuousFolders()?L"1":L"0",ini_.c_str());WritePrivateProfileStringW(L"browser",L"folder",browser_->folder().c_str(),ini_.c_str());}WritePrivateProfileStringW(L"viewer",L"sync",sync_?L"1":L"0",ini_.c_str());WritePrivateProfileStringW(L"viewer",L"alpha",std::to_wstring(alpha_).c_str(),ini_.c_str());WritePrivateProfileStringW(L"viewer",L"interval",std::to_wstring(interval_).c_str(),ini_.c_str());WritePrivateProfileStringW(L"viewer",L"light",light_?L"1":L"0",ini_.c_str());}
public:
 App(std::vector<std::wstring> paths,std::wstring report,bool forceViewer=false):initial_(std::move(paths)),benchReport_(std::move(report)),forceViewer_(forceViewer){
  std::vector<wchar_t> path(32768);GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));ini_=(fs::path(path.data()).parent_path()/L"ImageFast.ini").wstring();sync_=GetPrivateProfileIntW(L"viewer",L"sync",1,ini_.c_str())!=0;alpha_=std::clamp(int(GetPrivateProfileIntW(L"viewer",L"alpha",50,ini_.c_str())),0,100);interval_=std::clamp(int(GetPrivateProfileIntW(L"viewer",L"interval",500,ini_.c_str())),100,2000);light_=GetPrivateProfileIntW(L"viewer",L"light",systemLightTheme()?1:0,ini_.c_str())!=0;
 }
 ~App(){if(frameTimer_){CancelWaitableTimer(frameTimer_);CloseHandle(frameTimer_);}browser_.reset();loader_.reset();renderer_.reset();if(font_)DeleteObject(font_);if(iconFont_)DeleteObject(iconFont_);DeleteObject(background_);}
 bool key(WPARAM k){if(k=='B'&&GetKeyState(VK_CONTROL)<0){toggleBrowser();return true;}if(browser_&&k==VK_ESCAPE&&!fullscreen_){if(!browsing_)toggleBrowser();return true;}
  bool ctrl=GetKeyState(VK_CONTROL)<0;switch(k){case 'C':if(ctrl){command(GetKeyState(VK_SHIFT)<0?CopyPaths:CopyFiles);return true;}break;case 'O':if(ctrl){command(Open);return true;}break;case VK_F2:if(!folderCompare_&&!slots_.empty()){command(RenameFile);return true;}break;case VK_DELETE:if(!folderCompare_&&!slots_.empty()){command(RecycleFile);return true;}break;case VK_LEFT:if(folderCompare_)navigateFolders(selected_,-1,folderNavLinked_&&GetKeyState(VK_SHIFT)>=0);else command(Prev);return true;case VK_RIGHT:if(folderCompare_)navigateFolders(selected_,1,folderNavLinked_&&GetKeyState(VK_SHIFT)>=0);else command(Next);return true;case 'L':if(folderCompare_&&!ctrl){command(NavLink);return true;}break;case '0':case VK_NUMPAD0:command(Fit);return true;case '1':case VK_NUMPAD1:command(Actual);return true;case 'R':command(Rotate);return true;case VK_F11:command(Full);return true;case VK_SPACE:if(compare()&&mode_==2){command(Play);}else if(!compare()){command(Play);}return true;case VK_TAB:if(compare()){selected_=(selected_+1)%int(slots_.size());redraw();return true;}break;case VK_ESCAPE:if(fullscreen_)command(Full);else if(compare()){auto path=slots_[selected_].path;showSingleBrowser(path);}return true;case VK_ADD:case VK_OEM_PLUS:if(ctrl){auto r=imageArea(selected_);zoom(1.25,(r.left+r.right)/2,(r.top+r.bottom)/2);return true;}break;case VK_SUBTRACT:case VK_OEM_MINUS:if(ctrl){auto r=imageArea(selected_);zoom(.8,(r.left+r.right)/2,(r.top+r.bottom)/2);return true;}break;case 'I':command(Info);return true;}return false;
 }
 LRESULT message(UINT msg,WPARAM wp,LPARAM lp){
  switch(msg){
#ifdef IR_TEST_HOOKS
   case WM_APP+10:switch(wp){case 0:return LRESULT(slots_.size());case 1:return mode_;case 2:return selected_;case 3:{int mask=0;for(size_t i=0;i<slots_.size();++i)if(slots_[i].pending)mask|=1<<i;return mask;}case 4:{int mask=0;for(size_t i=0;i<slots_.size();++i)if(slots_[i].pixels&&!slots_[i].pixels->bgra.empty())mask|=1<<i;return mask;}case 5:return slots_.empty()?0:LRESULT(slots_[selected_].view.scale*100000);case 6:return slots_.empty()||!slots_[0].pixels?-1:slots_[0].pixels->frame;case 7:return sync_;case 8:{int n=0;for(auto&s:slots_)if(!s.error.empty())++n;return n;}case 9:return renderer_->software();case 10:return alpha_;case 11:return interval_;case 12:return fullscreen_;case 13:return slots_.empty()?0:slots_[selected_].view.rotation;case 14:return slots_.empty()?0:slots_[selected_].edge;case 15:return alternate_;case 16:return int(dpi_*100);case 17:return int(directory_.size());case 18:return slots_.empty()||!slots_[0].pixels?0:slots_[0].pixels->originalW;case 19:return slots_.size()<2?-1:int(pane(1).left-pane(0).right);case 20:return immersive();case 21:return int(canvas().left);case 22:return light_;case 23:{if(slots_.empty())return 0;auto it=std::find(directory_.begin(),directory_.end(),slots_[0].path);return it==directory_.end()?0:LRESULT(it-directory_.begin()+1);}case 24:return slots_.empty()?-1:int(imageArea(0).top);case 25:return browser_&&IsWindowVisible(browser_->window());case 26:return browser_&&IsWindowVisible(browser_->trayWindow());case 27:return (GetWindowLongPtrW(window_,GWL_STYLE)&WS_CLIPCHILDREN)!=0;case 28:return folderCompare_;case 29:return folderNavLinked_;case 30:return folderIndices_[0];case 31:return folderIndices_[1];case 32:return compare()&&!folderCompare_;case 33:return browser_?browser_->view():-1;case 34:return immersive()&&!compare()&&!slots_.empty()?LRESULT(fs::path(slots_[0].path).filename().wstring().size()):0;}return 0;
   case WM_APP+11:if(wp==0)renderer_->discard();else if(wp==1)renderer_->forceSoftware();else if(wp==2){changeDpi(UINT(lp));layout();}redraw();return 0;
#endif
   case WM_CREATE:create();return 0;
   case WM_SIZE:layout();return 0;
   case WM_GETMINMAXINFO:{auto*m=reinterpret_cast<MINMAXINFO*>(lp);m->ptMinTrackSize={LONG(u(960)),LONG(u(480))};return 0;}
   case WM_DPICHANGED:{changeDpi(HIWORD(wp));auto*r=reinterpret_cast<RECT*>(lp);SetWindowPos(window_,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);layout();return 0;}
   case WM_DISPLAYCHANGE:renderer_->discard();redraw();return 0;
   case WM_ERASEBKGND:return 1;
   case WM_PAINT:paint();return 0;
   case WM_DRAWITEM:drawButton(reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;
   case WM_CTLCOLORSTATIC:case WM_CTLCOLORLISTBOX:SetBkColor(reinterpret_cast<HDC>(wp),light_?RGB(225,229,235):RGB(31,35,44));SetTextColor(reinterpret_cast<HDC>(wp),light_?RGB(50,58,70):RGB(223,231,242));return reinterpret_cast<LRESULT>(background_);
   case WM_COMMAND:{int id=LOWORD(wp);if((id==PairA||id==PairB)&&HIWORD(wp)==CBN_SELCHANGE){int n=int(SendMessageW(controls_[id],CB_GETCURSEL,0,0));if(id==PairA){pairA_=n;if(pairB_==n)pairB_=(n+1)%int(slots_.size());}else{pairB_=n;if(pairA_==n)pairA_=(n+1)%int(slots_.size());}selected_=id==PairA?pairA_:pairB_;pairControls();offsetX_=offsetY_=0;redraw();}else if(HIWORD(wp)==BN_CLICKED){command(id);SetFocus(window_);}return 0;}
   case WM_HSCROLL:{int id=GetDlgCtrlID(reinterpret_cast<HWND>(lp));if(id==Alpha)alpha_=int(SendMessageW(controls_[Alpha],TBM_GETPOS,0,0));if(id==Interval){interval_=int(SendMessageW(controls_[Interval],TBM_GETPOS,0,0));nextAlternate_=GetTickCount64()+interval_;}redraw();return 0;}
   case WM_DROPFILES:{HDROP drop=reinterpret_cast<HDROP>(wp);UINT n=DragQueryFileW(drop,0xffffffff,nullptr,0);std::vector<std::wstring> paths;for(UINT i=0;i<std::min(n,5u);++i){UINT len=DragQueryFileW(drop,i,nullptr,0);std::wstring path(len+1,0);DragQueryFileW(drop,i,path.data(),len+1);path.resize(len);paths.push_back(path);}DragFinish(drop);if(paths.size()==1&&zipFile(paths.front())){showSingleBrowser(paths.front());return 0;}if(compare()||paths.size()>1||GetKeyState(VK_CONTROL)<0){ensureBrowser();if(browser_)browser_->stage(paths);}else if(!paths.empty())showSingleBrowser(paths.front());return 0;}
   case WM_LOADED:loaded();return 0;
   case WM_TIMER:timer();return 0;
   case WM_KEYDOWN:if(key(wp))return 0;break;
   case WM_MOUSEWHEEL:{int delta=GET_WHEEL_DELTA_WPARAM(wp);bool ctrl=(GET_KEYSTATE_WPARAM(wp)&MK_CONTROL)!=0;POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(window_,&p);if(mode_==0)for(size_t i=0;i<slots_.size();++i){auto r=pane(int(i));if(p.x>=r.left&&p.x<r.right&&p.y>=r.top&&p.y<r.bottom){if(wheelSide_!=int(i)){wheelDelta_=0;wheelSide_=int(i);}selected_=int(i);}}if(ctrl)zoom(pow(1.2,delta/120.),float(p.x),float(p.y));else if(folderCompare_){bool linked=folderNavLinked_&&GetKeyState(VK_MENU)>=0;wheelDelta_+=delta;while(wheelDelta_>=WHEEL_DELTA){navigateFolders(selected_,-1,linked);wheelDelta_-=WHEEL_DELTA;}while(wheelDelta_<=-WHEEL_DELTA){navigateFolders(selected_,1,linked);wheelDelta_+=WHEEL_DELTA;}redraw();}else if(!compare()){wheelDelta_+=delta;while(wheelDelta_>=WHEEL_DELTA){navigate(-1);wheelDelta_-=WHEEL_DELTA;}while(wheelDelta_<=-WHEEL_DELTA){navigate(1);wheelDelta_+=WHEEL_DELTA;}}return 0;}
   case WM_LBUTTONDOWN:{SetFocus(window_);last_={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};if(last_.y>height_-u(51)){command(Info);return 0;}auto c=canvas();if(last_.x<c.left||last_.x>c.right||last_.y<c.top||last_.y>c.bottom)return 0;if(mode_==0)for(size_t i=0;i<slots_.size();++i){auto r=pane(int(i));if(last_.x>=r.left&&last_.x<=r.right&&last_.y>=r.top&&last_.y<=r.bottom)selected_=int(i);}else selected_=pairA_;dragging_=!slots_.empty();aligning_=mode_==1&&(GetKeyState(VK_SHIFT)<0);if(dragging_)SetCapture(window_);redraw();return 0;}
   case WM_MOUSEMOVE:if(dragging_&&!slots_.empty()){POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};float dx=float(p.x-last_.x),dy=float(p.y-last_.y);last_=p;if(aligning_){auto v=slots_[pairA_].view;double a=-v.rotation*3.141592653589793/180;offsetX_+=float((dx*cos(a)-dy*sin(a))/v.scale);offsetY_+=float((dx*sin(a)+dy*cos(a))/v.scale);}else{auto&s=slots_[selected_];if(s.pixels&&!s.pixels->bgra.empty()){s.view.pan(dx,dy,s.pixels->originalW,s.pixels->originalH);synchronize();}}redraw();}return 0;
   case WM_LBUTTONUP:dragging_=false;ReleaseCapture();return 0;
   case WM_CAPTURECHANGED:dragging_=false;return 0;
   case WM_LBUTTONDBLCLK:{auto c=canvas();float x=float(GET_X_LPARAM(lp)),y=float(GET_Y_LPARAM(lp));if(!slots_.empty()&&(fullscreen_||(x>=c.left&&x<=c.right&&y>=c.top&&y<=c.bottom)))command(Full);return 0;}
   case WM_RBUTTONUP:{HMENU m=CreatePopupMenu();AppendMenuW(m,MF_STRING,Replace,L"替换当前图片…");if(compare()&&!folderCompare_)AppendMenuW(m,MF_STRING,Remove,L"移除当前图片");AppendMenuW(m,MF_STRING,Info,L"图片信息 (I)");AppendMenuW(m,MF_SEPARATOR,0,nullptr);AppendMenuW(m,MF_STRING|(!slots_.empty()&&zipMember(slots_[selected_].path)?MF_GRAYED:0),CopyFiles,L"复制文件\tCtrl+C");AppendMenuW(m,MF_STRING,CopyPaths,L"复制路径\tCtrl+Shift+C");if(!folderCompare_&&(slots_.empty()||!zipMember(slots_[selected_].path))){AppendMenuW(m,MF_SEPARATOR,0,nullptr);AppendMenuW(m,MF_STRING,RenameFile,L"重命名\tF2");AppendMenuW(m,MF_STRING,RecycleFile,L"删除\tDelete");}POINT p;GetCursorPos(&p);int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,window_,nullptr);DestroyMenu(m);if(id)command(id);return 0;}
   case WM_CLOSE:if(benchReport_.empty())save();DestroyWindow(window_);return 0;
   case WM_DESTROY:KillTimer(window_,1);PostQuitMessage(0);return 0;
  }return DefWindowProcW(window_,msg,wp,lp);
 }
 static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){auto*app=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));if(msg==WM_NCCREATE){app=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);app->window_=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(app));}if(app)return app->message(msg,wp,lp);return DefWindowProcW(hwnd,msg,wp,lp);}
 bool run(HINSTANCE instance,int show){
  WNDCLASSEXW wc{sizeof(wc)};wc.style=CS_DBLCLKS;wc.lpfnWndProc=proc;wc.hInstance=instance;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));wc.hIconSm=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_DEFAULTCOLOR));wc.lpszClassName=L"ImageFastWindow";RegisterClassExW(&wc);
  HWND w=CreateWindowExW(WS_EX_ACCEPTFILES,wc.lpszClassName,L"ImageFast",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1120,800,nullptr,nullptr,instance,this);if(!w)return false;ShowWindow(w,show);UpdateWindow(w);interactive_=elapsed();MSG m;
  bool running=true;while(running){DWORD event=MsgWaitForMultipleObjectsEx(frameTimer_?1:0,frameTimer_?&frameTimer_:nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);if(event==WAIT_FAILED)return false;if(frameTimer_&&event==WAIT_OBJECT_0)timer();while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT){running=false;break;}bool child=m.hwnd!=w&&IsChild(w,m.hwnd);if(m.message==WM_KEYDOWN&&browser_&&(m.hwnd==browser_->window()||IsChild(browser_->window(),m.hwnd))){if(browser_->keyboard(m.hwnd,m.wParam))continue;if(m.wParam==VK_ESCAPE||m.wParam==VK_F11||((m.wParam=='B'||m.wParam=='O')&&GetKeyState(VK_CONTROL)<0)){key(m.wParam);continue;}TranslateMessage(&m);DispatchMessageW(&m);continue;}if(m.message==WM_KEYDOWN&&browser_&&(m.hwnd==browser_->trayWindow()||IsChild(browser_->trayWindow(),m.hwnd))){if(m.wParam==VK_ESCAPE||m.wParam==VK_F11||(m.wParam=='B'&&GetKeyState(VK_CONTROL)<0)){key(m.wParam);continue;}TranslateMessage(&m);DispatchMessageW(&m);continue;}if(m.message==WM_KEYDOWN&&child){wchar_t cls[64];GetClassNameW(m.hwnd,cls,64);bool combo=wcscmp(cls,WC_COMBOBOXW)==0;if(!combo&&key(m.wParam))continue;}TranslateMessage(&m);DispatchMessageW(&m);}}return true;
 }
};
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show){
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_STANDARD_CLASSES|ICC_BAR_CLASSES|ICC_TREEVIEW_CLASSES};InitCommonControlsEx(&cc);
 int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);std::vector<std::wstring> paths;std::wstring report;bool forceViewer=false;for(int i=1;i<argc;++i){if(std::wstring(argv[i])==L"--bench-report"&&i+1<argc)report=argv[++i];
#ifdef IR_TEST_HOOKS
  else if(std::wstring(argv[i])==L"--test-viewer")forceViewer=true;
#endif
  else paths.emplace_back(argv[i]);}LocalFree(argv);
 int code=0;try{App app(std::move(paths),report,forceViewer);if(!app.run(instance,show))code=1;}catch(...){MessageBoxW(nullptr,L"程序初始化失败，系统资源不足。",L"ImageFast",MB_ICONERROR);code=1;}CoUninitialize();return code;
}
