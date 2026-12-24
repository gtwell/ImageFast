#pragma once
#include "browser_model.h"
#include "loader.h"
#include "renderer.h"
#include "clipboard.h"
#include "archive.h"
#include "external_file.h"
#include <commctrl.h>
#include <set>
#include <deque>
#include <array>
namespace ir {
class Browser {
 struct Node {std::wstring path;bool loaded=false,pending=false,archive=false;};
 struct ScanJob {std::wstring path;uint64_t generation=0;HTREEITEM node=nullptr;FileSort sort=FileSort::Name;bool descending=false;int adjacent=0;BrowserFilter filter;bool external=false;};
 struct ScanResult {ScanJob job;std::vector<BrowserFile> files;std::vector<std::wstring> folders;std::wstring targetFolder,error,externalPath;};
 HWND window_=nullptr,tree_=nullptr,content_=nullptr,splitter_=nullptr,path_=nullptr,sortBox_=nullptr;
 HWND refresh_=nullptr,order_=nullptr,compare_=nullptr,sidebar_=nullptr,go_=nullptr,continuous_=nullptr;
 std::array<HWND,3> viewButtons_{};
 HWND showOther_=nullptr;bool showOtherFiles_=false;std::atomic<uint64_t> externalGeneration_{0};
 HWND search_=nullptr,typeFilter_=nullptr,shapeFilter_=nullptr,clearFilter_=nullptr;BrowserFilter filter_;bool dimensionsReady_=false;
 HWND tooltip_=nullptr,toolbarTip_=nullptr;std::wstring tooltipText_;
 struct TrayItem {std::wstring path;std::shared_ptr<Pixels> pixels;std::shared_ptr<Generation> token=std::make_shared<Generation>();};
 std::vector<TrayItem> trayItems_;HWND trayWindow_=nullptr,start_=nullptr,clear_=nullptr;std::array<HWND,4> remove_{};
 std::unique_ptr<Renderer> trayRenderer_;bool docked_=false;std::wstring trayNotice_;
 std::function<void()> browseRequested_;
 std::function<void()> layoutRequested_;
 std::function<void(const std::wstring&)> continuousOpened_;
 std::function<void(const std::wstring&,const std::wstring&)> fileChanged_;
 std::function<void(bool)> fileOperation_;
 HFONT font_=nullptr,iconFont_=nullptr;HBRUSH background_=nullptr;HIMAGELIST folderIcons_=nullptr;bool light_=false;
 std::shared_ptr<Pixels> folderPixels_;
 std::unique_ptr<Renderer> renderer_;std::unique_ptr<Loader> loader_;
 std::map<HTREEITEM,Node> nodes_;std::map<std::wstring,HTREEITEM> nodePaths_;
 std::vector<BrowserFile> allFiles_,files_;std::set<size_t> selected_;size_t focus_=0,anchor_=0;
 std::map<size_t,std::shared_ptr<Pixels>> thumbs_;std::set<size_t> pending_,prefetched_;
 std::shared_ptr<Generation> thumbsGeneration_=std::make_shared<Generation>();
 View singleView_;std::wstring singleViewPath_,singleError_;POINT singleLast_{};int singleWheelDelta_=0;unsigned singleEdge_=0,singleLoops_=0;ULONGLONG singleDue_=0;bool singleDragging_=false,singlePlaying_=true;
 std::atomic<uint64_t> scanGeneration_{0};std::atomic<bool> stop_{false};
 std::mutex mutex_;std::condition_variable cv_;std::deque<ScanJob> jobs_;std::vector<ScanResult> results_;std::thread worker_;
 std::wstring folder_,status_;float dpi_=1;int view_=0,scroll_=0,columns_=1,sidebarWidth_=250;bool sidebarVisible_=true,descending_=false,continuousFolders_=false,loading_=false,suppressTree_=false,splitting_=false,treePositionPending_=false;
 std::set<std::wstring> restoreSelection_;std::wstring restoreFocus_;
 std::wstring pendingFolderRefresh_;
#ifdef IR_TEST_HOOKS
 std::wstring explorerRequest_,externalRequest_;unsigned externalRequests_=0;
#endif
 FileSort sort_=FileSort::Name;
 std::function<void(std::vector<std::wstring>,bool,std::vector<std::wstring>,bool)> open_;
 static LRESULT CALLBACK proc(HWND,UINT,WPARAM,LPARAM);
 static LRESULT CALLBACK contentProc(HWND,UINT,WPARAM,LPARAM);
 static LRESULT CALLBACK splitterProc(HWND,UINT,WPARAM,LPARAM);
 static LRESULT CALLBACK trayProc(HWND,UINT,WPARAM,LPARAM);
 LRESULT trayMessage(UINT,WPARAM,LPARAM);void paintTray();void layoutTray();void removeTray(size_t);void startComparison();
 static LRESULT CALLBACK editProc(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
 LRESULT message(UINT,WPARAM,LPARAM);LRESULT contentMessage(UINT,WPARAM,LPARAM);
 void create();void layout();void paint();void updateScroll();void requestThumbs();void receive();void worker();
 void resetSingleView();void fitSingleView(const std::shared_ptr<Pixels>&);void zoomSingleView(double,float=-1,float=-1);void refineSingleView();void animateSingleView();
 void browseInternal(const std::wstring&folder,bool request,const std::wstring&focus={});
 void enqueue(ScanJob);HTREEITEM addNode(HTREEITEM,const std::wstring&);void reveal(const std::wstring&);void positionTree();void expand(HTREEITEM);
 void changeSort();void activate(bool append=false,bool directFullscreen=false);void selectAt(size_t,bool,bool);int hit(int,int);void ensureVisible();void advanceFolder(int);void applyAdjacent(ScanResult&);
 void openExternal(const std::wstring&);bool eligible(const BrowserFile&)const;
 void applyFilter(bool request=true);void filterChanged();void clearFilters();void copySelected(CopyKind);void copyPaths(const std::vector<std::wstring>&,CopyKind);void copyFolder(CopyKind);std::vector<std::wstring> selectedPaths()const;
 void rebuildTree();bool openFolderInExplorer(const std::wstring&);bool renamePath(const std::wstring&);bool recyclePaths(const std::vector<std::wstring>&);void renameFocused();void deleteSelected();void folderMenu(POINT);void fileMenu(POINT);
 float u(float n)const{return n*dpi_;}
 void redraw(){InvalidateRect(content_,nullptr,FALSE);}
public:
 Browser(HWND parent,std::function<void(std::vector<std::wstring>,bool,std::vector<std::wstring>,bool)> open);
 ~Browser();
 HWND window()const{return window_;}
 void resize(int x,int y,int width,int height,float dpi);
 void browse(const std::wstring&folder);
 void viewArchive(const std::wstring&path);
 void follow(const std::wstring&imagePath);
 void viewSingle(const std::wstring&imagePath);
 void show(bool visible);
 void dock(bool docked);void resizeTray(int x,int y,int width,int height);
 void onBrowseRequested(std::function<void()> callback){browseRequested_=std::move(callback);}
 void onLayoutRequested(std::function<void()> callback){layoutRequested_=std::move(callback);}
 void onContinuousOpened(std::function<void(const std::wstring&)> callback){continuousOpened_=std::move(callback);}
 void onFileOperation(std::function<void(bool)> callback){fileOperation_=std::move(callback);}
 void onFileChanged(std::function<void(const std::wstring&,const std::wstring&)> callback){fileChanged_=std::move(callback);}
 HWND trayWindow()const{return trayWindow_;}
 bool docked()const{return docked_;}
 int trayHeight()const{return trayItems_.empty()?52:116;}
 bool trayEmpty()const{return trayItems_.empty();}
 void stage(const std::vector<std::wstring>&paths);
 int trayIndex(const std::wstring&path)const;
 bool keyboard(HWND target,WPARAM key);
 bool advanceContinuous(int direction);
 bool renameFile(const std::wstring&path){return renamePath(path);}
 bool deleteFile(const std::wstring&path){return recyclePaths({path});}
 bool initialized()const{return !folder_.empty();}
 void settings(int view,int sort,bool descending,bool sidebar,int sidebarWidth=250,bool continuousFolders=false);
 void setLight(bool value);
 const std::wstring& folder()const{return folder_;}
 int view()const{return view_;}int sort()const{return int(sort_);}bool descending()const{return descending_;}bool sidebar()const{return sidebarVisible_;}int sidebarWidth()const{return sidebarWidth_;}bool continuousFolders()const{return continuousFolders_;}
};
}
