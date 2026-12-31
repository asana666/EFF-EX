#pragma once
#include "eiem_control_panel.h"
#include "eiem_zh_tw.h"
#include "eiem_gui_images.h"
#include "eiem_panel_theme.h"
#include "eiem_panel_widgets.h"
#include "eiem_panel_perf_view.h"
#include "eiem_version.h"
#include "../deps/imgui/imgui.h"
#include "../deps/imgui/imgui_impl_win32.h"
#include "../deps/imgui/imgui_impl_dx11.h"
#include <d3d11.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <wrl/client.h>
#include <limits>
#include <set>
#include <sstream>
#include <fstream>
#if defined(EIEM_STATIC_RUNTIME)
#pragma comment(lib,"bin/imgui-static/eiem_imgui.lib")
#pragma comment(lib,"bin/imgui-static/eiem_lua.lib")
#else
#pragma comment(lib,"bin/imgui/eiem_imgui.lib")
#pragma comment(lib,"bin/imgui/eiem_lua.lib")
#endif
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"comdlg32.lib")
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);

// Only the UI thread owns ImGui and its offscreen D3D device. GDI paints the
// window without advertising a second game swap chain to process-wide hooks.
namespace EiemControlPanel {
class Window {
  template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
  Store& store;HWND hwnd=nullptr;bool shown=false,win32Ready=false,rendererReady=false;
  ImGuiContext* gui=nullptr;
  D3D_DRIVER_TYPE graphicsDriver=D3D_DRIVER_TYPE_WARP;
  Ptr<ID3D11Device> device;
  Ptr<ID3D11DeviceContext> context;
  Ptr<ID3D11Texture2D> surface,readback;
  Ptr<ID3D11RenderTargetView> target;
  UINT surfaceWidth=0,surfaceHeight=0;
  std::vector<uint32_t> pixels;
  BITMAPINFO bitmap{};
  bool paintFailed=false;
  bool drewIns=false,authorOnly=false;
  std::shared_ptr<const Snapshot> view;
  std::shared_ptr<const PlaybackUpdate> playbackUpdate;
  const Snapshot::Playback& Playback(const std::string& id) const {
    return PlaybackFor(*view,playbackUpdate.get(),id);
  }
  EiemAnim::SessionClockSnapshot SessionClock(const EiemAnim::AnimSession& session) const {
    if(playbackUpdate&&playbackUpdate->stageSessionClocks){
      if(auto it=playbackUpdate->stageSessionClocks->find(session.id);it!=playbackUpdate->stageSessionClocks->end())
        return it->second;
    }
    const EiemAnim::AnimSession* eff=&session;
    if(session.syncMaster&&view){
      if(auto it=view->stageSessions.find(*session.syncMaster);it!=view->stageSessions.end())
        eff=&it->second;
    }
    return {eff->timelineId,eff->clock.time,eff->clock.duration,eff->clock.speed,eff->clock.paused};
  }
  const EiemAnim::StagePackagePrefs* StagePrefs(const std::string& pkgId) const noexcept {
    if(!view)return nullptr;
    auto it=view->stagePrefs.find(pkgId);
    return it==view->stagePrefs.end()?nullptr:&it->second;
  }
  std::weak_ptr<const std::vector<EiemDirectory::Package>> shapeVisibilityGraph;
  std::map<std::string,std::set<std::string>> shapeVisibility;
  const std::set<std::string>* hiddenShapes=nullptr;
  EiemGuiImages customImages;
  EiemGuiState customState;
  struct CustomPanel {
    EiemLuaUi script;
    uint64_t session;
    ULONGLONG queueNoticeUntil=0;
    CustomPanel(const std::string& id,EiemGuiState& state,uint64_t serial):script(id,&state,serial),session(serial){}
  };
  std::map<std::string,CustomPanel> custom;
  // An empty error denotes the panel limit, whose message follows the UI language.
  std::map<std::string,std::string> customErrors;
  ULONGLONG insQueueNoticeUntil=0;
  bool pendingTooltip=false;
  bool TooltipHovered(ImGuiHoveredFlags flags=0){
    const bool show=ImGui::IsItemHovered(flags|ImGuiHoveredFlags_DelayNormal);
    pendingTooltip|=!show&&ImGui::IsItemHovered(flags);
    return show;
  }
  UINT width=980,height=680;
  std::exception_ptr pendingError;
  bool layoutsDrawn=false,regionApplied=false;
  bool english=false,showSettings=false,showPerf=false,showGameUi=false;
  bool traditional=false; // EFF-EX: Traditional Chinese (eiem_zh_tw.h); never set together with english
  char gameUiFilter[160]{};
  EiemPanelTheme::Mode themeMode=EiemPanelTheme::Mode::Dark;
  float themeOpacity=0.96f;
  float panelOpacity=1.0f;
  float appliedPanelOpacity=-1.f;
  EiemPanelTheme::Palette palette=EiemPanelTheme::BuildPalette(EiemPanelTheme::Mode::Dark,0.96f);
  bool themeDirty=true;
  // EFF-EX studio pages. Settings and Perf stay upstream's header toggles (showSettings / showPerf) and
  // cover the current page while they are on.
  enum class StudioPage { Mods = 0, Materials = 1, Tattoo = 2, Body = 3, Face = 4, Attach = 5, Physics = 6 };
  StudioPage studioPage=StudioPage::Mods;
  // T1 Materials state
  EiemGlobalMaterials::Config matCfg;
  bool matCfgLoaded=false,matTargetAutoPicked=false;
  std::string selectedMatTarget; // "" = global, else character code e.g. "endminf"
  ULONGLONG saveMatAt=0,matNoticeUntil=0;
  std::string matNotice;
  int inspectorShaderIdx=0;
  char propFilter[64]={};
  // T2 Body Sculpt state
  EiemBodySculpt::Config bodyCfg;
  bool bodyCfgLoaded=false;
  bool& bodyTargetAutoPicked=matTargetAutoPicked;
  std::string& selectedBodyTarget=selectedMatTarget;
  ULONGLONG saveBodyAt=0,bodyNoticeUntil=0;
  std::string bodyNotice;
  int boneRigIdx=0;
  bool boneSkinnedOnly=true;
  char boneFilter[64]={};
  // T2 Face Studio state
  EiemFaceStudio::Config faceCfg;
  bool faceCfgLoaded=false;
  bool& faceTargetAutoPicked=matTargetAutoPicked;
  std::string& selectedFaceTarget=selectedMatTarget;
  ULONGLONG saveFaceAt=0,faceNoticeUntil=0;
  std::string faceNotice;
  char morphFilter[64]={},shapeFilter[64]={};
  bool morphActiveOnly=false,shapeActiveOnly=false;
  // T2 Global Attachments state
  EiemGlobalAttachments::Config attachCfg;
  bool attachCfgLoaded=false;
  uint64_t attachCfgSyncedRev=0;
  uint64_t lastSeenAlignSeq=0;
  int attachAlignZoneIdx=0;
  bool& attachTargetAutoPicked=matTargetAutoPicked;
  std::string& selectedAttachTarget=selectedMatTarget;
  ULONGLONG saveAttachAt=0,attachNoticeUntil=0;
  std::string attachNotice;
  // EFF-EX Built-in Physics Studio state (Chest + Glute inertia + Glute walk bounce)
  EiemPhysicsStudio::Config physCfg;
  bool physCfgLoaded=false;
  bool& physTargetAutoPicked=matTargetAutoPicked;
  std::string& selectedPhysTarget=selectedMatTarget;
  ULONGLONG savePhysicsAt=0,physNoticeUntil=0;
  std::string physNotice;
  ULONGLONG globalScanNoticeUntil=0;
  std::string globalScanNotice;
  int quickAttachBoneIdx=0;
  char newGamePrefabPath[256]={};
  char attachPartFilter[96]={};  // EFF-EX: Mod Part accessory picker filter
  float fontSize=17.f,appliedFontSize=0.f;
  bool miniHudEnabled=false;
  int miniHudCorner=1; // 0=TopLeft, 1=TopRight, 2=BottomLeft, 3=BottomRight
  float headerHeightPx=42.f;
  float headerControlsLeftX=980.f;
  bool allowHeaderCaptionDrag=true;
  EiemPanelPerfView::UiState perfUi{};
  std::shared_ptr<const EiemPerf::PerfSnapshot> perfView;
  // Independent click-through translucent Mini Perf HUD surface (lazy-created only when enabled)
  static constexpr UINT kHudWidth=320, kHudHeight=88;
  HWND hudHwnd=nullptr;
  ImGuiContext* hudGui=nullptr;
  bool hudBackendInit=false, hudRendererReady=false, hudShown=false;
  Ptr<ID3D11Texture2D> hudSurface, hudReadback;
  Ptr<ID3D11RenderTargetView> hudTarget;
  std::vector<uint32_t> hudPixels;
  uint64_t hudLastPerfVer=0;
  int hudLastThemeMode=-1, hudLastCorner=-1;
  float hudLastOpacity=-1.f;
  bool hudLastEnglish=false,hudLastTraditional=false;
  RECT hudLastGameRect{};
  int savedAudioMixMode=1;
  double savedAudioMaxDist=20.0;
  bool savedStandInCloth=true;
  bool hasSavedAudioMixMode=false,hasSavedAudioMaxDist=false,hasSavedStandInCloth=false;
  int savedForceLodMode=0;
  bool savedForceLodClothFace=true;
  bool hasSavedForceLodMode=false,hasSavedForceLodClothFace=false;
  bool rememberUid=false; // EFF-EX: keep the Hide UID switch across game restarts (off = hidden at every start)
  std::string savedCharacter,selectedTab="appearance";
  std::string parameterPackage;
  std::string selectedActionPackage,selectedActionItem;
  const EiemCharacterMods::Group* activeActionsGroup=nullptr;
  std::map<EiemCharacterMods::Category,std::string> lastGroupByCategory;
  char scopeFilter[128]{};
  char modFilter[128]{};
  char appearanceFilter[128]{};
  char parameterFilter[128]{};
  char actionSelectorFilter[96]{};
  std::string actionSelectorPackFilter;
  std::map<EiemAnim::AnimSessionId,std::string> groupCollectionFilter;
  char stageTimelineFilter[96]{};
  std::map<EiemAnim::AnimSessionId,bool> groupCardOpen;
  std::map<EiemAnim::StageKey,uint64_t> lastAutoFillDraftRev;
  std::map<std::string,std::array<char,96>> pickerFilters;
  bool onlyLiveCharacters=false;
  int effectsFilterMode=0;
  bool effectsIncludeBundled=false;
  bool effectsIncludeBundledExplicit=false;
  bool restoreCharacter=false,restoreTab=false;
  ULONGLONG nextCharacterRestoreAt=0;
  UINT insWidth=980,insHeight=680;
  ULONGLONG saveLayoutAt=0;
  std::vector<RECT> appliedRegion;
  const char* Localized(const char* chinese,const char* translated) const {
    return english?translated:EiemZhTw::Text(chinese);
  }
  enum class Language {Simplified,Traditional,English};
  Language CurrentLanguage() const noexcept {
    return english?Language::English:traditional?Language::Traditional:Language::Simplified;
  }
  void SetLanguage(Language next) {
    english=next==Language::English;
    traditional=next==Language::Traditional;
    EiemZhTw::SetActive(traditional);
    cachedActionsSnap=nullptr;
    cachedAllStageActionsSnap=nullptr;
    cachedAllStageActions.clear();
    if(hwnd)UpdateWindowTitle();
  }
  void ApplyPanelOpacity() noexcept {
    if(!hwnd)return;
    const float clamped=std::clamp(panelOpacity,0.25f,1.0f);
    if(std::fabs(clamped-appliedPanelOpacity)<0.002f)return;
    appliedPanelOpacity=clamped;
    const LONG_PTR ex=GetWindowLongPtrW(hwnd,GWL_EXSTYLE);
    if(clamped>=0.999f){
      if(ex&WS_EX_LAYERED){
        SetLayeredWindowAttributes(hwnd,0,255,LWA_ALPHA);
        SetWindowLongPtrW(hwnd,GWL_EXSTYLE,ex&~WS_EX_LAYERED);
      }
    }else{
      if(!(ex&WS_EX_LAYERED)){
        SetWindowLongPtrW(hwnd,GWL_EXSTYLE,ex|WS_EX_LAYERED);
      }
      const BYTE alpha=BYTE(std::clamp(int(std::lround(clamped*255.f)),64,255));
      SetLayeredWindowAttributes(hwnd,0,alpha,LWA_ALPHA);
    }
  }
  void UpdateWindowTitle(){
    SetWindowTextW(hwnd,english?L"EFF Mod Controls":L"EFF Mod 控制");
  }
  const char* QueueFullMessage() const {
    return Localized(u8"操作队列已满，本次操作未提交。请稍后重试。","The command queue is full. Please try again.");
  }
  void RegisterInsSettings(){
    ImGuiSettingsHandler handler;
    handler.TypeName="EFF";
    handler.TypeHash=ImHashStr(handler.TypeName);
    handler.UserData=this;
    handler.ReadOpenFn=[](ImGuiContext*,ImGuiSettingsHandler* settings,const char* name)->void*{
      return strcmp(name,"Ins")==0?settings->UserData:nullptr;
    };
    handler.ReadLineFn=[](ImGuiContext*,ImGuiSettingsHandler*,void* entry,const char* line){
      auto& panel=*static_cast<Window*>(entry);
      unsigned w=0,h=0;
      if(sscanf(line,"Size=%u,%u",&w,&h)==2&&w>=420&&h>=320&&w<=32767&&h<=32767){
        panel.insWidth=std::min(w,UINT(std::max(420,GetSystemMetrics(SM_CXMAXTRACK))));
        panel.insHeight=std::min(h,UINT(std::max(320,GetSystemMetrics(SM_CYMAXTRACK))));
      }
      if(strcmp(line,"Language=en")==0)panel.SetLanguage(Language::English);
      if(strcmp(line,"Language=zh-CN")==0)panel.SetLanguage(Language::Simplified);
      if(strcmp(line,"Language=zh-TW")==0)panel.SetLanguage(Language::Traditional);
      if(strncmp(line,"CharacterHex=",13)==0){
        std::string hex=line+13,decoded;
        if(hex.size()<=8192&&hex.size()%2==0){
          auto digit=[](char c)->int {if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;return -1;};
          bool valid=true;
          for(size_t i=0;i<hex.size();i+=2){int high=digit(hex[i]),low=digit(hex[i+1]);if(high<0||low<0){valid=false;break;}decoded.push_back(char(high*16+low));}
          if(valid){panel.savedCharacter=std::move(decoded);panel.restoreCharacter=true;}
        }
      }
      if(strncmp(line,"Tab=",4)==0){
        const std::string tab=line+4;
        if(tab=="appearance"||tab=="animation"||tab=="keys"||tab=="parameters"||tab=="author"){
          panel.selectedTab=tab=="author"?"parameters":tab;panel.restoreTab=true;
        }
      }
      if(strcmp(line,"Settings=1")==0)panel.showSettings=true;
      if(strcmp(line,"Settings=0")==0)panel.showSettings=false;
      int mixMode=1;
      if(sscanf(line,"StageAudioMixMode=%d",&mixMode)==1&&mixMode>=0&&mixMode<=2){
        panel.savedAudioMixMode=mixMode;panel.hasSavedAudioMixMode=true;
      }
      double maxDist=20.0;
      if(sscanf(line,"StageAudioMaxDist=%lf",&maxDist)==1&&std::isfinite(maxDist)&&maxDist>=5.0&&maxDist<=60.0){
        panel.savedAudioMaxDist=maxDist;panel.hasSavedAudioMaxDist=true;
      }
      int standInCloth=1;
      if(sscanf(line,"StageStandInCloth=%d",&standInCloth)==1&&(standInCloth==0||standInCloth==1)){
        panel.savedStandInCloth=(standInCloth!=0);panel.hasSavedStandInCloth=true;
      }
      float parsedFont=17.f;
      if(sscanf(line,"FontSize=%f",&parsedFont)==1&&std::isfinite(parsedFont)&&parsedFont>=12.f&&parsedFont<=28.f){
        panel.fontSize=std::round(parsedFont*2.f)*0.5f;
      }
      if(strcmp(line,"Theme=light")==0){panel.themeMode=EiemPanelTheme::Mode::Light;panel.themeDirty=true;}
      if(strcmp(line,"Theme=dark")==0){panel.themeMode=EiemPanelTheme::Mode::Dark;panel.themeDirty=true;}
      float parsedOpacity=0.96f;
      if(sscanf(line,"Opacity=%f",&parsedOpacity)==1&&std::isfinite(parsedOpacity)&&parsedOpacity>=0.72f&&parsedOpacity<=1.0f){
        panel.themeOpacity=parsedOpacity;panel.themeDirty=true;
      }
      float parsedPanelOpacity=1.0f;
      if(sscanf(line,"PanelOpacity=%f",&parsedPanelOpacity)==1&&std::isfinite(parsedPanelOpacity)&&parsedPanelOpacity>=0.25f&&parsedPanelOpacity<=1.0f){
        panel.panelOpacity=parsedPanelOpacity;
      }
      int parsedHud=0;
      if(sscanf(line,"MiniHud=%d",&parsedHud)==1&&(parsedHud==0||parsedHud==1)){
        panel.miniHudEnabled=(parsedHud!=0);
      }
      int parsedCorner=1;
      if(sscanf(line,"MiniHudCorner=%d",&parsedCorner)==1&&parsedCorner>=0&&parsedCorner<=3){
        panel.miniHudCorner=parsedCorner;
      }
      int parsedLodMode=0;
      if(sscanf(line,"ForceLodMode=%d",&parsedLodMode)==1&&parsedLodMode>=0&&parsedLodMode<=2){
        panel.savedForceLodMode=parsedLodMode;panel.hasSavedForceLodMode=true;
      }
      int parsedLodCloth=1;
      if(sscanf(line,"ForceLodClothFace=%d",&parsedLodCloth)==1&&(parsedLodCloth==0||parsedLodCloth==1)){
        panel.savedForceLodClothFace=(parsedLodCloth!=0);panel.hasSavedForceLodClothFace=true;
      }
      // EFF-EX: the line exists only while "remember" is ticked. Its value was already applied by
      // ApplySavedStartup; a window recreated mid-session must not undo the current switch.
      if(strcmp(line,"HideUid=0")==0||strcmp(line,"HideUid=1")==0)panel.rememberUid=true;
    };
    handler.ApplyAllFn=[](ImGuiContext*,ImGuiSettingsHandler* settings){
      auto& panel=*static_cast<Window*>(settings->UserData);
      panel.store.forceLod.WriteOverrides(
          {EiemForceLod::ClampMode(panel.savedForceLodMode),panel.savedForceLodClothFace},
          panel.hasSavedForceLodMode,panel.hasSavedForceLodClothFace,true);
    };
    handler.WriteAllFn=[](ImGuiContext*,ImGuiSettingsHandler* settings,ImGuiTextBuffer* output){
      const auto& panel=*static_cast<Window*>(settings->UserData);
      std::string hex;
      constexpr char digits[]="0123456789abcdef";
      for(unsigned char c:panel.savedCharacter){hex.push_back(digits[c>>4]);hex.push_back(digits[c&15]);}
      output->appendf("[EFF][Ins]\nSize=%u,%u\nLanguage=%s\nCharacterHex=%s\nTab=%s\nSettings=%d\nFontSize=%.1f\nTheme=%s\nOpacity=%.2f\nPanelOpacity=%.2f\nMiniHud=%d\nMiniHudCorner=%d\n",
                      panel.insWidth,panel.insHeight,panel.english?"en":panel.traditional?"zh-TW":"zh-CN",hex.c_str(),
                      panel.selectedTab.c_str(),int(panel.showSettings),panel.fontSize,
                      panel.themeMode==EiemPanelTheme::Mode::Light?"light":"dark",
                      panel.themeOpacity,panel.panelOpacity,int(panel.miniHudEnabled),panel.miniHudCorner);
      if(panel.hasSavedAudioMixMode)output->appendf("StageAudioMixMode=%d\n",panel.savedAudioMixMode);
      if(panel.hasSavedAudioMaxDist)output->appendf("StageAudioMaxDist=%.2f\n",panel.savedAudioMaxDist);
      if(panel.hasSavedStandInCloth)output->appendf("StageStandInCloth=%d\n",int(panel.savedStandInCloth));
      if(panel.hasSavedForceLodMode)output->appendf("ForceLodMode=%d\n",panel.savedForceLodMode);
      if(panel.hasSavedForceLodClothFace)output->appendf("ForceLodClothFace=%d\n",int(panel.savedForceLodClothFace));
      if(panel.rememberUid)output->appendf("HideUid=%d\n",int(panel.store.gameUi.Read().hideUid));
      output->append("\n");
    };
    ImGui::AddSettingsHandler(&handler);
  }
  void LoadGuiSettings(){
    if(store.guiSettingsPath.empty())return;
    std::ifstream input(store.guiSettingsPath,std::ios::binary|std::ios::ate);
    if(!input)return;
    const auto size=input.tellg();
    if(size<0||size>std::streamoff(1024*1024)){
      store.Report("stage=gui-settings-load reason=invalid-file");return;
    }
    std::string data(static_cast<size_t>(size),'\0');input.seekg(0);
    if(!data.empty()&&!input.read(data.data(),static_cast<std::streamsize>(size))){
      store.Report("stage=gui-settings-load reason=read-failed");return;
    }
    ImGui::LoadIniSettingsFromMemory(data.data(),data.size());
    customState.RememberLoadedWindowSettings();
    auto submitInit=[&](Action act,double val){
      Command cmd;
      cmd.action=act;
      cmd.value=val;
      cmd.isInit=true;
      store.Submit(std::move(cmd));
    };
    if(hasSavedAudioMixMode)submitInit(Action::AudioMixMode,double(savedAudioMixMode));
    if(hasSavedAudioMaxDist)submitInit(Action::AudioMaxDist,savedAudioMaxDist);
    if(hasSavedStandInCloth)submitInit(Action::StageStandInClothToggle,savedStandInCloth?1.0:0.0);
    store.miniHudEnabled.store(miniHudEnabled,std::memory_order_relaxed);
    store.Report("stage=gui-settings-loaded bytes="+std::to_string(data.size()));
  }
  void SaveGuiSettings(){
    if(!gui||store.guiSettingsPath.empty())return;
    ImGui::GetIO().WantSaveIniSettings=false;
    saveLayoutAt=0;
    try{
      size_t size=0;const char* data=ImGui::SaveIniSettingsToMemory(&size);
      EiemFileIo::WriteTextAtomic(store.guiSettingsPath, std::string_view(data ? data : "", size));
    }catch(const std::exception& error){
      store.Report(std::string("stage=gui-settings-save reason=")+error.what());
    }
  }
  void SetAuthorOnly(bool value){
    if(authorOnly==value)return;
    if(IsZoomed(hwnd))ShowWindow(hwnd,SW_RESTORE);
    authorOnly=value;
    const DWORD visible=DWORD(GetWindowLongPtrW(hwnd,GWL_STYLE))&WS_VISIBLE;
    const DWORD style=visible|(authorOnly?WS_POPUP:insStyle);
    SetWindowLongPtrW(hwnd,GWL_STYLE,style);
    // Frameless Ins uses WM_NCCALCSIZE=0 so client rect equals outer rect in both modes.
    SetWindowPos(hwnd,HWND_TOPMOST,0,0,int(insWidth),int(insHeight),
      SWP_NOMOVE|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    if(!authorOnly)SetWindowRgn(hwnd,nullptr,TRUE);
    regionApplied=false;
  }
  void ApplyAuthorRegion(){
    if(!authorOnly||!gui)return;
    auto rects=customState.ActiveCustomRects();
    auto* notice=ImGui::FindWindowByName("##EFF command queue");
    if(notice&&notice->Active&&!notice->Hidden)rects.push_back(EiemGuiState::ClippedRect(*notice));
    if(regionApplied&&rects.size()==appliedRegion.size()&&std::equal(rects.begin(),rects.end(),appliedRegion.begin(),
       [](const RECT& a,const RECT& b){return EqualRect(&a,&b)!=FALSE;}))return;
    HRGN combined=CreateRectRgn(0,0,0,0);
    if(!combined)return;
    for(const auto& rect:rects){
      HRGN part=CreateRectRgn(rect.left,rect.top,rect.right,rect.bottom);
      if(!part)continue;
      CombineRgn(combined,combined,part,RGN_OR);DeleteObject(part);
    }
    if(SetWindowRgn(hwnd,combined,TRUE)){appliedRegion=std::move(rects);regionApplied=true;}
    else DeleteObject(combined);
  }
  void Check(HRESULT result,const char* stage) {
#ifdef EIEM_PANEL_TEST
    if(store.graphicsFailure){auto injected=store.graphicsFailure(stage);if(FAILED(injected))result=injected;}
#endif
    if(SUCCEEDED(result))return;
    std::ostringstream message;message<<"stage="<<stage<<" hr=0x"<<std::hex<<uint32_t(result);
    if(device)message<<" removed=0x"<<uint32_t(device->GetDeviceRemovedReason());
    throw std::runtime_error(message.str());
  }
  static constexpr UINT_PTR resizeTimer=1;
  static constexpr DWORD insStyle=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_MAXIMIZEBOX;
  std::string holdPackage,holdName;
#ifdef EIEM_PANEL_TEST
  std::map<std::tuple<Action,std::string,std::string>,RECT> testItems;
  std::vector<std::tuple<int,int,bool>> testMouse;
  float testScrollMax=0;
  bool testCaptureBackground=false;
  UINT testBackgroundX=0,testBackgroundY=0,testBackgroundAlpha=0;
#endif
  void Item(Action action,const std::string& package,const std::string& name={}) {
#ifdef EIEM_PANEL_TEST
    auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
    testItems[{action,package,name}]={LONG(a.x),LONG(a.y),LONG(b.x),LONG(b.y)};
#else
    (void)action;(void)package;(void)name;
#endif
  }
  void StopHold() {
    if(!holdName.empty())Send(Action::Hold,holdPackage,holdName,0);
    holdPackage.clear();holdName.clear();
  }
  bool Send(Action action,const std::string& package,const std::string& name={},double value=0) {
    if(!view)return false;
    Command cmd;
    cmd.revision=view->revision;
    cmd.scope=view->scope;
    cmd.action=action;
    cmd.package=package;
    cmd.name=name;
    cmd.value=value;
    if(store.Submit(std::move(cmd)))return true;
    QueueFull(insQueueNoticeUntil,"insMod=",package);
    return false;
  }
  bool SendPayload(Action action,EiemAnim::CommandPayload payload,const std::string& package={},
                   const std::string& name={},double value=0) {
    if(!view)return false;
    Command cmd;
    cmd.revision=view->revision;
    cmd.scope=view->scope;
    cmd.action=action;
    cmd.package=package;
    cmd.name=name;
    cmd.value=value;
    cmd.payload=std::move(payload);
    if(store.Submit(std::move(cmd)))return true;
    QueueFull(insQueueNoticeUntil,"insMod=",package);
    return false;
  }
  void QueueFull(ULONGLONG& noticeUntil,const char* source,const std::string& package) {
    const auto now=GetTickCount64();
    if(now>=noticeUntil)store.Report(std::string(source)+package+" reason=command-queue-full");
    noticeUntil=now+4000;
  }
  void DrawQueueNotice(bool ins) {
    const auto now=GetTickCount64();
    if(!(ins&&now<insQueueNoticeUntil)&&std::none_of(custom.begin(),custom.end(),[&](const auto& row){
      return now<row.second.queueNoticeUntil;
    }))return;
    ImGui::SetNextWindowPos({float(width)/2,12},ImGuiCond_Always,{.5f,0});
    if(ImGui::Begin("##EFF command queue",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoInputs|
        ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_AlwaysAutoResize)){
      ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
      ImGui::PushTextWrapPos(std::max(180.f,float(width)-48.f));
      ImGui::TextUnformatted(QueueFullMessage());
      ImGui::PopTextWrapPos();
    }
    ImGui::End();
  }
  void ApplyThemeAndFont(float px){
    const float clamped=std::clamp(std::round(px*2.f)*0.5f,12.f,28.f);
    fontSize=clamped;
    palette=EiemPanelTheme::BuildPalette(themeMode,themeOpacity);
    if(hwnd){
      const BOOL dark=(themeMode==EiemPanelTheme::Mode::Dark)?TRUE:FALSE;
      DwmSetWindowAttribute(hwnd,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
    }
    if(!gui)return;
    ImGui::SetCurrentContext(gui);
    EiemPanelTheme::ApplyImGuiStyle(palette,clamped);
    appliedFontSize=clamped;
    themeDirty=false;
  }
  void ApplyFontSize(float px){ ApplyThemeAndFont(px); }
  void SyncPerfSampleLevel(bool gameReady,bool videoCg) noexcept {
    uint8_t lvl=0;
    if(!videoCg&&gameReady){
      if(store.open.load(std::memory_order_relaxed)&&showPerf)lvl=2;
      else if(miniHudEnabled)lvl=1;
    }
    store.perfSampleLevel.store(lvl,std::memory_order_relaxed);
  }
  void WrappedTooltip(const char* text) const {
    if(!text||!*text)return;
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(std::clamp(float(width)*0.72f,220.f,440.f));
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
  }
  static void TextDisabledWrapped(const char* text){
    ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s",text);
    ImGui::PopStyleColor();
  }
  static void TextColoredWrapped(const ImVec4& color,const char* text){
    ImGui::PushStyleColor(ImGuiCol_Text,color);
    ImGui::TextWrapped("%s",text);
    ImGui::PopStyleColor();
  }
  static float CalcButtonWidth(const char* label,bool smallBtn=false){
    const auto& style=ImGui::GetStyle();
    const float padX=smallBtn?style.FramePadding.x:style.FramePadding.x;
    return ImGui::CalcTextSize(label,nullptr,true).x+2.f*padX+2.f;
  }
  static float CalcCheckboxWidth(const char* label){
    const auto& style=ImGui::GetStyle();
    return ImGui::GetFrameHeight()+style.ItemInnerSpacing.x+ImGui::CalcTextSize(label,nullptr,true).x+4.f;
  }
  static float CalcRadioWidth(const char* label){
    return CalcCheckboxWidth(label);
  }
  static bool FlowSameLine(float nextWidth){
    const float spacing=ImGui::GetStyle().ItemSpacing.x;
    const float rightEdge=ImGui::GetCursorScreenPos().x+ImGui::GetContentRegionAvail().x;
    if(ImGui::GetItemRectMax().x+spacing+nextWidth<=rightEdge){
      ImGui::SameLine();
      return true;
    }
    return false;
  }
  static void AlignControlRight(float width){
    const float space=ImGui::GetContentRegionAvail().x-width;
    if(space>0.f)ImGui::SetCursorPosX(ImGui::GetCursorPosX()+space);
  }
  static bool CheckboxWrapped(const char* id,const char* label,bool* value,bool alignRight=false){
    const float avail=ImGui::GetContentRegionAvail().x;
    float width=CalcCheckboxWidth(label);
    if(alignRight){
      // The wrapped layout reserves extra space. Match the native checkbox bounds instead.
      const float text=ImGui::CalcTextSize(label,nullptr,true).x;
      width=ImGui::GetFrameHeight()+(text>0.f?ImGui::GetStyle().ItemInnerSpacing.x+text:0.f);
    }
    if(width<=avail){
      if(alignRight)AlignControlRight(width);
      std::string full=std::string(label)+"##"+id;
      return ImGui::Checkbox(full.c_str(),value);
    }
    ImGui::BeginGroup();
    std::string boxId=std::string("##cb_")+id;
    bool changed=ImGui::Checkbox(boxId.c_str(),value);
    ImGui::SameLine(0.f,ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::BeginGroup();
    ImGui::TextWrapped("%s",label);
    ImGui::EndGroup();
    if(ImGui::IsItemClicked()){*value=!*value;changed=true;}
    ImGui::EndGroup();
    return changed;
  }
  int GripSize() const {return MulDiv(20,int(GetDpiForWindow(hwnd)),96);}
  static LRESULT CALLBACK Procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    auto* self=reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(msg==WM_NCCREATE){self=static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);self->hwnd=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
    if(!self)return DefWindowProcW(hwnd,msg,wp,lp);
    if(msg==WM_NCCALCSIZE&&wp==TRUE&&!self->authorOnly){
      if(IsZoomed(hwnd)){
        auto* params=reinterpret_cast<NCCALCSIZE_PARAMS*>(lp);
        const UINT dpi=GetDpiForWindow(hwnd);
        const int pad=GetSystemMetricsForDpi(SM_CXSIZEFRAME,dpi)+GetSystemMetricsForDpi(SM_CXPADDEDBORDER,dpi);
        params->rgrc[0].left+=pad;
        params->rgrc[0].top+=pad;
        params->rgrc[0].right-=pad;
        params->rgrc[0].bottom-=pad;
      }
      return 0;
    }
    if(msg==WM_GETMINMAXINFO){
      auto info=reinterpret_cast<MINMAXINFO*>(lp);
      info->ptMinTrackSize={420,320};
      return 0;
    }
    if(msg==WM_NCHITTEST&&!self->authorOnly){
      POINT p{static_cast<short>(LOWORD(lp)),static_cast<short>(HIWORD(lp))};
      ScreenToClient(hwnd,&p);
      RECT client{};GetClientRect(hwnd,&client);
      if(!IsZoomed(hwnd)){
        const int grip=self->GripSize();
        const int edge=4;
        if(p.x>=client.right-grip&&p.y>=client.bottom-grip)return HTBOTTOMRIGHT;
        const bool left=p.x<edge, right=p.x>=client.right-edge;
        const bool top=p.y<edge, bottom=p.y>=client.bottom-edge;
        if(top&&left)return HTTOPLEFT;
        if(top&&right)return HTTOPRIGHT;
        if(bottom&&left)return HTBOTTOMLEFT;
        if(left)return HTLEFT;
        if(right)return HTRIGHT;
        if(top)return HTTOP;
        if(bottom)return HTBOTTOM;
      }
      // Custom glass header bar drag zone (only when no popup/custom overlay covers it)
      if(self->allowHeaderCaptionDrag&&p.y>=0&&p.y<LONG(self->headerHeightPx)&&p.x<LONG(self->headerControlsLeftX)){
        return HTCAPTION;
      }
      return HTCLIENT;
    }
    // The native move/resize loop owns message dispatch until the drag ends.
    // Keep rendering here on the UI thread, including swap-chain resizing.
    if(msg==WM_ENTERSIZEMOVE){self->StopHold();SetTimer(hwnd,resizeTimer,16,nullptr);return 0;}
    if(msg==WM_EXITSIZEMOVE){KillTimer(hwnd,resizeTimer);return 0;}
    if(msg==WM_TIMER&&wp==resizeTimer){
      try{if(self->rendererReady)self->Tick();}catch(...){self->pendingError=std::current_exception();KillTimer(hwnd,resizeTimer);}
      return 0;
    }
    if(msg==WM_DESTROY)KillTimer(hwnd,resizeTimer);
    if(self->gui){ImGui::SetCurrentContext(self->gui);if(ImGui_ImplWin32_WndProcHandler(hwnd,msg,wp,lp))return 1;}
    if(msg==WM_CLOSE){self->store.Close();self->StopHold();self->Visible(false);return 0;}
    if(msg==WM_SIZE&&wp!=SIZE_MINIMIZED){
      self->width=LOWORD(lp);self->height=HIWORD(lp);
      if(!self->authorOnly&&wp==SIZE_RESTORED&&self->width>=420&&self->height>=320&&
         (self->insWidth!=self->width||self->insHeight!=self->height)){
        self->insWidth=self->width;self->insHeight=self->height;
        self->saveLayoutAt=GetTickCount64()+500;
      }
      return 0;
    }
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_PAINT){self->Paint();return 0;}
    return DefWindowProcW(hwnd,msg,wp,lp);
  }
  static const char* DriverName(D3D_DRIVER_TYPE driver){return driver==D3D_DRIVER_TYPE_WARP?"warp":"hardware";}
  static D3D_DRIVER_TYPE OtherDriver(D3D_DRIVER_TYPE driver){
    return driver==D3D_DRIVER_TYPE_WARP?D3D_DRIVER_TYPE_HARDWARE:D3D_DRIVER_TYPE_WARP;
  }
  using CreateD3D11DeviceFn = decltype(&D3D11CreateDevice);
  static CreateD3D11DeviceFn ResolveSystemD3D11CreateDevice() noexcept {
    // Resolve D3D11CreateDevice directly from System32 so the offscreen WARP/GDI
    // panel bypasses any game-local proxy d3d11.dll (e.g. 3DMigoto/EFMI/ReShade).
    static CreateD3D11DeviceFn cached = []() noexcept -> CreateD3D11DeviceFn {
      wchar_t path[MAX_PATH + 16]{};
      const UINT len = GetSystemDirectoryW(path, MAX_PATH);
      if (len > 0 && len < MAX_PATH) {
        size_t pos = len;
        if (path[pos - 1] != L'\\') path[pos++] = L'\\';
        static constexpr wchar_t kDll[] = L"d3d11.dll";
        std::memcpy(path + pos, kDll, sizeof(kDll));
        if (HMODULE sys = LoadLibraryW(path)) {
          if (auto fn = reinterpret_cast<CreateD3D11DeviceFn>(
                  GetProcAddress(sys, "D3D11CreateDevice"))) {
            return fn;
          }
        }
      }
      return &D3D11CreateDevice;
    }();
    return cached;
  }
  void Graphics(D3D_DRIVER_TYPE driver) {
    store.Report(std::string("stage=device-create backend=gdi driver=")+DriverName(driver));
    Check(ResolveSystemD3D11CreateDevice()(nullptr,driver,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context),"device-create");
    store.Report(std::string("stage=device-created backend=gdi driver=")+DriverName(driver));
  }
  HRESULT MapStagingRead(ID3D11Texture2D* staging,D3D11_MAPPED_SUBRESOURCE& mapped,ULONGLONG timeoutMs=250ULL) noexcept {
    if(!context||!staging)return E_POINTER;
    // WARP runs in-process on CPU RAM with zero GPU queue wait; HARDWARE uses bounded
    // DO_NOT_WAIT polling so a stalled GPU driver or overlay hook can never hang forever.
    if(graphicsDriver==D3D_DRIVER_TYPE_WARP){
      return context->Map(staging,0,D3D11_MAP_READ,0,&mapped);
    }
    context->Flush();
    const ULONGLONG deadline=GetTickCount64()+timeoutMs;
    for(;;){
      const HRESULT hr=context->Map(staging,0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&mapped);
      if(hr!=DXGI_ERROR_WAS_STILL_DRAWING)return hr;
      if(device){
        const HRESULT removed=device->GetDeviceRemovedReason();
        if(FAILED(removed))return removed;
      }
      if(GetTickCount64()>=deadline)return DXGI_ERROR_WAS_STILL_DRAWING;
      Sleep(1);
    }
  }
  void ReleaseMiniHudGraphics() noexcept {
    if(hudGui){
      ImGui::SetCurrentContext(hudGui);
      if(hudBackendInit){ImGui_ImplDX11_Shutdown();hudBackendInit=false;}
      hudRendererReady=false;
    }
    if(gui)ImGui::SetCurrentContext(gui);
    hudTarget.Reset();hudReadback.Reset();hudSurface.Reset();
  }
  void DestroyMiniHud() noexcept {
    ReleaseMiniHudGraphics();
    if(hudGui){ImGui::DestroyContext(hudGui);hudGui=nullptr;}
    if(gui)ImGui::SetCurrentContext(gui);
    if(hudHwnd){DestroyWindow(hudHwnd);hudHwnd=nullptr;}
    hudShown=false;
    hudLastPerfVer=0;
    hudLastOpacity=-1.f;
  }
  void HideMiniHud() noexcept {
    if(hudHwnd&&hudShown){ShowWindow(hudHwnd,SW_HIDE);hudShown=false;}
  }
  bool EnsureMiniHudReady() {
    if(!device||!context)return false;
    if(!hudHwnd){
      WNDCLASSW wc{};wc.lpfnWndProc=DefWindowProcW;wc.hInstance=GetModuleHandleW(nullptr);
      wc.lpszClassName=L"EFF_MiniPerfHud";
      RegisterClassW(&wc);
      hudHwnd=CreateWindowExW(
          WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,
          wc.lpszClassName,L"EFF HUD",WS_POPUP,
          0,0,int(kHudWidth),int(kHudHeight),nullptr,nullptr,wc.hInstance,nullptr);
      if(!hudHwnd)return false;
    }
    if(!hudGui){
      hudGui=ImGui::CreateContext();
      ImGui::SetCurrentContext(hudGui);
      auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;
      io.DisplaySize={float(kHudWidth),float(kHudHeight)};
      char windows[MAX_PATH]{};GetWindowsDirectoryA(windows,MAX_PATH);
      const char* fontCandidates[]={"/Fonts/msyh.ttc","/Fonts/msyh.ttf","/Fonts/simhei.ttf","/Fonts/segoeui.ttf"};
      for(const char* rel:fontCandidates){
        auto fontPath=std::string(windows)+rel;
        if(std::filesystem::is_regular_file(std::filesystem::u8path(fontPath))){
          io.Fonts->AddFontFromFileTTF(fontPath.c_str(),15.f);
          break;
        }
      }
      if(gui)ImGui::SetCurrentContext(gui);
    }
    if(!hudRendererReady){
      ImGui::SetCurrentContext(hudGui);
      try{
        if(!hudBackendInit){
          if(!ImGui_ImplDX11_Init(device.Get(),context.Get())){
            if(gui)ImGui::SetCurrentContext(gui);
            return false;
          }
          hudBackendInit=true;
        }
        hudRendererReady=ImGui_ImplDX11_CreateDeviceObjects();
      }catch(...){
        if(hudBackendInit){ImGui_ImplDX11_Shutdown();hudBackendInit=false;}
        hudRendererReady=false;
        if(gui)ImGui::SetCurrentContext(gui);
        throw;
      }
      if(gui)ImGui::SetCurrentContext(gui);
      if(!hudRendererReady)return false;
    }
    if(!hudTarget){
      D3D11_TEXTURE2D_DESC desc{};
      desc.Width=kHudWidth;desc.Height=kHudHeight;desc.MipLevels=1;desc.ArraySize=1;
      desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;
      desc.BindFlags=D3D11_BIND_RENDER_TARGET;
      if(FAILED(device->CreateTexture2D(&desc,nullptr,&hudSurface)))return false;
      if(FAILED(device->CreateRenderTargetView(hudSurface.Get(),nullptr,&hudTarget)))return false;
      desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
      if(FAILED(device->CreateTexture2D(&desc,nullptr,&hudReadback)))return false;
      hudPixels.resize(size_t(kHudWidth)*kHudHeight);
    }
    return true;
  }
  void TickMiniHud(HWND game,bool videoCg) {
    struct CtxGuard {
      ImGuiContext* restore;
      ~CtxGuard(){ if(restore)ImGui::SetCurrentContext(restore); }
    } ctxGuard{gui};
    HWND fg=GetForegroundWindow();
    const bool appFocused=(fg==game||fg==hwnd);
    const bool want=miniHudEnabled&&!videoCg&&IsWindow(game)&&!IsIconic(game)&&appFocused&&device&&context;
    if(!want){HideMiniHud();return;}
    if(!EnsureMiniHudReady()){
      HideMiniHud();
      if(device&&FAILED(device->GetDeviceRemovedReason()))
        throw std::runtime_error("stage=hud-device-removed");
      return;
    }
    RECT gr{};
    if(!GetClientRect(game,&gr))return;
    POINT tl{gr.left,gr.top},br{gr.right,gr.bottom};
    ClientToScreen(game,&tl);ClientToScreen(game,&br);
    RECT screenGame{tl.x,tl.y,br.x,br.y};
    const uint64_t curVer=store.PerfVersion();
    const bool rectChanged=!EqualRect(&screenGame,&hudLastGameRect);
    const bool visualChanged=!hudShown||curVer!=hudLastPerfVer||
                             int(themeMode)!=hudLastThemeMode||
                             miniHudCorner!=hudLastCorner||english!=hudLastEnglish||traditional!=hudLastTraditional||
                             std::fabs(themeOpacity-hudLastOpacity)>0.005f;
    if(!rectChanged&&!visualChanged)return;
    hudLastGameRect=screenGame;
    const int margin=14;
    int hx=screenGame.left+margin, hy=screenGame.top+margin;
    if(miniHudCorner==1||miniHudCorner==3)hx=std::max<int>(screenGame.left+margin,screenGame.right-int(kHudWidth)-margin);
    if(miniHudCorner==2||miniHudCorner==3)hy=std::max<int>(screenGame.top+margin,screenGame.bottom-int(kHudHeight)-margin);
    if(visualChanged){
      auto snap=store.ReadPerf();
      ImGui::SetCurrentContext(hudGui);
      auto& io=ImGui::GetIO();
      io.DisplaySize={float(kHudWidth),float(kHudHeight)};
      io.DeltaTime=0.25f;
      ImGui_ImplDX11_NewFrame();
      ImGui::NewFrame();
      EiemPanelPerfView::DrawMiniPerfHud(snap.get(),palette,english,float(kHudWidth),float(kHudHeight));
      ImGui::Render();
      D3D11_VIEWPORT vp{0.f,0.f,float(kHudWidth),float(kHudHeight),0.f,1.f};
      context->RSSetViewports(1,&vp);
      const float clear[4]={0,0,0,0};
      auto* rt=hudTarget.Get();
      context->OMSetRenderTargets(1,&rt,nullptr);
      context->ClearRenderTargetView(rt,clear);
      ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
      context->OMSetRenderTargets(0,nullptr,nullptr);
      context->CopyResource(hudReadback.Get(),hudSurface.Get());
      D3D11_MAPPED_SUBRESOURCE mapped{};
      const HRESULT mapHr=MapStagingRead(hudReadback.Get(),mapped);
      if(FAILED(mapHr)){
        if(gui)ImGui::SetCurrentContext(gui);
        if(FAILED(device->GetDeviceRemovedReason()))
          throw std::runtime_error("stage=hud-readback-device-removed");
        if(mapHr==DXGI_ERROR_WAS_STILL_DRAWING)
          throw std::runtime_error("stage=hud-readback-timeout");
        throw std::runtime_error("stage=hud-readback-map");
      }
      if(mapped.pData&&mapped.RowPitch>=kHudWidth*4){
        // ImGui_ImplDX11 outputs already-premultiplied BGRA on a (0,0,0,0) cleared RT;
        // clamp RGB <= A for UpdateLayeredWindow contract without double-premultiplying.
        const auto* src=static_cast<const unsigned char*>(mapped.pData);
        for(UINT y=0;y<kHudHeight;++y){
          const auto* row=reinterpret_cast<const uint32_t*>(src+size_t(y)*mapped.RowPitch);
          auto* dst=hudPixels.data()+size_t(y)*kHudWidth;
          for(UINT x=0;x<kHudWidth;++x){
            const uint32_t px=row[x];
            const uint32_t a=(px>>24)&0xFFu;
            const uint32_t r=std::min((px>>16)&0xFFu,a);
            const uint32_t g=std::min((px>>8)&0xFFu,a);
            const uint32_t b=std::min(px&0xFFu,a);
            dst[x]=(a<<24)|(r<<16)|(g<<8)|b;
          }
        }
      }
      context->Unmap(hudReadback.Get(),0);
      if(gui)ImGui::SetCurrentContext(gui);
      HDC screenDc=GetDC(nullptr);
      if(screenDc){
        HDC memDc=CreateCompatibleDC(screenDc);
        if(memDc){
          BITMAPINFO bi{};
          bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
          bi.bmiHeader.biWidth=LONG(kHudWidth);
          bi.bmiHeader.biHeight=-LONG(kHudHeight);
          bi.bmiHeader.biPlanes=1;
          bi.bmiHeader.biBitCount=32;
          bi.bmiHeader.biCompression=BI_RGB;
          void* bits=nullptr;
          HBITMAP bmp=CreateDIBSection(memDc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
          if(bmp&&bits){
            std::memcpy(bits,hudPixels.data(),hudPixels.size()*sizeof(uint32_t));
            HGDIOBJ old=SelectObject(memDc,bmp);
            POINT ptDst{hx,hy};
            SIZE sz{LONG(kHudWidth),LONG(kHudHeight)};
            POINT ptSrc{0,0};
            BLENDFUNCTION bf{AC_SRC_OVER,0,BYTE(std::clamp(int(std::lround(themeOpacity*255.f)),180,255)),AC_SRC_ALPHA};
            UpdateLayeredWindow(hudHwnd,screenDc,&ptDst,&sz,memDc,&ptSrc,0,&bf,ULW_ALPHA);
            SelectObject(memDc,old);
          }
          if(bmp)DeleteObject(bmp);
          DeleteDC(memDc);
        }
        ReleaseDC(nullptr,screenDc);
      }
      if(!hudShown){ShowWindow(hudHwnd,SW_SHOWNOACTIVATE);hudShown=true;}
      hudLastPerfVer=curVer;
      hudLastThemeMode=int(themeMode);
      hudLastCorner=miniHudCorner;
      hudLastOpacity=themeOpacity;
      hudLastEnglish=english;hudLastTraditional=traditional;
    }else{
      SetWindowPos(hudHwnd,HWND_TOPMOST,hx,hy,0,0,SWP_NOSIZE|SWP_NOACTIVATE);
    }
  }
  void ReleaseGraphics() {
    ReleaseMiniHudGraphics();
    custom.clear();
    customImages.Clear();
    if(gui)ImGui::SetCurrentContext(gui);
    if(rendererReady){ImGui_ImplDX11_Shutdown();rendererReady=false;}
    if(context){context->ClearState();}
    target.Reset();readback.Reset();surface.Reset();context.Reset();device.Reset();
  }
  void RenderTarget() {
    if(target&&surfaceWidth==width&&surfaceHeight==height)return;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=width;desc.Height=height;desc.MipLevels=1;desc.ArraySize=1;
    desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    Ptr<ID3D11Texture2D> nextSurface,nextReadback;
    Ptr<ID3D11RenderTargetView> nextTarget;
    Check(device->CreateTexture2D(&desc,nullptr,&nextSurface),"offscreen-texture");
    Check(device->CreateRenderTargetView(nextSurface.Get(),nullptr,&nextTarget),"render-target");
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    Check(device->CreateTexture2D(&desc,nullptr,&nextReadback),"readback-texture");
    pixels.resize(size_t(width)*height);
    bitmap={};bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bitmap.bmiHeader.biWidth=LONG(width);bitmap.bmiHeader.biHeight=-LONG(height);
    bitmap.bmiHeader.biPlanes=1;bitmap.bmiHeader.biBitCount=32;bitmap.bmiHeader.biCompression=BI_RGB;
    target=std::move(nextTarget);surface=std::move(nextSurface);readback=std::move(nextReadback);
    surfaceWidth=width;surfaceHeight=height;
  }
  void ReadFrame(){
    context->OMSetRenderTargets(0,nullptr,nullptr);
    context->CopyResource(readback.Get(),surface.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    const auto result=MapStagingRead(readback.Get(),mapped);
    struct Unmap {
      ID3D11DeviceContext* context;
      ID3D11Texture2D* texture;
      ~Unmap(){if(texture)context->Unmap(texture,0);}
    } unmap{context.Get(),SUCCEEDED(result)?readback.Get():nullptr};
    Check(result,"frame-readback");
    const auto stride=size_t(surfaceWidth)*sizeof(uint32_t);
    if(!mapped.pData||mapped.RowPitch<stride)throw std::runtime_error("stage=frame-readback reason=invalid-row-pitch");
    const auto* source=static_cast<const unsigned char*>(mapped.pData);
    for(UINT y=0;y<surfaceHeight;++y)
      std::memcpy(pixels.data()+size_t(y)*surfaceWidth,source+size_t(y)*mapped.RowPitch,stride);
  }
  void Paint(){
    PAINTSTRUCT paint{};
    const auto dc=BeginPaint(hwnd,&paint);
    if(dc&&!pixels.empty()){
      const auto rows=StretchDIBits(dc,0,0,int(surfaceWidth),int(surfaceHeight),0,0,int(surfaceWidth),int(surfaceHeight),
        pixels.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
      paintFailed=rows==int(GDI_ERROR);
    }
    EndPaint(hwnd,&paint);
  }
  static std::string Label(const EiemDirectory::Package& p){return ModLabel(p);}
  static bool EffectToggle(const EiemDirectory::Package& p,const std::string& variable){
    return std::any_of(p.effects.begin(),p.effects.end(),[&](const auto& row){return row.second.variable==variable;});
  }
  bool SliderWithNumber(const char* label,double& value,double low,double high,
                        const char* format,Action action,const std::string& package,const std::string& name){
    ImGui::PushID(int(action));
    if(!name.empty())ImGui::PushID(name.c_str());
    ImGui::TextWrapped("%s",label);
    // ImGui asserts outside this range. The numeric input still supports the
    // author's full domain and uses the usual runtime validation.
    constexpr double sliderLimit=std::numeric_limits<double>::max()/2.0;
    const bool canSlide=low>=-sliderLimit&&high<=sliderLimit;
    float inputWidth=-1.f;
    bool changed=false;
    if(canSlide){
      const float width=ImGui::GetContentRegionAvail().x;
      const float numberWidth=ImGui::CalcTextSize("-0.000000").x+2*ImGui::GetStyle().FramePadding.x;
      const float spacing=ImGui::GetStyle().ItemSpacing.x;
      const bool inlineNumber=width>=2*numberWidth+spacing;
      ImGui::SetNextItemWidth(inlineNumber?width-numberWidth-spacing:-1.f);
      changed=ImGui::SliderScalar("##slider",ImGuiDataType_Double,&value,&low,&high,format,ImGuiSliderFlags_NoInput);
      Item(action,package,name);
      if(inlineNumber){ImGui::SameLine();inputWidth=numberWidth;}
    }
    ImGui::SetNextItemWidth(inputWidth);
    const bool typed=ImGui::InputDouble("##number",&value,0,0,"%.9g");
    Item(action,package,name+"##number");
    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",Localized(u8"直接输入数值","Enter a value"));
    if(!name.empty())ImGui::PopID();
    ImGui::PopID();
    return typed||changed;
  }
  void Parameter(const EiemDirectory::Package& p,const EiemControlProgram::Parameter& d,const std::string& type,const std::string& label,bool alignRight=false){
    double actual=Playback(p.id).effective.at(d.variable);
    const bool readOnly=d.IsReadOnly();
    double value=readOnly?actual:view->values.at(p.id).at(d.variable);
    ImGui::BeginDisabled(readOnly);bool changed=false;
    if(type=="checkbox"||(type.empty()&&d.type==EiemControlProgram::Type::Boolean)){bool b=value!=0;changed=CheckboxWrapped(d.variable.c_str(),label.c_str(),&b,alignRight);value=b?1:0;}
    else if(type=="number"){ImGui::TextWrapped("%s",label.c_str());ImGui::SetNextItemWidth(-1);changed=ImGui::InputDouble("##value",&value,0,0,"%.6g");}
    else changed=SliderWithNumber(label.c_str(),value,d.softMin,d.softMax,"%.4g",Action::Value,p.id,d.variable);
    if(d.type==EiemControlProgram::Type::Integer)value=std::round(value);
    if(changed)Send(Action::Value,p.id,d.variable,value);
    if(type=="number"||type=="checkbox"||(type.empty()&&d.type==EiemControlProgram::Type::Boolean))Item(Action::Value,p.id,d.variable);
    ImGui::EndDisabled();
    if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)){
      ImGui::BeginTooltip();
      ImGui::PushTextWrapPos(std::clamp(float(width)*0.72f,220.f,440.f));
      ImGui::TextUnformatted(d.variable.c_str());
      ImGui::Text(Localized(u8"设定值: %.6g","Set value: %.6g"),view->values.at(p.id).at(d.variable));
      ImGui::Text(Localized(u8"生效值: %.6g","Effective value: %.6g"),actual);
      if(d.computed)ImGui::TextUnformatted(Localized(u8"由表达式计算（只读）","Computed from an expression (read-only)"));
      else if(d.springDriven)ImGui::TextUnformatted(Localized(u8"由弹簧物理驱动（只读）","Driven by [Spring] dynamics (read-only)"));
      else {
        const auto& animation=Playback(p.id).clips;
        for(const auto& clip:p.shapeAnimations)
          if(clip.second.tracks.count(d.variable)&&animation.at(clip.first).playing)
            ImGui::Text(Localized(u8"动画驱动: %s","Animated by: %s"),clip.first.c_str());
      }
      if(!d.description.empty())ImGui::TextWrapped("%s",d.description.c_str());
      ImGui::PopTextWrapPos();
      ImGui::EndTooltip();
    }
    if(readOnly||actual!=view->values.at(p.id).at(d.variable)){
      char effBuf[160];
      std::snprintf(effBuf,sizeof(effBuf),Localized(u8"生效值: %.6g%s","Effective value: %.6g%s"),actual,
        d.computed?Localized(u8"（表达式）"," (expression)"):(d.springDriven?Localized(u8"（弹簧）"," (spring)"):Localized(u8"（动画）"," (animation)")));
      TextDisabledWrapped(effBuf);
    }
  }
  int StageRuntimeMode(const EiemDirectory::Package& p,const std::string& stageId) const {
    if(const auto* pr=StagePrefs(p.id);pr&&pr->hasModeOverride)
      return pr->nextGroupMode==EiemAnim::StageMode::Free?1:0;
    if(view&&view->stageGlobal.defaultStageMode==EiemAnim::StageMode::Free)return 1;
    if(p.program&&!stageId.empty()){
      if(auto st=p.program->stages.find(stageId);st!=p.program->stages.end())
        return st->second.mode==EiemControlProgram::Program::Stage::Mode::Free?1:0;
    }
    return 0;
  }
  bool SessionAllowsTransform(const EiemDirectory::Package& p,const EiemAnim::AnimSession& session) const {
    if(!session.stage)return false;
    const bool isReplace=(session.stage->mode==EiemAnim::StageMode::Replace);
    if(p.program){
      if(auto st=p.program->stages.find(session.stage->stageId);st!=p.program->stages.end())
        return st->second.EffectiveAllowTransform(isReplace);
    }
    return !isReplace;
  }
  bool SlotDefaultVisible(const EiemDirectory::Package& p,const EiemControlProgram::Program::ActorSlot& slotDef) const {
    if(!slotDef.visible)return true;
    try{return slotDef.visible->Evaluate(Playback(p.id).effective)!=0.0;}
    catch(...){return true;}
  }
  void DrawSessionReplaceStatus(const EiemAnim::AnimSession& session){
    if(!session.stage||session.stage->mode!=EiemAnim::StageMode::Replace)return;
    if(session.stage->waitingForLead){
      TextColoredWrapped(ImVec4(1.0f,0.78f,0.30f,1.0f),Localized(
          u8"等待目标入场：当前场景未命中该角色（支持主控/小队/NPC/剧情/UI，角色加载或入场后将自动原位替换），也可切换至自由模式。",
          "Waiting for target: actor not yet in scene (auto-replaces Squad/World/NPC/Story/UI on hit), or switch to Free Mode."));
    }else{
      TextColoredWrapped(ImVec4(0.45f,0.92f,0.58f,1.0f),Localized(
          u8"已命中在场目标（主控/NPC/UI 同步原位替换播放中）",
          "Target matched (live World/NPC/UI in-place replace active)"));
    }
  }
  void DrawStageModeSelector(const EiemDirectory::Package& p,const std::string& stageId){
    const int mode=StageRuntimeMode(p,stageId);
    ImGui::PushID(("stage_mode_"+stageId).c_str());
    const char* repLbl=Localized(u8"替换模式（默认）","Replace Mode (Default)");
    const char* freeLbl=Localized(u8"自由模式","Free Mode");
    int nextMode=mode;
    if(ImGui::RadioButton(repLbl,mode==0))nextMode=0;
    Item(Action::StageModeSet,p.id,"replace");
    FlowSameLine(CalcRadioWidth(freeLbl));
    if(ImGui::RadioButton(freeLbl,mode==1))nextMode=1;
    Item(Action::StageModeSet,p.id,"free");
    if(nextMode!=mode){
      const auto m=nextMode==1?EiemAnim::StageMode::Free:EiemAnim::StageMode::Replace;
      SendPayload(Action::StageModeSet,EiemAnim::CmdStageModeSet{m},p.id,stageId,double(nextMode));
    }
    if(mode==0){
      TextDisabledWrapped(Localized(
          u8"下一组使用替换模式：命中在场主角色后原位替换并跟随移动（修改此处不影响下方正在播放的组）。",
          "Next group uses Replace Mode: replaces & follows live lead (changing this never affects active groups)."));
    }else{
      TextDisabledWrapped(Localized(
          u8"下一组使用自由模式：独立生成自由舞台并开启 3D 轴向/旋转环摆位（修改此处不影响下方正在播放的组）。",
          "Next group uses Free Mode: spawns independent actors with 3D gizmo placement (never affects active groups)."));
    }
    bool standInCloth=view->stageGlobal.standInClothEnabled;
    if(CheckboxWrapped("standin_cloth",Localized(u8"启用替身布料物理（4~7人编舞关闭可提帧）","Enable Stand-In Cloth Physics (disable for 4-7+ actor FPS)"),&standInCloth)){
      savedStandInCloth=standInCloth;hasSavedStandInCloth=true;saveLayoutAt=GetTickCount64()+500;
      Send(Action::StageStandInClothToggle,{},{},standInCloth?1.0:0.0);
    }
    Item(Action::StageStandInClothToggle,{});
    ImGui::PopID();
  }
  bool TimelineHasCamera(const EiemDirectory::Package& p,const std::string& timelineId) const {
    if(!p.program||timelineId.empty()||!p.program->timelines.count(timelineId))return false;
    const auto& def=p.program->timelines.at(timelineId);
    for(const auto& raw:def.clips){
      for(const auto& cand:p.program->PlaybackCandidates(raw)){
        auto it=p.shapeAnimations.find(cand);
        if(it!=p.shapeAnimations.end()&&it->second.HasCamera())return true;
      }
    }
    return false;
  }
  bool TimelineHasAudio(const EiemDirectory::Package& p,const std::string& timelineId) const {
    if(!p.program)return false;
    auto tlIt=p.program->timelines.find(timelineId);
    if(tlIt==p.program->timelines.end())return false;
    for(const auto& raw:tlIt->second.clips){
      for(const auto& cand:p.program->PlaybackCandidates(raw)){
        auto it=p.shapeAnimations.find(cand);
        if(it!=p.shapeAnimations.end()&&it->second.HasAudio())return true;
      }
    }
    return false;
  }
  void DrawStageSessionTransformControls(const EiemDirectory::Package& p,const EiemAnim::AnimSession& session){
    if(!session.stage||!SessionAllowsTransform(p,session))return;
    const auto sid=session.id;
    const std::string sidTag="s"+std::to_string(sid.value);
    const auto tf=session.stage->transform;
    const bool freeActive=(view->stageGlobal.gizmoTarget&&*view->stageGlobal.gizmoTarget==sid);
    using Op=EiemAnim::StageTransformOp;
    auto sendTf=[&](Op op,double v){
      SendPayload(Action::StageSessionTransformSet,EiemAnim::CmdStageTransform{sid,op,v},p.id,sidTag,v);
    };
    ImGui::PushID("group_tf");
    char hdr[112];
    if(freeActive)
      std::snprintf(hdr,sizeof(hdr),"%s",Localized(u8"位置与朝向 [3D 拖动/旋转环已开启]###tf_hdr","Position & Rotation [3D Drag/Ring ON]###tf_hdr"));
    else
      std::snprintf(hdr,sizeof(hdr),"%s",Localized(u8"微调位置与朝向###tf_hdr","Fine-Tune Position & Rotation###tf_hdr"));
    if(ImGui::TreeNode(hdr)){
      bool wantFree=freeActive;
      if(CheckboxWrapped("free_move",Localized(u8"开启 3D 轴向与旋转环（自适应地形）","Enable 3D Axes & Yaw Ring (Terrain Snap)"),&wantFree))
        SendPayload(Action::StageFreeMoveToggle,EiemAnim::CmdStageSessionToggle{sid,wantFree},p.id,sidTag,wantFree?1.0:0.0);
      Item(Action::StageFreeMoveToggle,p.id,sidTag);
      if(TooltipHovered())
        WrappedTooltip(Localized(
            u8"3D 舞台精确摆放操作：\n• 鼠标左键拖红(X)/蓝(Z)轴：沿单轴平移（贴地保持当前离地高度）\n• 鼠标左键拖绿(Y)轴：自由垂直升降（支持摆放到高台/台阶/空中）\n• 鼠标左键拖角色/中心圆环内：贴地自由平移\n• 鼠标左键拖脚底发光圆环：旋转整组朝向\n• 短按右键 / Enter / Esc：确认退出（按住右键可正常转游戏镜头）\n• 键盘备用：方向键/IJKL平移 · U/O旋转 · PgUp/PgDn升降 · Home移至镜头前 · End重置",
            "3D Stage Placement Gizmo:\n• Left-drag Red(X)/Blue(Z) axes: single-axis slide (terrain-adaptive)\n• Left-drag Green(Y) axis: free vertical lift/lower\n• Left-drag actor / center ring: ground-snapped free move\n• Left-drag ground ring: rotate group yaw\n• Short RMB / Enter / Esc: confirm & exit (hold RMB to orbit camera)\n• Keyboard fallback: Arrows/IJKL move, U/O rotate, PgUp/PgDn height, Home front, End reset"));

      const char* bFwd=Localized(u8"↑前","Fwd");
      const char* bBack=Localized(u8"↓后","Back");
      const char* bLeft=Localized(u8"←左","Left");
      const char* bRight=Localized(u8"→右","Right");
      const char* bGround=Localized(u8"贴地","Snap Ground");
      const char* bFront=Localized(u8"移至镜头前","Snap Front");
      const char* bReset=Localized(u8"重置","Reset");
      if(ImGui::SmallButton(bFwd))sendTf(Op::NudgeForward,0.25);
      FlowSameLine(CalcButtonWidth(bBack,true));
      if(ImGui::SmallButton(bBack))sendTf(Op::NudgeForward,-0.25);
      FlowSameLine(CalcButtonWidth(bLeft,true));
      if(ImGui::SmallButton(bLeft))sendTf(Op::NudgeRight,-0.25);
      FlowSameLine(CalcButtonWidth(bRight,true));
      if(ImGui::SmallButton(bRight))sendTf(Op::NudgeRight,0.25);
      FlowSameLine(CalcButtonWidth(bGround,true));
      if(ImGui::SmallButton(bGround))sendTf(Op::SnapGround,0.0);
      FlowSameLine(CalcButtonWidth(bFront,true));
      if(ImGui::SmallButton(bFront))sendTf(Op::SnapFront,2.6);
      FlowSameLine(CalcButtonWidth(bReset,true));
      if(ImGui::SmallButton(bReset))sendTf(Op::Reset,0.0);

      double yaw=tf.yawDeg;
      ImGui::PushID("tf_yaw");
      if(SliderWithNumber(Localized(u8"朝向旋转 (°)","Rotation Yaw (°)"),yaw,-180.0,180.0,"%.1f°",
                          Action::StageSessionTransformSet,p.id,sidTag+"_yaw"))
        sendTf(Op::SetYaw,yaw);
      ImGui::PopID();

      double dy=tf.dy;
      ImGui::PushID("tf_dy");
      if(SliderWithNumber(Localized(u8"高度偏移 Y (m)","Height Y (m)"),dy,-2.0,5.0,"%.2f m",
                          Action::StageSessionTransformSet,p.id,sidTag+"_dy"))
        sendTf(Op::SetDy,dy);
      ImGui::PopID();

      double dx=tf.dx, dz=tf.dz;
      ImGui::PushID("tf_dx");
      if(SliderWithNumber(Localized(u8"水平偏移 X (m)","Offset X (m)"),dx,-15.0,15.0,"%.2f m",
                          Action::StageSessionTransformSet,p.id,sidTag+"_dx"))
        sendTf(Op::SetDx,dx);
      ImGui::PopID();
      ImGui::PushID("tf_dz");
      if(SliderWithNumber(Localized(u8"水平偏移 Z (m)","Offset Z (m)"),dz,-15.0,15.0,"%.2f m",
                          Action::StageSessionTransformSet,p.id,sidTag+"_dz"))
        sendTf(Op::SetDz,dz);
      ImGui::PopID();

      ImGui::TreePop();
    }
    ImGui::PopID();
  }
  template<typename EmitFn>
  void DrawActorPickerCore(const EiemDirectory::Package& p,const std::string& baseSlotId,
                           const std::string& pickerKey,const std::string& currentSrc,
                           const std::string& rigProfileBadge,bool isDraft,
                           Action assignAct,const std::string& itemTag,
                           const std::string& label,const std::string& description,
                           EmitFn&& emitAssign){
    const auto& program=*p.program;
    const auto slotDefIt=program.actorSlots.find(baseSlotId);
    const std::string defaultSrc=slotDefIt!=program.actorSlots.end()?slotDefIt->second.defaultSource:std::string{};
    const bool allowSquad=slotDefIt!=program.actorSlots.end()&&slotDefIt->second.allowSquad;
    const bool allowGame=slotDefIt!=program.actorSlots.end()&&slotDefIt->second.allowGame;
    const auto* namesMap=(view&&view->displayNames)?view->displayNames.get():nullptr;

    const std::vector<StageActorChoice>* perSlotChoices=nullptr;
    if(auto cIt=view->stageChoices.perSlotOverrides.find({p.id,baseSlotId});
       cIt!=view->stageChoices.perSlotOverrides.end()&&!cIt->second.empty()){
      perSlotChoices=&cIt->second;
    }
    const auto* globalSquad=(!perSlotChoices&&allowSquad&&view->stageChoices.squadChoices)?view->stageChoices.squadChoices.get():nullptr;
    const auto* globalGame=(!perSlotChoices&&allowGame&&view->stageChoices.gameChoices)?view->stageChoices.gameChoices.get():nullptr;

    auto findPreview=[&]()->std::string{
      if(currentSrc.empty()){
        return isDraft?std::string(Localized(u8"自动分配","Auto-pick"))
                      :std::string(Localized(u8"选择角色","Select actor"));
      }
      if(currentSrc=="none"||currentSrc=="hidden")return std::string(Localized(u8"隐藏","Hidden"));
      if(perSlotChoices){
        for(const auto& ch:*perSlotChoices)if(ch.id==currentSrc)return ch.label;
      }else{
        if(globalSquad)for(const auto& ch:*globalSquad)if(ch.id==currentSrc)return ch.label;
        if(globalGame)for(const auto& ch:*globalGame)if(ch.id==currentSrc)return ch.label;
        if(currentSrc.rfind("game:",0)==0)
          return EiemCharacterMods::TargetDisplayLabel(currentSrc.substr(5),english,namesMap);
      }
      return currentSrc;
    };
    std::string preview=findPreview();
    if(!isDraft&&!rigProfileBadge.empty())preview+="  ["+rigProfileBadge+"]";

    ImGui::PushID(pickerKey.c_str());
    ImGui::TextWrapped("%s",label.c_str());
    ImGui::SetNextItemWidth(-1);
    const bool opened=ImGui::BeginCombo("##actor_picker",preview.c_str());
    Item(assignAct,p.id,itemTag);
    if(opened){
      if(pickerFilters.size()>256&&!pickerFilters.count(pickerKey))pickerFilters.clear();
      auto& filterBuf=pickerFilters[pickerKey];
      const size_t approxCount=perSlotChoices?perSlotChoices->size():
          (1+(globalSquad?globalSquad->size():0)+(globalGame?globalGame->size():0));
      if(approxCount>6||allowGame){
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##actor_filter",
            Localized(u8"搜索名称或角色代号...","Search name or actor ID..."),
            filterBuf.data(),filterBuf.size());
      }else{
        filterBuf[0]='\0';
      }
      std::string rawNeedle=filterBuf.data();
      while(!rawNeedle.empty()&&std::isspace(static_cast<unsigned char>(rawNeedle.front())))rawNeedle.erase(rawNeedle.begin());
      while(!rawNeedle.empty()&&std::isspace(static_cast<unsigned char>(rawNeedle.back())))rawNeedle.pop_back();
      std::string needle=rawNeedle;
      std::transform(needle.begin(),needle.end(),needle.begin(),[](unsigned char c){return char(std::tolower(c));});
      bool exactMatch=false;
      auto drawChoice=[&](const std::string& cid,const std::string& clbl){
        if(!needle.empty()){
          std::string hay=clbl+" "+cid;
          std::transform(hay.begin(),hay.end(),hay.begin(),[](unsigned char c){return char(std::tolower(c));});
          if(hay.find(needle)==std::string::npos)return;
          if(cid=="game:"+needle)exactMatch=true;
        }
        ImGui::PushID(cid.empty()?"__auto__":cid.c_str());
        const bool selected=cid==currentSrc;
        if(ImGui::Selectable(clbl.c_str(),selected)&&!selected)emitAssign(cid);
        Item(assignAct,p.id,itemTag+":"+cid);
        if(selected)ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      };
      if(isDraft)drawChoice("",Localized(u8"自动分配","Auto-pick"));
      if(perSlotChoices){
        for(const auto& ch:*perSlotChoices)drawChoice(ch.id,ch.label);
      }else{
        drawChoice("none",Localized(u8"隐藏","Hidden"));
        if(globalSquad)for(const auto& ch:*globalSquad)drawChoice(ch.id,ch.label);
        bool sawDefault=false;
        if(globalGame){
          for(const auto& ch:*globalGame){
            if(ch.id==defaultSrc)sawDefault=true;
            drawChoice(ch.id,ch.label);
          }
        }
        if(!sawDefault&&defaultSrc.rfind("game:",0)==0){
          drawChoice(defaultSrc,EiemCharacterMods::TargetDisplayLabel(defaultSrc.substr(5),english,namesMap));
        }
      }
      if(allowGame&&!needle.empty()&&!exactMatch&&needle.size()>=2&&needle.size()<=48&&
         std::all_of(needle.begin(),needle.end(),[](unsigned char c){
           return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_';
         })){
        ImGui::Separator();
        const std::string customId="game:"+needle;
        const std::string customLabel=std::string(Localized(u8"按代号加载干员: ","Load operator by ID: "))+needle;
        if(ImGui::Selectable(customLabel.c_str(),false)){
          emitAssign(customId);
          filterBuf[0]='\0';
        }
        Item(assignAct,p.id,itemTag+":"+customId);
      }
      ImGui::EndCombo();
    }
    if(!description.empty()&&TooltipHovered())
      WrappedTooltip(description.c_str());
    ImGui::PopID();
  }
  void DrawDraftActorPicker(const EiemDirectory::Package& p,const std::string& stageId,
                            const std::string& baseSlotId,const std::string& label,
                            const std::string& description={}){
    const EiemAnim::StageDraftSlotKey dk{p.id,stageId,baseSlotId};
    std::string cur;
    if(auto it=view->stageDraft.slots.find(dk);it!=view->stageDraft.slots.end())cur=it->second.source;
    const std::string pKey="draft_"+p.id+"_"+stageId+"_"+baseSlotId;
    const std::string tag=stageId+"/"+baseSlotId;
    DrawActorPickerCore(p,baseSlotId,pKey,cur,{},true,Action::StageDraftSlotAssign,tag,label,description,
        [&](const std::string& cid){
          SendPayload(Action::StageDraftSlotAssign,EiemAnim::CmdStageDraftAssign{dk,cid},p.id,tag);
        });
  }
  void DrawSessionActorPicker(const EiemDirectory::Package& p,const EiemAnim::AnimSession& session,
                              const std::string& baseSlotId,const std::string& label,
                              const std::string& description={}){
    const auto& program=*p.program;
    const auto defIt=program.actorSlots.find(baseSlotId);
    std::string cur=defIt!=program.actorSlots.end()?defIt->second.defaultSource:std::string{};
    std::string prof;
    if(session.stage){
      if(auto it=session.stage->slots.find(baseSlotId);it!=session.stage->slots.end()){
        if(!it->second.source.empty())cur=it->second.source;
        if(!program.rigProfiles.empty())prof=it->second.rigProfile;
      }
    }
    const EiemAnim::StageSlotKey sk{session.id,baseSlotId};
    const std::string pKey="sess_"+std::to_string(session.id.value)+"_"+baseSlotId;
    const std::string tag="s"+std::to_string(session.id.value)+"/"+baseSlotId;
    DrawActorPickerCore(p,baseSlotId,pKey,cur,prof,false,Action::StageSlotAssign,tag,label,description,
        [&](const std::string& cid){
          SendPayload(Action::StageSlotAssign,EiemAnim::CmdStageSlotAssign{sk,cid},p.id,tag);
        });
  }
  void DrawDraftSlotPickers(const EiemDirectory::Package& p,const EiemControlProgram::Program::Stage& stage){
    const auto& program=*p.program;
    std::vector<std::string> actorSlots,extraAttachSlots;
    bool anyEmptyActor=false;
    for(const auto& sId:stage.slots){
      auto defIt=program.actorSlots.find(sId);
      if(defIt==program.actorSlots.end())continue;
      if(!defIt->second.IsHumanActor()){
        extraAttachSlots.push_back(sId);
      }else{
        actorSlots.push_back(sId);
        auto dIt=view->stageDraft.slots.find({p.id,stage.id,sId});
        if(dIt==view->stageDraft.slots.end()||dIt->second.source.empty())anyEmptyActor=true;
      }
    }
    // Automatically pre-fill multi-actor slots from INI [ActorPool*] rules on first display.
    const EiemAnim::StageKey fillKey{p.id,stage.id};
    if(anyEmptyActor&&(!lastAutoFillDraftRev.count(fillKey)||lastAutoFillDraftRev[fillKey]!=view->revision)){
      lastAutoFillDraftRev[fillKey]=view->revision;
      SendPayload(Action::StageDraftAutoFill,EiemAnim::CmdStageDraftAutoFill{fillKey,false},p.id,stage.id,0.0);
    }
    auto slotRoleLabel=[&](size_t i,const std::string& slotId){
      auto slotIt=program.actorSlots.find(slotId);
      std::string roleLabel=slotIt!=program.actorSlots.end()&&!slotIt->second.label.empty()?
        slotIt->second.label:slotId;
      if(i==0)roleLabel+=Localized(u8"（主角色）"," (Main)");
      return roleLabel;
    };
    auto drawDraftVisToggle=[&](const std::string& slotId,const std::string& chkLbl,const char* tip){
      auto slotIt=program.actorSlots.find(slotId);
      if(slotIt==program.actorSlots.end())return;
      const EiemAnim::StageDraftSlotKey dk{p.id,stage.id,slotId};
      const std::string tag=stage.id+"/"+slotId;
      bool vis=SlotDefaultVisible(p,slotIt->second);
      if(auto vIt=view->stageDraft.slots.find(dk);vIt!=view->stageDraft.slots.end()&&vIt->second.visible.has_value())
        vis=*vIt->second.visible;
      ImGui::PushID(("dvis_"+tag).c_str());
      if(CheckboxWrapped("v",chkLbl.c_str(),&vis))
        SendPayload(Action::StageDraftSlotVisible,EiemAnim::CmdStageDraftVisible{dk,vis},p.id,tag,vis?1.0:0.0);
      Item(Action::StageDraftSlotVisible,p.id,tag);
      if(tip&&tip[0]&&TooltipHovered())WrappedTooltip(tip);
      ImGui::PopID();
    };
    if(!actorSlots.empty()){
      char hdr[128];
      std::snprintf(hdr,sizeof(hdr),
                    Localized(u8"角色预设（%zu 人）","Cast Setup (%zu actors)"),
                    actorSlots.size());
      ImGui::TextColored(ImVec4(0.75f,0.92f,1.0f,1.0f),"%s",hdr);
      const char* fillLbl=Localized(u8"刷新角色预设","Refresh Cast");
      FlowSameLine(CalcButtonWidth(fillLbl,true));
      if(ImGui::SmallButton(fillLbl))
        SendPayload(Action::StageDraftAutoFill,EiemAnim::CmdStageDraftAutoFill{fillKey,true},p.id,stage.id,1.0);
      Item(Action::StageDraftAutoFill,p.id,stage.id);
      if(TooltipHovered())
        WrappedTooltip(Localized(
            u8"按 INI 角色池规则自动重新填满全部槽位（优先未占用的在场角色，多人自动分配不重复；仅影响下一组）。",
            "Re-fill all actor slots using INI ActorPool rules (unused live actors first); only affects the next group."));
    }
    auto drawOneDraftActor=[&](size_t idx,const std::string& slotId){
      DrawDraftActorPicker(p,stage.id,slotId,slotRoleLabel(idx,slotId));
      auto slotIt=program.actorSlots.find(slotId);
      if(slotIt!=program.actorSlots.end()&&slotIt->second.visible){
        drawDraftVisToggle(slotId,
            std::string(Localized(u8"显示主体：","Show body: "))+slotRoleLabel(idx,slotId),
            Localized(u8"关闭时仅隐藏此角色模型渲染，骨架与挂接的额外软体模型继续同步驱动（仅影响下一组）。",
                      "Hide only this actor's body mesh while keeping its skeleton & attached models active (next group only)."));
      }
    };
    if(actorSlots.size()>4){
      char compHdr[128];
      std::snprintf(compHdr,sizeof(compHdr),
                    Localized(u8"全部 %zu 个角色槽位###draft_all_slots","All %zu Actor Slots###draft_all_slots"),
                    actorSlots.size());
      if(ImGui::TreeNodeEx(compHdr,ImGuiTreeNodeFlags_DefaultOpen)){
        for(size_t i=0;i<actorSlots.size();++i)drawOneDraftActor(i,actorSlots[i]);
        ImGui::TreePop();
      }
    }else{
      for(size_t i=0;i<actorSlots.size();++i)drawOneDraftActor(i,actorSlots[i]);
    }
    if(!extraAttachSlots.empty()){
      ImGui::Spacing();
      for(const auto& slotId:extraAttachSlots){
        auto slotIt=program.actorSlots.find(slotId);
        if(slotIt==program.actorSlots.end())continue;
        std::string lbl=slotIt->second.label.empty()?slotId:slotIt->second.label;
        std::string parentLbl=slotIt->second.parentSlot;
        if(auto pIt=program.actorSlots.find(slotIt->second.parentSlot);
           pIt!=program.actorSlots.end()&&!pIt->second.label.empty())
          parentLbl=pIt->second.label;
        drawDraftVisToggle(slotId,
            std::string(Localized(u8"显示额外模型：","Show extra model: "))+lbl+
            (parentLbl.empty()?std::string{}:(" ("+parentLbl+")")),
            Localized(u8"勾选显示 / 取消隐藏此额外挂接模型（仅作用于即将创建的下一组，绝不影响正在播放的动画）。",
                      "Show or hide this attached extra model for the next created group only (never affects running groups)."));
      }
    }
  }
  void DrawSessionAudioControls(const EiemDirectory::Package& p,const EiemAnim::AnimSession& session,
                                const std::string& tlId,bool sameLineAfter=false){
    if(session.syncMaster.has_value()||tlId.empty()||!TimelineHasAudio(p,tlId))return;
    const auto sid=session.id;
    const std::string sidTag="s"+std::to_string(sid.value);
    bool grpOn=session.audioEnabled;
    const auto* pr=StagePrefs(p.id);
    const bool pkgOn=!pr||pr->audioEnabled;
    const char* audLbl=pkgOn?Localized(u8"本组音轨","Group audio")
                            :Localized(u8"本组音轨（总音轨静音中）","Group audio (mod muted)");
    if(sameLineAfter)FlowSameLine(CalcCheckboxWidth(audLbl));
    if(CheckboxWrapped("grp_aud",audLbl,&grpOn))
      SendPayload(Action::StageSessionAudioToggle,EiemAnim::CmdStageSessionToggle{sid,grpOn},p.id,sidTag,grpOn?1.0:0.0);
    Item(Action::StageSessionAudioToggle,p.id,sidTag);
    if(TooltipHovered())
      WrappedTooltip(Localized(
          u8"单独开关此播放组的音轨（不影响主时钟同步）；同动作新建组默认静音以防重音，可随时勾选开启。",
          "Independently toggle this group's audio track without stalling clock sync; duplicate-action groups start muted to prevent echo."));
    double grpVol=std::clamp(session.audioVolume,0.0,2.0)*100.0;
    ImGui::PushID("grp_aud_vol");
    if(SliderWithNumber(Localized(u8"本组音量","Group Volume"),grpVol,0.0,200.0,"%.0f%%",
                        Action::StageSessionAudioVolume,p.id,sidTag))
      SendPayload(Action::StageSessionAudioVolume,EiemAnim::CmdStageSessionVolume{sid,grpVol/100.0},p.id,sidTag,grpVol/100.0);
    ImGui::PopID();
  }
  void DrawSessionSlotPickers(const EiemDirectory::Package& p,const EiemControlProgram::Program::Stage& stage,
                              const EiemAnim::AnimSession& session,bool anchorHint){
    const auto& program=*p.program;
    const auto sid=session.id;
    const std::string sidTag="s"+std::to_string(sid.value);
    std::vector<std::string> actorSlots,extraAttachSlots;
    for(const auto& sId:stage.slots){
      auto defIt=program.actorSlots.find(sId);
      if(defIt==program.actorSlots.end())continue;
      if(!defIt->second.IsHumanActor())extraAttachSlots.push_back(sId);
      else actorSlots.push_back(sId);
    }
    auto slotRoleLabel=[&](size_t i,const std::string& slotId){
      auto slotIt=program.actorSlots.find(slotId);
      std::string roleLabel=slotIt!=program.actorSlots.end()&&!slotIt->second.label.empty()?
        slotIt->second.label:slotId;
      if(i==0)roleLabel+=anchorHint?Localized(u8"（主角色 / 舞台原点）"," (Main / Stage Anchor)")
                                   :Localized(u8"（主角色）"," (Main)");
      return roleLabel;
    };
    auto drawLiveVisToggle=[&](const std::string& baseSlotId,const std::string& chkLbl){
      auto slotIt=program.actorSlots.find(baseSlotId);
      if(slotIt==program.actorSlots.end())return;
      bool vis=SlotDefaultVisible(p,slotIt->second);
      if(session.stage){
        if(auto stIt=session.stage->slots.find(baseSlotId);
           stIt!=session.stage->slots.end()&&stIt->second.hasVisibilityOverride)
          vis=stIt->second.visible;
      }
      const std::string tag=sidTag+"/"+baseSlotId;
      ImGui::PushID(("lvis_"+tag).c_str());
      if(CheckboxWrapped("v",chkLbl.c_str(),&vis))
        SendPayload(Action::StageSlotVisible,EiemAnim::CmdStageSlotVisible{{sid,baseSlotId},vis},p.id,tag,vis?1.0:0.0);
      Item(Action::StageSlotVisible,p.id,tag);
      ImGui::PopID();
    };
    auto drawOneLiveActor=[&](size_t i,const std::string& slotId){
      DrawSessionActorPicker(p,session,slotId,slotRoleLabel(i,slotId));
      auto slotIt=program.actorSlots.find(slotId);
      if(slotIt!=program.actorSlots.end()&&slotIt->second.visible){
        drawLiveVisToggle(slotId,std::string(Localized(u8"本组显示主体：","Show body: "))+slotRoleLabel(i,slotId));
      }
    };
    if(!actorSlots.empty())drawOneLiveActor(0,actorSlots[0]);
    if(actorSlots.size()>1){
      if(ImGui::SmallButton(Localized(u8"一键填入角色","Auto-Fill Actors")))
        SendPayload(Action::StageSessionAutoFill,EiemAnim::CmdStageSessionAutoFill{sid},p.id,sidTag);
      Item(Action::StageSessionAutoFill,p.id,sidTag);
      if(TooltipHovered())
        WrappedTooltip(Localized(
            u8"保持主角色不变，按 INI 角色池规则自动填满本组其余槽位（仅影响本组，避免重复选人）。",
            "Keep the lead actor and auto-fill remaining companion slots using INI ActorPool rules (this group only)."));
      const size_t companionCount=actorSlots.size()-1;
      if(actorSlots.size()>3){
        char compHdr[96];
        std::snprintf(compHdr,sizeof(compHdr),
                      Localized(u8"本组伴舞槽位（共 %zu 人）###comp_slots","Group Companions (%zu actors)###comp_slots"),
                      companionCount);
        if(ImGui::TreeNode(compHdr)){
          for(size_t i=1;i<actorSlots.size();++i)drawOneLiveActor(i,actorSlots[i]);
          ImGui::TreePop();
        }
      }else{
        for(size_t i=1;i<actorSlots.size();++i)drawOneLiveActor(i,actorSlots[i]);
      }
    }
    for(const auto& slotId:extraAttachSlots){
      auto slotIt=program.actorSlots.find(slotId);
      if(slotIt==program.actorSlots.end())continue;
      std::string lbl=slotIt->second.label.empty()?slotId:slotIt->second.label;
      drawLiveVisToggle(slotId,std::string(Localized(u8"本组显示额外模型：","Show extra model: "))+lbl);
    }
  }
  void DrawAudioMixControls(const char* comboId,const char* distId){
    const char* mixModes[]={
      Localized(u8"全部混音（多舞台同响）","Mix All"),
      Localized(u8"3D 距离衰减（推荐多舞台）","3D Distance Attenuation"),
      Localized(u8"仅独奏最新播放","Solo Latest Active")
    };
    int curMode=std::clamp(view->stageGlobal.audioMixMode,0,2);
    ImGui::TextWrapped("%s",Localized(u8"多舞台音频策略","Multi-Stage Audio"));
    ImGui::SetNextItemWidth(-1);
    if(ImGui::Combo(comboId,&curMode,mixModes,3)){
      savedAudioMixMode=curMode;hasSavedAudioMixMode=true;saveLayoutAt=GetTickCount64()+500;
      Send(Action::AudioMixMode,{},{},double(curMode));
    }
    if(curMode==1){
      double maxDist=view->stageGlobal.audioMaxDist;
      ImGui::PushID(distId);
      if(SliderWithNumber(Localized(u8"听觉衰减半径 (m)","Audio Falloff Radius (m)"),maxDist,5.0,60.0,"%.0f m",Action::AudioMaxDist,{},{})){
        savedAudioMaxDist=maxDist;hasSavedAudioMaxDist=true;saveLayoutAt=GetTickCount64()+500;
        Send(Action::AudioMaxDist,{},{},maxDist);
      }
      ImGui::PopID();
    }
  }
  struct ActionEntry {
    const EiemDirectory::Package* pkg=nullptr;
    bool isTimeline=false;
    std::string itemId;
    std::string stageId;
    std::string label;
    std::string collection; // Author-defined INI collection (empty = standalone / ungrouped)
    bool playing=false;
    bool paused=false;
  };
  mutable const Snapshot* cachedActionsSnap=nullptr;
  mutable const EiemCharacterMods::Group* cachedActionsGroup=nullptr;
  mutable const EiemDirectory::Package* cachedActionsFallback=nullptr;
  mutable std::vector<ActionEntry> cachedActionEntries;
  mutable const Snapshot* cachedAllStageActionsSnap=nullptr;
  mutable std::vector<ActionEntry> cachedAllStageActions;
  static size_t CountHumanStageSlots(const EiemControlProgram::Program& program,
                                     const EiemControlProgram::Program::Stage& stage) noexcept {
    size_t count=0;
    for(const auto& slotId:stage.slots){
      auto it=program.actorSlots.find(slotId);
      if(it!=program.actorSlots.end()&&it->second.IsHumanActor())++count;
    }
    return count;
  }
  bool IsCameraEnabled(const std::string& pkgId) const noexcept {
    if(!view)return true;
    if(const auto* pr=StagePrefs(pkgId);pr&&pr->hasCameraOverride)return pr->cameraEnabled;
    return view->stageGlobal.defaultCameraEnabled;
  }
  std::pair<bool,bool> StageTimelinePlayState(const std::string& pkgId,const std::string& tlId) const noexcept {
    bool playing=false,allPaused=true;
    if(!view)return {false,false};
    for(const auto& [sid,s]:view->stageSessions){
      if(s.kind!=EiemAnim::SessionKind::StageGroup||!s.stage||s.package!=pkgId)continue;
      const auto clk=SessionClock(s);
      if(clk.timelineId==tlId){
        playing=true;
        if(!clk.paused)allPaused=false;
      }
    }
    return {playing,playing&&allPaused};
  }
  const std::vector<ActionEntry>& CollectActionEntries(const EiemDirectory::Package& fallbackPkg) const {
    if(view&&cachedActionsSnap==view.get()&&cachedActionsGroup==activeActionsGroup&&cachedActionsFallback==&fallbackPkg)
      return cachedActionEntries;
    cachedActionsSnap=view.get();
    cachedActionsGroup=activeActionsGroup;
    cachedActionsFallback=&fallbackPkg;
    cachedActionEntries.clear();
    std::vector<const EiemDirectory::Package*> sources;
    if(activeActionsGroup&&view&&view->graph){
      for(const auto& member:activeActionsGroup->members){
        const auto& pkg=view->graph->at(member.package);
        if(!pkg.shapeAnimations.empty()||(pkg.program&&!pkg.program->timelines.empty()))
          sources.push_back(&pkg);
      }
    }else if(!fallbackPkg.shapeAnimations.empty()||(fallbackPkg.program&&!fallbackPkg.program->timelines.empty())){
      sources.push_back(&fallbackPkg);
    }
    const bool multiPkg=sources.size()>1;
    auto& entries=cachedActionEntries;
    for(const auto* pkg:sources){
      std::set<std::string> owned;
      const bool hasTimelines=pkg->program&&!pkg->program->timelines.empty();
      const std::string modLabel=Label(*pkg);
      if(hasTimelines){
        for(const auto& [tlId,def]:pkg->program->timelines){
          for(const auto& raw:def.clips)
            for(const auto& cand:pkg->program->PlaybackCandidates(raw))owned.insert(cand);
          for(const auto& [slotId,raw]:def.slotClips)
            for(const auto& cand:pkg->program->PlaybackCandidates(raw))owned.insert(cand);
        }
        const auto& timelines=Playback(pkg->id).timelines;
        for(const auto& [tlId,def]:pkg->program->timelines){
          std::string stageId=(!def.stage.empty()&&pkg->program->stages.count(def.stage))?def.stage:std::string{};
          bool playing=false,paused=false;
          if(!stageId.empty()){
            std::tie(playing,paused)=StageTimelinePlayState(pkg->id,tlId);
          }else{
            auto live=timelines.find(tlId);
            playing=live!=timelines.end();
            paused=playing&&live->second.paused;
          }
          const std::string base=!def.label.empty()?def.label:tlId.substr(8);
          std::string full=(multiPkg&&modLabel!=base)?(modLabel+" · "+base):base;
          if(!stageId.empty()){
            const size_t nSlots=CountHumanStageSlots(*pkg->program,pkg->program->stages.at(stageId));
            if(nSlots>1){
              char badge[32];
              std::snprintf(badge,sizeof(badge),Localized(u8" [%zu人]"," [%zuP]"),nSlots);
              full+=badge;
            }
          }
          std::string col=def.collection;
          if(col.empty()&&!stageId.empty())col=pkg->program->stages.at(stageId).collection;
          entries.push_back({pkg,true,tlId,std::move(stageId),std::move(full),std::move(col),playing,paused});
        }
      }
      for(const auto& [clipId,clip]:pkg->shapeAnimations){
        if(owned.count(clipId))continue;
        bool playing=view->boundAnimations.count({pkg->id,clipId})!=0;
        bool paused=false;
        if(!playing&&!clip.DrivesGameRig()&&clip.faceTracks.empty()){
          const auto& clips=Playback(pkg->id).clips;
          if(auto cIt=clips.find(clipId);cIt!=clips.end()){
            playing=cIt->second.playing;paused=cIt->second.paused;
          }
        }
        const std::string base=clip.key.vk?clip.label+"  ["+EiemFormatKeyChord(clip.key)+"]":clip.label;
        const std::string full=(multiPkg&&modLabel!=clip.label)?(modLabel+" · "+base):base;
        entries.push_back({pkg,false,clipId,{},full,{},playing,paused});
      }
    }
    return entries;
  }
  const std::vector<ActionEntry>& CollectAllStageActionEntries() const {
    if(view&&cachedAllStageActionsSnap==view.get())return cachedAllStageActions;
    cachedAllStageActionsSnap=view.get();
    cachedAllStageActions.clear();
    if(!view||!view->graph)return cachedAllStageActions;
    std::vector<const EiemDirectory::Package*> sources;
    for(const auto& pkg:*view->graph){
      if(pkg.program&&!pkg.program->timelines.empty()&&!pkg.program->stages.empty())
        sources.push_back(&pkg);
    }
    const bool multiPkg=sources.size()>1;
    for(const auto* pkg:sources){
      const std::string modLabel=Label(*pkg);
      for(const auto& [tlId,def]:pkg->program->timelines){
        if(def.stage.empty()||!pkg->program->stages.count(def.stage))continue;
        if(pkg->program->stages.at(def.stage).global)continue;
        auto [playing,paused]=StageTimelinePlayState(pkg->id,tlId);
        const std::string base=!def.label.empty()?def.label:tlId.substr(8);
        std::string full=(multiPkg&&modLabel!=base)?(modLabel+" · "+base):base;
        const size_t nSlots=CountHumanStageSlots(*pkg->program,pkg->program->stages.at(def.stage));
        if(nSlots>1){
          char badge[32];
          std::snprintf(badge,sizeof(badge),Localized(u8" [%zu人]"," [%zuP]"),nSlots);
          full+=badge;
        }
        std::string col=def.collection;
        if(col.empty())col=pkg->program->stages.at(def.stage).collection;
        cachedAllStageActions.push_back({pkg,true,tlId,def.stage,std::move(full),std::move(col),playing,paused});
      }
    }
    return cachedAllStageActions;
  }
  bool ResolveActiveAction(const EiemDirectory::Package& fallbackPkg,
                           const std::vector<ActionEntry>*& entriesOut,ActionEntry& chosen){
    const auto& entries=CollectActionEntries(fallbackPkg);
    entriesOut=&entries;
    if(entries.empty())return false;
    auto it=std::find_if(entries.begin(),entries.end(),[&](const ActionEntry& e){
      return e.pkg->id==selectedActionPackage&&e.itemId==selectedActionItem;
    });
    if(it==entries.end()&&!selectedActionPackage.empty()){
      it=std::find_if(entries.begin(),entries.end(),[&](const ActionEntry& e){
        return e.pkg->id==selectedActionPackage;
      });
    }
    if(it==entries.end()){
      it=std::find_if(entries.begin(),entries.end(),[](const ActionEntry& e){return e.playing;});
    }
    if(it==entries.end()){
      for(auto cand=entries.begin();cand!=entries.end();++cand){
        if(cand->isTimeline){
          const auto* pr=StagePrefs(cand->pkg->id);
          if(pr&&pr->selectedTimeline==cand->itemId){it=cand;break;}
        }else{
          auto sIt=view->animationSelection.find(cand->pkg->id);
          if(sIt!=view->animationSelection.end()&&sIt->second==cand->itemId){it=cand;break;}
        }
      }
    }
    if(it==entries.end())it=entries.begin();
    chosen=*it;
    selectedActionPackage=chosen.pkg->id;
    selectedActionItem=chosen.itemId;
    return true;
  }
  static const std::string& CollectionBucketKey(const ActionEntry& e) noexcept {
    static const std::string kUngroupedKey="\x01__ungrouped__";
    return e.collection.empty()?kUngroupedKey:e.collection;
  }
  // Shared INI-driven collection filter combo: groups actions purely by INI `collection=`.
  // Returns true when `filterKey` changed to a non-empty bucket.
  bool DrawCollectionFilterCombo(const std::vector<ActionEntry>& entries,std::string& filterKey,
                                 const char* comboId,const char* zhHeader,const char* enHeader,
                                 bool& outActiveFilter){
    outActiveFilter=false;
    struct Bucket { std::string key; std::string label; size_t count; bool ungrouped; };
    std::vector<Bucket> buckets;
    std::map<std::string,size_t> byKey;
    bool hasNamed=false;
    for(const auto& e:entries){
      if(!e.collection.empty())hasNamed=true;
      const std::string& k=CollectionBucketKey(e);
      auto it=byKey.find(k);
      if(it==byKey.end()){
        byKey.emplace(k,buckets.size());
        const bool ungrp=e.collection.empty();
        buckets.push_back({k,ungrp?std::string(Localized(u8"未分组 / 独立动作","Standalone Actions")):e.collection,1,ungrp});
      }else{
        ++buckets[it->second].count;
      }
    }
    if(!hasNamed||buckets.size()<2){filterKey.clear();return false;}
    std::stable_sort(buckets.begin(),buckets.end(),[](const Bucket& a,const Bucket& b){
      if(a.ungrouped!=b.ungrouped)return a.ungrouped;
      return a.label<b.label;
    });
    byKey.clear();
    for(size_t i=0;i<buckets.size();++i)byKey.emplace(buckets[i].key,i);
    if(!filterKey.empty()&&!byKey.count(filterKey))filterKey.clear();
    char hdr[128];
    std::snprintf(hdr,sizeof(hdr),Localized(zhHeader,enHeader),buckets.size());
    ImGui::TextUnformatted(hdr);
    char allBuf[128];
    std::snprintf(allBuf,sizeof(allBuf),Localized(u8"全部动作（共 %zu 个）","All Actions (%zu)"),entries.size());
    std::string preview=allBuf;
    if(!filterKey.empty()){
      const auto& bk=buckets[byKey.at(filterKey)];
      char oneBuf[192];
      std::snprintf(oneBuf,sizeof(oneBuf),Localized(u8"%s（%zu 个动作）","%s (%zu)"),bk.label.c_str(),bk.count);
      preview=oneBuf;
    }
    bool changed=false;
    ImGui::SetNextItemWidth(-1);
    if(ImGui::BeginCombo(comboId,preview.c_str())){
      if(ImGui::Selectable(allBuf,filterKey.empty()))filterKey.clear();
      for(const auto& bk:buckets){
        char itemBuf[192];
        std::snprintf(itemBuf,sizeof(itemBuf),Localized(u8"%s（%zu 个动作）","%s (%zu)"),bk.label.c_str(),bk.count);
        const bool sel=(filterKey==bk.key);
        ImGui::PushID(bk.key.c_str());
        if(ImGui::Selectable(itemBuf,sel)){filterKey=bk.key;changed=true;}
        if(sel)ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }
    outActiveFilter=!filterKey.empty();
    return changed;
  }
  void DrawSessionActionSwitcher(const EiemDirectory::Package& p,const EiemAnim::AnimSession& session,
                                 const std::string& curTlId,const std::string& previewLabel,
                                 const std::vector<ActionEntry>& allStageActions,
                                 bool includeSyncOption){
    if(allStageActions.size()<=1||!session.stage)return;
    const auto sid=session.id;
    const std::string& stageId=session.stage->stageId;
    const std::string sidTag="s"+std::to_string(sid.value);
    std::string curBucket;
    for(const auto& act:allStageActions){
      if(act.pkg->id==p.id&&act.stageId==stageId&&act.itemId==curTlId){curBucket=CollectionBucketKey(act);break;}
    }
    std::string& colFilter=groupCollectionFilter.emplace(sid,curBucket).first->second;
    bool filterByCol=false;
    DrawCollectionFilterCombo(allStageActions,colFilter,"##grp_col",
                              u8"本组合集（共 %zu 个分组）","Group Collection (%zu groups)",filterByCol);
    size_t visibleCount=0;
    for(const auto& act:allStageActions){
      if(!filterByCol||CollectionBucketKey(act)==colFilter)++visibleCount;
    }
    ImGui::TextWrapped("%s",Localized(u8"本组动作（可任意跨动作/跨Mod切换）","Group Action (switch to any action/Mod)"));
    ImGui::SetNextItemWidth(-1);
    if(ImGui::BeginCombo("##grp_tl",previewLabel.c_str())){
      if(visibleCount>6){
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##grp_tl_filter",Localized(u8"搜索动作名称...","Search actions..."),
                                 stageTimelineFilter,sizeof(stageTimelineFilter));
      }else stageTimelineFilter[0]='\0';
      if(includeSyncOption){
        if(ImGui::Selectable(Localized(u8"跟随主组同步","Sync with Primary Group"),session.syncMaster.has_value()))
          SendPayload(Action::StageSessionTimelineSelect,EiemAnim::CmdStageTimelineSelect{sid,{}},p.id,sidTag);
      }
      for(const auto& act:allStageActions){
        if(filterByCol&&CollectionBucketKey(act)!=colFilter)continue;
        if(stageTimelineFilter[0]&&!ContainsInsensitive(act.label,stageTimelineFilter))continue;
        const bool selected=(!session.syncMaster.has_value()&&act.pkg->id==p.id&&act.stageId==stageId&&act.itemId==curTlId);
        ImGui::PushID(act.pkg->id.c_str());
        ImGui::PushID(act.itemId.c_str());
        if(ImGui::Selectable(act.label.c_str(),selected)&&!selected){
          SendPayload(Action::StageSessionSwitchAction,
                      EiemAnim::CmdStageSessionSwitch{sid,{act.pkg->id,act.stageId},act.itemId},
                      p.id,sidTag);
        }
        if(selected)ImGui::SetItemDefaultFocus();
        ImGui::PopID();
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }
  }
  void DrawStandaloneClipControls(const EiemDirectory::Package& p,const std::string& clipId){
    auto current=p.shapeAnimations.find(clipId);
    if(current==p.shapeAnimations.end())return;
    const auto& clip=current->second;
    const auto& playback=Playback(p.id).clips.at(clip.id);
    ImGui::PushID(clip.id.c_str());
    if(clip.DrivesGameRig()||!clip.faceTracks.empty()){
      if(view->boundAnimations.count({p.id,clip.id}))ImGui::TextWrapped("%s",Localized(u8"已接管游戏动作","Driving the game animation"));
      else if(playback.playing)TextDisabledWrapped(Localized(u8"已启用，等待目标或由另一动作接管","Enabled. Waiting for a target or another animation is active."));
    }
    if(clip.gameClock){
      const auto action=playback.playing?Action::AnimationStop:Action::AnimationPlay;
      if(ImGui::Button(playback.playing?Localized(u8"停用","Disable"):Localized(u8"启用","Enable")))Send(action,p.id,clip.id);
      Item(action,p.id,clip.id);
    }else{
      const auto action=!playback.playing||playback.paused?Action::AnimationPlay:Action::AnimationPause;
      const auto label=playback.paused?Localized(u8"继续","Resume"):playback.playing?Localized(u8"暂停","Pause"):Localized(u8"播放","Play");
      if(ImGui::Button(label))Send(action,p.id,clip.id);
      Item(action,p.id,clip.id);
      const char* stopLbl=Localized(u8"停止","Stop");
      FlowSameLine(CalcButtonWidth(stopLbl));
      if(ImGui::Button(stopLbl))Send(Action::AnimationStop,p.id,clip.id);
      Item(Action::AnimationStop,p.id,clip.id);
      const auto& timeline=Playback(p.id).selectedTimeline;
      const bool shared=timeline.has_value();
      const double duration=shared?timeline->duration:clip.duration;
      double time=shared?timeline->seconds:playback.time;
      char timelineLabel[96];
      const auto format=shared?Localized(u8"共享时间轴（总长 %.6g 秒）","Shared timeline (%.6g s total)"):
                               Localized(u8"时间轴（总长 %.6g 秒）","Timeline (%.6g s total)");
      std::snprintf(timelineLabel,sizeof(timelineLabel),format,duration);
      ImGui::PushID("timeline");
      if(SliderWithNumber(timelineLabel,time,0,duration,"%.2f s",Action::AnimationSeek,p.id,clip.id))
        Send(Action::AnimationSeek,p.id,clip.id,time);
      ImGui::PopID();
      const std::string speedVar=shared?timeline->speedVariable:clip.speedVariable;
      if(!speedVar.empty()&&view->values.at(p.id).count(speedVar)){
        double speed=view->values.at(p.id).at(speedVar),low=.1,high=4;
        ImGui::PushID("speed");
        if(SliderWithNumber(Localized(u8"速度倍率","Playback speed"),speed,low,high,"%.2fx",Action::AnimationSpeed,p.id,clip.id)&&std::isfinite(speed)&&speed>0)
          Send(Action::AnimationSpeed,p.id,clip.id,speed);
        ImGui::PopID();
        if(ImGui::Button(Localized(u8"恢复作者默认","Restore author defaults")))Send(Action::AnimationReset,p.id,clip.id);
        Item(Action::AnimationReset,p.id,clip.id);
      }
    }
    ImGui::PopID();
  }
  void DrawCameraTuningControls(const char* prefix){
    double distScale=view->stageGlobal.cameraDistanceScale;
    double hOff=view->stageGlobal.cameraHeightOffset;
    const bool tuned=std::abs(distScale-1.0)>1e-3||std::abs(hOff)>1e-3;
    ImGui::PushID(prefix);
    ImGui::PushID("cam_dist");
    if(SliderWithNumber(Localized(u8"镜距倍率","Cam distance"),distScale,0.5,2.0,"%.2fx",Action::CameraDistanceScale,{},{}))
      Send(Action::CameraDistanceScale,{},{},distScale);
    ImGui::PopID();
    ImGui::PushID("cam_height");
    if(SliderWithNumber(Localized(u8"机位高度偏移","Cam height"),hOff,-0.5,0.5,"%+.2f m",Action::CameraHeightOffset,{},{}))
      Send(Action::CameraHeightOffset,{},{},hOff);
    ImGui::PopID();
    if(tuned){
      if(ImGui::SmallButton(Localized(u8"重置镜头微调##cam_reset","Reset camera##cam_reset"))){
        Send(Action::CameraDistanceScale,{},{},1.0);
        Send(Action::CameraHeightOffset,{},{},0.0);
      }
    }
    ImGui::PopID();
  }
  void DrawPlaybackSessionCard(const EiemDirectory::Package& p,const EiemAnim::AnimSession& session,
                               size_t displayOrdinal,bool showProfile,bool showSpeed,
                               bool showCamera,bool showAudio,bool showModPrefix,
                               bool collapsible,bool defaultOpen,bool allowCameraPin=false){
    if(!session.stage||!p.program||!p.program->stages.count(session.stage->stageId))return;
    const auto& program=*p.program;
    const std::string& stageId=session.stage->stageId;
    const auto& stage=program.stages.at(stageId);
    const auto sid=session.id;
    const std::string sidTag="s"+std::to_string(sid.value);
    const auto liveClk=SessionClock(session);
    const std::string& tlId=liveClk.timelineId;
    const bool gizmoOn=(view->stageGlobal.gizmoTarget&&*view->stageGlobal.gizmoTarget==sid);

    std::string tlLabel=tlId;
    if(!tlId.empty()&&program.timelines.count(tlId)){
      const auto& d=program.timelines.at(tlId);
      tlLabel=!d.label.empty()?d.label:tlId.substr(8);
    }else if(session.syncMaster.has_value()){
      tlLabel=Localized(u8"跟随主组同步","Synced with Primary");
    }
    std::string fullTitle=tlLabel;
    if(showModPrefix){
      const std::string modLabel=Label(p);
      if(!modLabel.empty()&&modLabel!=tlLabel)fullTitle=modLabel+" · "+tlLabel;
    }
    const bool pendingPlace=session.stage->pendingPlacement;
    const bool paused=liveClk.paused;
    const bool grpIsReplace=(session.stage->mode==EiemAnim::StageMode::Replace);
    const char* modeTag=grpIsReplace?Localized(u8"替换","Replace"):Localized(u8"自由","Free");

    ImGui::PushID(int(sid.value&0x7FFFFFFFu));
    ImGui::Separator();

    char titleBuf[256];
    std::snprintf(titleBuf,sizeof(titleBuf),
                  pendingPlace?Localized(u8"播放组 #%zu [%s] · %s [摆放中]","Group #%zu [%s] · %s [Placing]")
                  :(paused?Localized(u8"播放组 #%zu [%s] · %s [已暂停]","Group #%zu [%s] · %s [Paused]")
                          :Localized(u8"播放组 #%zu [%s] · %s","Group #%zu [%s] · %s")),
                  displayOrdinal,modeTag,fullTitle.c_str());

    const char* removeLbl=Localized(u8"移除播放组","Remove Group");
    bool bodyOpen=true;
    if(collapsible){
      bool& openState=groupCardOpen.emplace(sid,defaultOpen||gizmoOn||pendingPlace).first->second;
      if(pendingPlace)openState=true;
      const char* foldBtn=openState?Localized(u8"▼ 收起","v Hide"):Localized(u8"▶ 展开","> Show");
      if(ImGui::SmallButton(foldBtn))openState=!openState;
      ImGui::SameLine();
      ImGui::PushStyleColor(ImGuiCol_Text,openState?ImVec4(0.92f,0.96f,1.0f,1.0f):ImVec4(0.72f,0.78f,0.86f,1.0f));
      if(ImGui::Selectable(titleBuf,false,ImGuiSelectableFlags_AllowOverlap,{std::max(80.f,ImGui::GetContentRegionAvail().x-CalcButtonWidth(removeLbl,true)-12.f),0.f}))
        openState=!openState;
      ImGui::PopStyleColor();
      bodyOpen=openState;
    }else{
      ImGui::TextWrapped("%s",titleBuf);
    }
    FlowSameLine(CalcButtonWidth(removeLbl,true));
    ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.68f,0.22f,0.22f,0.88f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0.82f,0.28f,0.28f,1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(0.55f,0.16f,0.16f,1.0f));
    if(ImGui::SmallButton(removeLbl)){
      groupCardOpen.erase(sid);
      groupCollectionFilter.erase(sid);
      SendPayload(Action::StageSessionRemove,EiemAnim::CmdStageSessionRemove{sid},p.id,sidTag);
    }
    Item(Action::StageSessionRemove,p.id,sidTag);
    ImGui::PopStyleColor(3);
    if(TooltipHovered())
      WrappedTooltip(Localized(
          u8"停止此播放组并立即清理其生成的所有角色、镜头与音轨（不影响其他播放组）。",
          "Stop this playback group and cleanly remove its actors, camera and audio without affecting other groups."));

    if(bodyOpen){
      ImGui::Indent(8.f);
      DrawSessionReplaceStatus(session);
      bool hasPrevBtn=false;
      if(pendingPlace){
        const char* confirmLbl=Localized(u8"✓ 确认摆放并开始播放","Confirm Placement & Play");
        ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.16f,0.62f,0.34f,0.96f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0.22f,0.74f,0.42f,1.0f));
        if(ImGui::SmallButton(confirmLbl))
          SendPayload(Action::StagePlacementConfirm,EiemAnim::CmdStageSessionToggle{sid,true},p.id,sidTag,1.0);
        Item(Action::StagePlacementConfirm,p.id,sidTag);
        ImGui::PopStyleColor(2);
        hasPrevBtn=true;
      }else{
        if(ImGui::SmallButton(paused?Localized(u8"继续","Resume"):Localized(u8"暂停","Pause")))
          SendPayload(Action::StageSessionPauseToggle,EiemAnim::CmdStageSessionToggle{sid,!paused},p.id,sidTag);
        Item(Action::StageSessionPauseToggle,p.id,sidTag);
        hasPrevBtn=true;
      }
      const bool allowTransform=SessionAllowsTransform(p,session);
      if(allowTransform){
        using Op=EiemAnim::StageTransformOp;
        if(stage.gizmo){
          const char* gizmoLbl=gizmoOn
              ?Localized(u8"退出 3D 轴向/环","Exit 3D Gizmo")
              :Localized(u8"3D 轴向与旋转环","3D Axes & Ring");
          if(hasPrevBtn)FlowSameLine(CalcButtonWidth(gizmoLbl,true));
          if(gizmoOn){
            ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.18f,0.58f,0.82f,0.95f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0.24f,0.68f,0.94f,1.0f));
          }
          if(ImGui::SmallButton(gizmoLbl))
            SendPayload(Action::StageFreeMoveToggle,EiemAnim::CmdStageSessionToggle{sid,!gizmoOn},p.id,sidTag,gizmoOn?0.0:1.0);
          Item(Action::StageFreeMoveToggle,p.id,sidTag);
          if(gizmoOn)ImGui::PopStyleColor(2);
          if(TooltipHovered())
            WrappedTooltip(Localized(
                u8"拖红(X)/蓝(Z)轴单轴平移（贴地）· 拖绿(Y)轴自由升降 · 拖角色/中心贴地平移 · 拖外环旋转朝向（拖动时自动屏蔽游戏镜头移动）· 短按右键/Enter/Esc确认退出（按住右键正常转视角）。",
                "Drag Red(X)/Blue(Z) axes (terrain-snapped), Green(Y) axis for vertical height, actor/center for free ground drag, ring to rotate yaw (game camera input blocked during drag); short RMB/Enter/Esc to confirm & exit."));
          hasPrevBtn=true;
        }
        const char* groundLbl=Localized(u8"贴地","Snap Ground");
        if(hasPrevBtn)FlowSameLine(CalcButtonWidth(groundLbl,true));
        if(ImGui::SmallButton(groundLbl))
          SendPayload(Action::StageSessionTransformSet,EiemAnim::CmdStageTransform{sid,Op::SnapGround,0.0},p.id,sidTag);
        const char* snapLbl=Localized(u8"移至镜头前","Snap Front");
        FlowSameLine(CalcButtonWidth(snapLbl,true));
        if(ImGui::SmallButton(snapLbl))
          SendPayload(Action::StageSessionTransformSet,EiemAnim::CmdStageTransform{sid,Op::SnapFront,2.6},p.id,sidTag,2.6);
        const char* resetLbl=Localized(u8"重置位置","Reset Pos");
        FlowSameLine(CalcButtonWidth(resetLbl,true));
        if(ImGui::SmallButton(resetLbl))
          SendPayload(Action::StageSessionTransformSet,EiemAnim::CmdStageTransform{sid,Op::Reset,0.0},p.id,sidTag);

        if(pendingPlace){
          TextColoredWrapped(ImVec4(0.45f,0.95f,0.62f,1.0f),Localized(
              u8"摆放预览中（第 0 帧定格）：拖红X/绿Y/蓝Z轴或拖角色贴地摆位 · 拖外环转朝向 · 短按右键 / Enter / 点击确认开始同步播放",
              "Placement preview (paused at frame 0): drag X/Y/Z axes or actor (ground snap), drag ring to rotate; short RMB / Enter / Confirm to start playback"));
        }else if(gizmoOn){
          TextColoredWrapped(ImVec4(0.42f,0.86f,1.0f,1.0f),Localized(
              u8"3D 摆放中（已锁定游标拖动不干扰镜头）：红X/蓝Z单轴 · 绿Y升降 · 中心/角色贴地平移 · 地环旋转 · 短按右键/Esc退出",
              "3D Gizmo active (camera isolated during drag): Red X / Blue Z axes · Green Y height · Actor/center ground snap · Ring rotate · Short RMB/Esc exit"));
        }
      }

      if(showProfile&&!program.rigProfiles.empty()){
        std::string badge;
        for(const auto& slotId:stage.slots){
          const auto slotDefIt=program.actorSlots.find(slotId);
          const std::string slotLabel=slotDefIt!=program.actorSlots.end()?slotDefIt->second.label:slotId;
          std::string prof;
          if(auto slIt=session.stage->slots.find(slotId);slIt!=session.stage->slots.end())
            prof=slIt->second.rigProfile;
          if(prof.empty())prof=Localized(u8"默认","Default");
          if(!badge.empty())badge+=" | ";
          badge+=slotLabel+":"+prof;
        }
        if(!badge.empty()){
          std::string wrappedBadge="["+badge+"]";
          TextDisabledWrapped(wrappedBadge.c_str());
        }
      }

      const auto& allStageActions=CollectAllStageActionEntries();
      if(allStageActions.size()>1){
        DrawSessionActionSwitcher(p,session,tlId,fullTitle,allStageActions,false);
      }

      bool hasPrevChk=false;
      const bool hasCam=TimelineHasCamera(p,tlId);
      if(showCamera&&hasCam){
        bool camOn=IsCameraEnabled(p.id);
        const char* camLbl=Localized(u8"舞台镜头","Stage camera");
        if(CheckboxWrapped("free_cam",camLbl,&camOn))
          Send(Action::CameraToggle,p.id,{},camOn?1.0:0.0);
        Item(Action::CameraToggle,p.id);
        hasPrevChk=true;
        if(allowCameraPin&&camOn){
          bool pinned=(view->stageGlobal.cameraSessionOverride&&*view->stageGlobal.cameraSessionOverride==sid);
          const char* pinLbl=Localized(u8"锁定镜头到此组","Lock camera here");
          FlowSameLine(CalcCheckboxWidth(pinLbl));
          if(CheckboxWrapped("pin_cam",pinLbl,&pinned)){
            std::optional<EiemAnim::AnimSessionId> nextLock=pinned?std::optional<EiemAnim::AnimSessionId>{sid}:std::nullopt;
            SendPayload(Action::CameraSessionLock,EiemAnim::CmdCameraSessionLock{nextLock},p.id,sidTag);
          }
          Item(Action::CameraSessionLock,p.id,sidTag);
        }
        if(camOn)DrawCameraTuningControls("grp_cam_tune");
      }
      if(!tlId.empty()&&TimelineHasAudio(p,tlId)){
        DrawSessionAudioControls(p,session,tlId,hasPrevChk);
      }
      (void)showAudio;

      // Uniform progress scrubber & speed slider (every AnimSession owns its clock — zero Group-0 branching!).
      if(liveClk.duration>0.0){
        double t=liveClk.seconds;
        char progLbl[96];
        std::snprintf(progLbl,sizeof(progLbl),Localized(u8"独立进度（%.6g 秒）","Progress (%.6g s)"),liveClk.duration);
        ImGui::PushID("grp_seek");
        if(SliderWithNumber(progLbl,t,0.0,liveClk.duration,"%.2f s",Action::StageSessionSeek,p.id,sidTag))
          SendPayload(Action::StageSessionSeek,EiemAnim::CmdStageSessionSeek{sid,t},p.id,sidTag,t);
        ImGui::PopID();
      }
      if(showSpeed){
        double speed=liveClk.speed>0.0?liveClk.speed:1.0;
        ImGui::PushID("grp_speed");
        if(SliderWithNumber(Localized(u8"独立速度倍率","Playback speed"),speed,.1,4.0,"%.2fx",Action::StageSessionSpeed,p.id,sidTag)&&
           std::isfinite(speed)&&speed>0)
          SendPayload(Action::StageSessionSpeed,EiemAnim::CmdStageSessionSpeed{sid,speed},p.id,sidTag,speed);
        ImGui::PopID();
      }

      DrawSessionSlotPickers(p,stage,session,false);
      DrawStageSessionTransformControls(p,session);
      ImGui::Unindent(8.f);
    }
    ImGui::PopID();
  }

  void DrawGlobalActivePlaybackGroups(bool showProfile,bool showSpeed,bool showCamera,bool showAudio,bool showMix,
                                      const std::string& skipPkgId={},const std::string& skipStageId={}){
    if(!view||!view->graph)return;
    std::map<std::string,const EiemDirectory::Package*> pkgById;
    for(const auto& pkg:*view->graph)pkgById.emplace(pkg.id,&pkg);

    struct ActiveItem {
      const EiemDirectory::Package* pkg;
      const EiemAnim::AnimSession* session;
    };
    std::vector<ActiveItem> active;
    std::set<std::string> activePkgs;
    bool anyAudio=false;
    size_t camSessionCount=0;
    for(const auto& [sid,session]:view->stageSessions){
      if(session.kind!=EiemAnim::SessionKind::StageGroup||!session.stage)continue;
      if(!skipPkgId.empty()&&session.package==skipPkgId&&session.stage->stageId==skipStageId)continue;
      auto pIt=pkgById.find(session.package);
      if(pIt==pkgById.end()||!pIt->second->program||!pIt->second->program->stages.count(session.stage->stageId))continue;
      active.push_back({pIt->second,&session});
      activePkgs.insert(session.package);
      const auto clk=SessionClock(session);
      if(!clk.timelineId.empty()){
        if(TimelineHasAudio(*pIt->second,clk.timelineId))anyAudio=true;
        if(TimelineHasCamera(*pIt->second,clk.timelineId))++camSessionCount;
      }
    }
    if(showMix&&anyAudio){
      DrawAudioMixControls("##global_mix_mode","stage_audio_dist");
    }
    if(active.empty()){
      if(skipPkgId.empty()){
        ImGui::Spacing();
        TextDisabledWrapped(Localized(
            u8"暂无运行中的播放组。可在上方选择任意动作（支持跨动作/跨 Mod 混搭）、预选角色后点击「+ 新建播放组」同时独立播放。",
            "No active playback groups. Pick any action above (even across different actions or Mods) and click '+ New Playback Group' to run independent timelines simultaneously."));
      }
      return;
    }
    ImGui::Spacing();
    ImGui::Separator();
    char deckHdr[160];
    std::snprintf(deckHdr,sizeof(deckHdr),
                  Localized(u8"运行中的播放组（共 %zu 组 · 各自独立时间轴）","Active Playback Groups (%zu · independent timelines)"),
                  active.size());
    ImGui::TextColored(ImVec4(0.55f,0.88f,1.0f,1.0f),"%s",deckHdr);
    bool anyOpen=false;
    for(const auto& item:active){
      auto it=groupCardOpen.find(item.session->id);
      if(it==groupCardOpen.end()||it->second){anyOpen=true;break;}
    }
    const char* foldAllLbl=anyOpen?Localized(u8"全部折叠","Collapse All"):Localized(u8"全部展开","Expand All");
    FlowSameLine(CalcButtonWidth(foldAllLbl,true));
    if(ImGui::SmallButton(foldAllLbl)){
      for(const auto& item:active)groupCardOpen[item.session->id]=!anyOpen;
    }
    if(active.size()>=2){
      const char* stopAllLbl=Localized(u8"全部移除","Remove All");
      FlowSameLine(CalcButtonWidth(stopAllLbl,true));
      ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.62f,0.18f,0.18f,0.88f));
      if(ImGui::SmallButton(stopAllLbl)){
        for(const auto& item:active){
          const auto sid=item.session->id;
          groupCardOpen.erase(sid);
          groupCollectionFilter.erase(sid);
          SendPayload(Action::StageSessionRemove,EiemAnim::CmdStageSessionRemove{sid},
                      item.pkg->id,"s"+std::to_string(sid.value));
        }
      }
      ImGui::PopStyleColor();
    }
    const bool multiMod=activePkgs.size()>1;
    for(size_t i=0;i<active.size();++i){
      const auto& item=active[i];
      DrawPlaybackSessionCard(*item.pkg,*item.session,i+1,showProfile,showSpeed,showCamera,showAudio,
                              multiMod,true,true,camSessionCount>1);
    }
  }

  void DrawFreeStageWorkspace(const EiemDirectory::Package& p,const std::string& stageId,
                              const std::string& preferredTl,bool showProfile,bool showSpeed,
                              bool showCamera=true,bool showAudio=true,bool showMix=true,
                              bool renderActiveCards=true){
    if(!p.program||stageId.empty()||!p.program->stages.count(stageId))return;
    const auto& program=*p.program;
    const auto& stage=program.stages.at(stageId);

    std::vector<std::string> stageTimelines;
    bool anyAudio=false;
    for(const auto& [tid,tdef]:program.timelines){
      if(tdef.stage==stageId){
        stageTimelines.push_back(tid);
        if(TimelineHasAudio(p,tid))anyAudio=true;
      }
    }
    if(stageTimelines.empty())return;

    std::string createTl=preferredTl;
    if(std::find(stageTimelines.begin(),stageTimelines.end(),createTl)==stageTimelines.end())
      createTl=stageTimelines.front();

    std::vector<const EiemAnim::AnimSession*> stageSessions;
    for(const auto& [sid,s]:view->stageSessions){
      if(s.kind==EiemAnim::SessionKind::StageGroup&&s.stage&&s.package==p.id&&s.stage->stageId==stageId)
        stageSessions.push_back(&s);
    }
    const size_t activeGroupCount=stageSessions.size();
    const bool unlimitedGroups=stage.maxGroups==0;
    const bool canCreate=unlimitedGroups||activeGroupCount<size_t(stage.maxGroups);

    ImGui::PushID(stageId.c_str());
    if(renderActiveCards&&stageTimelines.size()>1){
      const auto& def=program.timelines.at(createTl);
      const std::string preview=!def.label.empty()?def.label:createTl.substr(8);
      ImGui::TextWrapped("%s",Localized(u8"新建组动作","New Group Action"));
      ImGui::SetNextItemWidth(-1);
      if(ImGui::BeginCombo("##create_tl",preview.c_str())){
        if(stageTimelines.size()>6){
          ImGui::SetNextItemWidth(-1);
          ImGui::InputTextWithHint("##create_tl_filter",Localized(u8"搜索动作名称...","Search actions..."),
                                   stageTimelineFilter,sizeof(stageTimelineFilter));
        }else stageTimelineFilter[0]='\0';
        for(const auto& tid:stageTimelines){
          const auto& td=program.timelines.at(tid);
          const std::string lbl=!td.label.empty()?td.label:tid.substr(8);
          if(stageTimelineFilter[0]&&!ContainsInsensitive(lbl,stageTimelineFilter))continue;
          ImGui::PushID(tid.c_str());
          if(ImGui::Selectable(lbl.c_str(),tid==createTl))
            Send(Action::AnimationSelect,p.id,tid);
          ImGui::PopID();
        }
        ImGui::EndCombo();
      }
    }
    if(canCreate&&!stage.slots.empty()){
      DrawDraftSlotPickers(p,stage);
    }
    ImGui::BeginDisabled(!canCreate);
    const auto& createDef=program.timelines.at(createTl);
    const std::string createName=!createDef.label.empty()?createDef.label:createTl.substr(8);
    const char* nextModeTag=(StageRuntimeMode(p,stageId)==0)
        ?Localized(u8"替换模式","Replace")
        :Localized(u8"自由模式","Free");
    char createBtnBuf[240];
    if(!renderActiveCards){
      std::snprintf(createBtnBuf,sizeof(createBtnBuf),
                    Localized(u8"+ 新建播放组：%s（%s）","+ New Group: %s (%s)"),
                    createName.c_str(),nextModeTag);
    }else if(activeGroupCount>0&&!unlimitedGroups){
      std::snprintf(createBtnBuf,sizeof(createBtnBuf),
                    Localized(u8"+ 新建播放组（%s · %zu/%u）","+ New Group (%s · %zu/%u)"),
                    nextModeTag,activeGroupCount,stage.maxGroups);
    }else{
      std::snprintf(createBtnBuf,sizeof(createBtnBuf),
                    Localized(u8"+ 新建播放组（%s · 立即播放）","+ New Group (%s · Play Now)"),
                    nextModeTag);
    }
    const std::string createTag=stageId+"/"+createTl;
    if(ImGui::Button(createBtnBuf,{-1,0})){
      SendPayload(Action::StageSessionCreate,
                  EiemAnim::CmdStageSessionCreate{{p.id,stageId},createTl,false},
                  p.id,createTag);
    }
    Item(Action::StageSessionCreate,p.id,createTag);
    ImGui::EndDisabled();
    if(TooltipHovered(ImGuiHoveredFlags_AllowWhenDisabled)){
      WrappedTooltip(Localized(
          u8"为当前所选动作新建一个完全独立的播放组（独立时间轴、独立速度与音轨，不会停止或干扰其他正在播放的动作）；\n点击下方组卡片上的「移除播放组」即停止并彻底清理该组角色。",
          "Create a completely independent playback group for the selected action (own timeline, speed & audio; never stops other running actions).\nClick 'Remove Group' on any card below to stop and despawn its actors."));
    }

    if(!renderActiveCards){
      ImGui::PopID();
      return;
    }

    if(showMix&&anyAudio){
      DrawAudioMixControls("##free_mix_mode","stage_audio_dist");
    }

    if(activeGroupCount==0){
      ImGui::Spacing();
      TextDisabledWrapped(Localized(
          u8"暂无运行中的播放组。可在上方选好角色后点击「+ 新建播放组」开始播放；移除播放组即停止并清理角色。",
          "No active playback groups. Pick your cast above and click '+ New Playback Group' to start; removing a group stops and clears its actors."));
      ImGui::PopID();
      return;
    }

    for(size_t i=0;i<stageSessions.size();++i){
      DrawPlaybackSessionCard(p,*stageSessions[i],i+1,showProfile,showSpeed,showCamera,showAudio,
                              false,true,true,stageSessions.size()>1);
    }
    ImGui::PopID();
  }
  void DrawTimelineBar(const EiemDirectory::Package& p,const std::string& timelineId,
                       const std::string& heading,bool showProfile,bool showSpeed,
                       const std::string& stageId={},
                       bool showCamera=true,bool showAudio=true,bool showMix=true,bool showFollow=true){
    const auto& program=*p.program;
    if(!heading.empty())ImGui::TextWrapped("%s",heading.c_str());
    if(showProfile&&!program.rigProfiles.empty()){
      auto prof=view->activeProfiles.find(p.id);
      const std::string profileName=(prof!=view->activeProfiles.end()&&!prof->second.empty())?
        prof->second:std::string(Localized(u8"默认","Default"));
      char profBuf[128];
      std::snprintf(profBuf,sizeof(profBuf),Localized(u8"[体型: %s]","[Profile: %s]"),profileName.c_str());
      TextDisabledWrapped(profBuf);
    }
    if(timelineId.empty()||!program.timelines.count(timelineId)){
      TextDisabledWrapped(Localized(u8"未选择动作组","No action group selected"));
      return;
    }
    const auto& def=program.timelines.at(timelineId);
    const EiemControlPanel::Snapshot::Timeline* live=nullptr;
    const auto& timelines=Playback(p.id).timelines;
    if(auto found=timelines.find(timelineId);found!=timelines.end())live=&found->second;
    const bool playing=live!=nullptr;
    const bool paused=playing&&live->paused;
    const auto primaryAction=!playing||paused?Action::AnimationPlay:Action::AnimationPause;
    const char* primaryLabel=paused?Localized(u8"继续","Resume"):playing?Localized(u8"暂停","Pause"):Localized(u8"播放","Play");
    if(ImGui::Button(primaryLabel))Send(primaryAction,p.id,timelineId);
    Item(primaryAction,p.id,timelineId);
    const char* stopLbl=Localized(u8"停止","Stop");
    FlowSameLine(CalcButtonWidth(stopLbl));
    ImGui::BeginDisabled(!playing);
    if(ImGui::Button(stopLbl))Send(Action::AnimationStop,p.id,timelineId);
    Item(Action::AnimationStop,p.id,timelineId);
    ImGui::EndDisabled();
    if(showCamera&&TimelineHasCamera(p,timelineId)){
      const char* camLbl=Localized(u8"启用舞台镜头","Use stage camera");
      FlowSameLine(CalcCheckboxWidth(camLbl));
      bool camOn=IsCameraEnabled(p.id);
      if(CheckboxWrapped("bar_cam",camLbl,&camOn))
        Send(Action::CameraToggle,p.id,{},camOn?1.0:0.0);
      Item(Action::CameraToggle,p.id);
      if(camOn){
        const std::string barCamId="bar_cam_tune_"+timelineId;
        DrawCameraTuningControls(barCamId.c_str());
      }
    }
    const bool hasAudio=TimelineHasAudio(p,timelineId);
    bool hasRowChk=false;
    const auto* pr=StagePrefs(p.id);
    if(showAudio&&hasAudio){
      const char* audLbl=Localized(u8"启用音轨","Enable audio");
      bool audOn=!pr||pr->audioEnabled;
      if(CheckboxWrapped("bar_aud",audLbl,&audOn))
        Send(Action::AudioToggle,p.id,{},audOn?1.0:0.0);
      Item(Action::AudioToggle,p.id);
      if(TooltipHovered())
        WrappedTooltip(Localized(
            u8"关闭后仅静音该动作音轨，不影响动作与主时钟同步播放。",
            "Mutes this action's audio track without pausing animation clock sync."));
      hasRowChk=true;
    }
    if(showFollow&&!stageId.empty()&&StageRuntimeMode(p,stageId)==0){
      const char* folLbl=Localized(u8"跟随主角色移动","Follow main actor");
      if(hasRowChk)FlowSameLine(CalcCheckboxWidth(folLbl));
      bool folOn=!pr||pr->followMainActor;
      if(CheckboxWrapped("bar_fol",folLbl,&folOn))
        Send(Action::StageFollowToggle,p.id,{},folOn?1.0:0.0);
      Item(Action::StageFollowToggle,p.id);
      if(TooltipHovered())
        WrappedTooltip(Localized(
            u8"开启后整套舞台动作会实时跟随主角色根骨移动与转向，可一边走动一边播放舞蹈。",
            "Continuously anchor stage choreography to the live main character's root position and heading while moving."));
    }
    if(hasAudio){
      if(showAudio){
        double vol=(pr?pr->audioVolume:1.0)*100.0;
        ImGui::PushID("bar_audio_vol");
        if(SliderWithNumber(Localized(u8"音轨音量","Track Volume"),vol,0.0,200.0,"%.0f%%",Action::AudioVolume,p.id,timelineId))
          Send(Action::AudioVolume,p.id,{},vol/100.0);
        ImGui::PopID();
      }
      if(showMix){
        DrawAudioMixControls("##bar_mix_mode","bar_audio_dist");
      }
    }
    double duration=live?live->duration:0.0;
    std::string speedVar=live?live->speedVariable:std::string{};
    if(!live){
      const std::string activeProfile=view->activeProfiles.count(p.id)?view->activeProfiles.at(p.id):std::string{};
      for(const auto& rawMember:def.clips){
        const auto resolved=program.ResolvePlaybackId(rawMember,activeProfile);
        if(resolved.empty())continue;
        auto clipIt=p.shapeAnimations.find(resolved);
        if(clipIt==p.shapeAnimations.end())continue;
        duration=(std::max)(duration,clipIt->second.duration);
        if(speedVar.empty()&&!clipIt->second.speedVariable.empty())speedVar=clipIt->second.speedVariable;
      }
    }
    double time=live?live->seconds:0.0;
    if(duration>0.0){
      char timelineLabel[128];
      std::snprintf(timelineLabel,sizeof(timelineLabel),
                    Localized(u8"进度（总长 %.6g 秒）","Progress (%.6g s total)"),duration);
      ImGui::PushID("bar_seek");
      if(SliderWithNumber(timelineLabel,time,0.0,duration,"%.2f s",Action::AnimationSeek,p.id,timelineId))
        Send(Action::AnimationSeek,p.id,timelineId,time);
      ImGui::PopID();
    }
    if(showSpeed&&!speedVar.empty()){
      auto pkgVals=view->values.find(p.id);
      if(pkgVals!=view->values.end()&&pkgVals->second.count(speedVar)){
        double speed=pkgVals->second.at(speedVar);
        ImGui::PushID("bar_speed");
        if(SliderWithNumber(Localized(u8"速度倍率","Playback speed"),speed,.1,4.0,"%.2fx",Action::AnimationSpeed,p.id,timelineId)&&
           std::isfinite(speed)&&speed>0)
          Send(Action::AnimationSpeed,p.id,timelineId,speed);
        if(ImGui::Button(Localized(u8"恢复默认速度","Reset speed")))Send(Action::AnimationReset,p.id,timelineId);
        Item(Action::AnimationReset,p.id,timelineId);
        ImGui::PopID();
      }
    }
  }
  bool ProgramNode(const EiemDirectory::Package& p,const std::string& id){
    const auto& program=*p.program;const auto& u=program.ui.at(id);const auto& values=Playback(p.id).effective;
    if(hiddenShapes->count(u.variable))return false;
    bool disabled=false;try{if(u.visible&&!u.visible->Evaluate(values))return false;disabled=u.enabled&&!u.enabled->Evaluate(values);}catch(const std::exception& e){ImGui::TextWrapped("%s: %s",id.c_str(),e.what());return false;}
    ImGui::PushID(id.c_str());ImGui::BeginDisabled(disabled);
    auto children=[&](){auto f=program.children.find(id);if(f==program.children.end()||f->second.empty())return;
      const float minColWidth=std::max(110.f,fontSize*6.5f);
      const bool useTable=u.type=="row"&&f->second.size()>1&&ImGui::GetContentRegionAvail().x>=minColWidth*float(f->second.size());
      if(useTable){
        // Framed headers extend by half the window padding. Include that margin
        // in the outer row so the last control stays inside its table clip rect.
        const auto& last=program.ui.at(f->second.back());
        const bool matchHeader=last.alignRight&&!u.parent.empty()&&program.ui.at(u.parent).type=="group"&&ImGui::TableGetColumnCount()==0;
        const float width=matchHeader?ImGui::GetContentRegionAvail().x+std::floor(ImGui::GetStyle().WindowPadding.x*0.5f):0.f;
        if(ImGui::BeginTable("##row",int(f->second.size()),ImGuiTableFlags_SizingStretchSame,{width,0.f})){
          for(const auto& child:f->second){ImGui::TableNextColumn();ProgramNode(p,child);}
          ImGui::EndTable();
        }
      }
      else for(const auto& child:f->second)ProgramNode(p,child);};
    if(u.type=="group"){if(ImGui::CollapsingHeader(u.label.c_str(),u.expanded?ImGuiTreeNodeFlags_DefaultOpen:0))children();}
    else if(u.type=="row")children();
    else if(u.type=="tabs"){if(ImGui::BeginTabBar("##tabs",ImGuiTabBarFlags_FittingPolicyScroll)){children();ImGui::EndTabBar();}}
    else if(u.type=="tab"){if(ImGui::BeginTabItem(u.label.c_str())){children();ImGui::EndTabItem();}}
    else if(u.type=="button"){
      if(u.alignRight)AlignControlRight(ImGui::CalcTextSize(u.label.c_str(),nullptr,true).x+2.f*ImGui::GetStyle().FramePadding.x);
      if(ImGui::Button(u.label.c_str()))Send(Action::InvokeAction,p.id,u.action);
      Item(Action::InvokeAction,p.id,u.action);
    }
    else if(u.type=="dropdown"){
      const auto& param=program.parameters.at(u.variable);
      const int current=int(std::llround(view->values.at(p.id).at(u.variable)));
      const char* preview=(current>=0&&size_t(current)<u.options.size())?u.options[size_t(current)].c_str():"";
      if(!u.label.empty())ImGui::TextWrapped("%s",u.label.c_str());
      ImGui::SetNextItemWidth(-1);
      const bool opened=ImGui::BeginCombo("##dropdown",preview);
      Item(Action::Value,p.id,u.variable);
      if(opened){
        for(size_t i=0;i<u.options.size();++i){
          ImGui::PushID(int(i));
          const bool selected=int(i)==current;
          if(ImGui::Selectable(u.options[i].c_str(),selected)&&!selected)
            Send(Action::Value,p.id,u.variable,double(i));
          if(selected)ImGui::SetItemDefaultFocus();
          ImGui::PopID();
        }
        ImGui::EndCombo();
      }
      if(!u.description.empty()&&TooltipHovered())
        WrappedTooltip(u.description.c_str());
      (void)param;
    }
    else if(u.type=="actor_picker"){
      std::string targetStage=u.stage;
      const EiemAnim::AnimSession* liveSession=nullptr;
      for(const auto& [sid,s]:view->stageSessions){
        if(s.kind!=EiemAnim::SessionKind::StageGroup||!s.stage||s.package!=p.id)continue;
        if(!targetStage.empty()&&s.stage->stageId!=targetStage)continue;
        if(auto stIt=program.stages.find(s.stage->stageId);stIt!=program.stages.end()&&
           std::find(stIt->second.slots.begin(),stIt->second.slots.end(),u.slot)!=stIt->second.slots.end()){
          liveSession=&s;
          targetStage=s.stage->stageId;
          break;
        }
      }
      if(targetStage.empty()){
        for(const auto& [stId,stDef]:program.stages){
          if(stDef.global)continue;
          if(std::find(stDef.slots.begin(),stDef.slots.end(),u.slot)!=stDef.slots.end()){
            targetStage=stId;
            break;
          }
        }
      }
      if(liveSession)DrawSessionActorPicker(p,*liveSession,u.slot,u.label,u.description);
      else if(!targetStage.empty())DrawDraftActorPicker(p,targetStage,u.slot,u.label,u.description);
    }
    else if(u.type=="action_selector"){
      const std::vector<ActionEntry>* entriesPtr=nullptr;
      ActionEntry cur;
      if(!ResolveActiveAction(p,entriesPtr,cur)){
        TextDisabledWrapped(Localized(u8"暂无已启用的动作 Mod","No enabled action Mods"));
      }else{
        const auto& entries=*entriesPtr;
        bool filterByCollection=false;
        if(u.grouped&&DrawCollectionFilterCombo(entries,actionSelectorPackFilter,"##ActionPackSelector",
                                                u8"动作合集（共 %zu 个分组）","Action Collection (%zu groups)",
                                                filterByCollection)){
          if(CollectionBucketKey(cur)!=actionSelectorPackFilter){
            for(const auto& e:entries){
              if(CollectionBucketKey(e)==actionSelectorPackFilter){
                selectedActionPackage=e.pkg->id;
                selectedActionItem=e.itemId;
                Send(Action::AnimationSelect,e.pkg->id,e.itemId);
                break;
              }
            }
          }
        }
        size_t visibleCount=0;
        for(const auto& e:entries){
          if(!filterByCollection||CollectionBucketKey(e)==actionSelectorPackFilter)
            ++visibleCount;
        }
        const std::string heading=(u.label!=u.id&&!u.label.empty())?u.label:std::string(Localized(u8"新建播放组 · 动作选择（仅设置下一组）","Next Group Action (does not alter running groups)"));
        if(visibleCount>1){
          char hdrBuf[128];
          std::snprintf(hdrBuf,sizeof(hdrBuf),Localized(u8"%s（共 %zu 个）","%s (%zu)"),heading.c_str(),visibleCount);
          ImGui::TextUnformatted(hdrBuf);
        }else{
          ImGui::TextUnformatted(heading.c_str());
        }
        ImGui::SetNextItemWidth(-1);
        std::string preview=cur.label;
        if(cur.playing)preview+=cur.paused?Localized(u8"（已暂停）"," (paused)"):Localized(u8"（播放中）"," (playing)");
        const bool opened=ImGui::BeginCombo("##ActionSelector",preview.c_str());
        Item(Action::AnimationSelect,cur.pkg->id);
        if(opened){
          if(visibleCount>6){
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##action_filter",
                Localized(u8"搜索动作名称、Mod 或人数...","Search action, mod, or slot count..."),
                actionSelectorFilter,sizeof(actionSelectorFilter));
          }else{
            actionSelectorFilter[0]='\0';
          }
          for(size_t i=0;i<entries.size();++i){
            const auto& e=entries[i];
            if(filterByCollection&&CollectionBucketKey(e)!=actionSelectorPackFilter)
              continue;
            if(actionSelectorFilter[0]&&!ContainsInsensitive(e.label,actionSelectorFilter)&&
               !ContainsInsensitive(e.pkg->id,actionSelectorFilter))
              continue;
            ImGui::PushID(int(i));
            std::string lbl=e.label;
            if(e.playing)lbl+=e.paused?Localized(u8"（已暂停）"," (paused)"):Localized(u8"（播放中）"," (playing)");
            const bool isSel=(e.pkg->id==cur.pkg->id&&e.itemId==cur.itemId);
            if(ImGui::Selectable(lbl.c_str(),isSel)){
              selectedActionPackage=e.pkg->id;
              selectedActionItem=e.itemId;
              Send(Action::AnimationSelect,e.pkg->id,e.itemId);
            }
            Item(Action::AnimationSelect,e.pkg->id,e.itemId);
            if(isSel)ImGui::SetItemDefaultFocus();
            ImGui::PopID();
          }
          ImGui::EndCombo();
        }
        if(!u.description.empty()&&TooltipHovered())
          WrappedTooltip(u.description.c_str());
      }
    }
    else if(u.type=="stage_mode_picker"){
      const std::vector<ActionEntry>* entriesPtr=nullptr;
      ActionEntry cur;
      if(ResolveActiveAction(p,entriesPtr,cur)&&cur.isTimeline&&!cur.stageId.empty()){
        DrawStageModeSelector(*cur.pkg,cur.stageId);
      }
    }
    else if(u.type=="stage_groups"){
      if(!u.timeline.empty()||!u.stage.empty()){
        std::string targetTimeline=u.timeline;
        if(targetTimeline.empty()&&!u.stage.empty()){
          for(const auto& [tlId,tlState]:Playback(p.id).timelines){
            auto defIt=program.timelines.find(tlId);
            if(defIt!=program.timelines.end()&&defIt->second.stage==u.stage){targetTimeline=tlId;break;}
          }
          if(targetTimeline.empty()){
            for(const auto& [tlId,def]:program.timelines){
              if(def.stage==u.stage){targetTimeline=tlId;break;}
            }
          }
        }
        const bool hasStage=!u.stage.empty()&&program.stages.count(u.stage)!=0;
        if(hasStage){
          DrawFreeStageWorkspace(p,u.stage,targetTimeline,u.showProfile,u.showSpeed,u.showCamera,u.showAudio,u.showMix);
        }else{
          DrawTimelineBar(p,targetTimeline,{},u.showProfile,u.showSpeed,u.stage,u.showCamera,u.showAudio,u.showMix,u.showFollow);
        }
      }else{
        const std::vector<ActionEntry>* entriesPtr=nullptr;
        ActionEntry cur;
        if(ResolveActiveAction(p,entriesPtr,cur)){
          ImGui::PushID(cur.pkg->id.c_str());
          ImGui::PushID(cur.itemId.c_str());
          if(cur.isTimeline){
            const bool hasStage=!cur.stageId.empty()&&cur.pkg->program&&cur.pkg->program->stages.count(cur.stageId)!=0;
            if(hasStage){
              // Unified top creator for BOTH Replace Mode & Free Mode — never alters running groups below!
              DrawFreeStageWorkspace(*cur.pkg,cur.stageId,cur.itemId,u.showProfile,u.showSpeed,u.showCamera,u.showAudio,u.showMix,false);
            }else{
              DrawTimelineBar(*cur.pkg,cur.itemId,{},u.showProfile,u.showSpeed,cur.stageId,u.showCamera,u.showAudio,u.showMix,u.showFollow);
            }
          }else{
            DrawStandaloneClipControls(*cur.pkg,cur.itemId);
          }
          ImGui::PopID();
          ImGui::PopID();
        }
        // Always show ALL active playback groups (both Replace & Free Mode) across ALL actions & Mods below!
        DrawGlobalActivePlaybackGroups(u.showProfile,u.showSpeed,u.showCamera,u.showAudio,u.showMix);
      }
    }
    else if(u.type=="stage_camera_toggle"){
      const std::vector<ActionEntry>* entriesPtr=nullptr;
      ActionEntry cur;
      const bool hasCur=ResolveActiveAction(p,entriesPtr,cur)&&cur.isTimeline&&TimelineHasCamera(*cur.pkg,cur.itemId);
      std::string targetPkgId;
      bool activeCamLive=false;
      if(view->graph){
        std::map<std::string,const EiemDirectory::Package*> pkgById;
        for(const auto& pkg:*view->graph)pkgById.emplace(pkg.id,&pkg);
        // Priority 1: any active StageGroup AnimSession with a camera track (ALL sessions #1..#N!).
        for(const auto& [sid,s]:view->stageSessions){
          if(s.kind!=EiemAnim::SessionKind::StageGroup||!s.stage)continue;
          auto pIt=pkgById.find(s.package);
          if(pIt==pkgById.end())continue;
          const auto clk=SessionClock(s);
          if(!clk.timelineId.empty()&&TimelineHasCamera(*pIt->second,clk.timelineId)){
            targetPkgId=s.package;
            activeCamLive=true;
            break;
          }
        }
        // Priority 2: any currently playing non-stage camera timeline.
        if(!activeCamLive){
          for(const auto& pkg:*view->graph){
            if(!pkg.program)continue;
            const auto& pb=PlaybackFor(*view,playbackUpdate.get(),pkg.id);
            for(const auto& [tlId,tl]:pb.timelines){
              if(!tl.id.empty()&&TimelineHasCamera(pkg,tlId)){
                targetPkgId=pkg.id;
                activeCamLive=true;
                break;
              }
            }
            if(activeCamLive)break;
          }
        }
        // Priority 3: currently selected action in the top dropdown.
        if(targetPkgId.empty()&&hasCur)targetPkgId=cur.pkg->id;
        // Priority 4: any installed action Mod that defines at least one camera timeline.
        if(targetPkgId.empty()){
          for(const auto& pkg:*view->graph){
            if(!pkg.program)continue;
            for(const auto& [tlId,_tl]:pkg.program->timelines){
              if(TimelineHasCamera(pkg,tlId)){
                targetPkgId=pkg.id;
                break;
              }
            }
            if(!targetPkgId.empty())break;
          }
        }
      }else if(hasCur){
        targetPkgId=cur.pkg->id;
      }
      if(!targetPkgId.empty()){
        bool camOn=IsCameraEnabled(targetPkgId);
        std::string lbl=(u.label!=u.id&&!u.label.empty())?u.label:std::string(Localized(u8"启用舞台镜头","Use stage camera"));
        if(activeCamLive&&camOn)lbl+=Localized(u8"（镜头接管中）"," (Camera active)");
        if(CheckboxWrapped("stg_cam",lbl.c_str(),&camOn))
          Send(Action::CameraToggle,targetPkgId,{},camOn?1.0:0.0);
        Item(Action::CameraToggle,targetPkgId);
        if(!u.description.empty()&&TooltipHovered())
          WrappedTooltip(u.description.c_str());
      }
    }
    else if(u.type=="stage_follow_toggle"){
      const std::vector<ActionEntry>* entriesPtr=nullptr;
      ActionEntry cur;
      if(ResolveActiveAction(p,entriesPtr,cur)&&cur.isTimeline&&!cur.stageId.empty()&&StageRuntimeMode(*cur.pkg,cur.stageId)==0){
        const auto* pr=StagePrefs(cur.pkg->id);
        bool folOn=!pr||pr->followMainActor;
        const std::string lbl=(u.label!=u.id&&!u.label.empty())?u.label:std::string(Localized(u8"跟随主角色移动","Follow main actor"));
        if(CheckboxWrapped("stg_fol",lbl.c_str(),&folOn))
          Send(Action::StageFollowToggle,cur.pkg->id,{},folOn?1.0:0.0);
        Item(Action::StageFollowToggle,cur.pkg->id);
        if(TooltipHovered())
          WrappedTooltip(!u.description.empty()?u.description.c_str():Localized(
              u8"开启后整套舞台动作会实时跟随主角色根骨移动与转向，可一边走动一边播放舞蹈。",
              "Continuously anchor stage choreography to the live main character's root position and heading while moving."));
      }
    }
    else if(u.type=="audio_controls"){
      const auto* pr=StagePrefs(p.id);
      bool audOn=!pr||pr->audioEnabled;
      const std::string lbl=(u.label!=u.id&&!u.label.empty())?u.label:std::string(Localized(u8"启用音频","Enable audio"));
      if(CheckboxWrapped("mod_aud",lbl.c_str(),&audOn))
        Send(Action::AudioToggle,p.id,{},audOn?1.0:0.0);
      Item(Action::AudioToggle,p.id);
      double vol=(pr?pr->audioVolume:1.0)*100.0;
      ImGui::PushID("mod_audio_vol");
      if(SliderWithNumber(Localized(u8"音量","Volume"),vol,0.0,200.0,"%.0f%%",Action::AudioVolume,p.id,u.id))
        Send(Action::AudioVolume,p.id,{},vol/100.0);
      ImGui::PopID();
    }
    else if(u.type=="stage_audio_controls"){
      const std::vector<ActionEntry>* entriesPtr=nullptr;
      ActionEntry cur;
      if(ResolveActiveAction(p,entriesPtr,cur)&&cur.isTimeline&&TimelineHasAudio(*cur.pkg,cur.itemId)){
        const auto* pr=StagePrefs(cur.pkg->id);
        bool audOn=!pr||pr->audioEnabled;
        const std::string lbl=(u.label!=u.id&&!u.label.empty())?u.label:std::string(Localized(u8"启用动作音轨","Enable audio track"));
        if(CheckboxWrapped("stg_aud",lbl.c_str(),&audOn))
          Send(Action::AudioToggle,cur.pkg->id,{},audOn?1.0:0.0);
        Item(Action::AudioToggle,cur.pkg->id);
        if(TooltipHovered())
          WrappedTooltip(Localized(
              u8"本动作 Mod 的总音轨开关；各播放组卡片内也可单独静音与调节各自音量。",
              "Master audio toggle for this action Mod; individual playback group cards also provide per-group mute and volume controls."));
        double vol=(pr?pr->audioVolume:1.0)*100.0;
        ImGui::PushID("stg_audio_vol");
        if(SliderWithNumber(Localized(u8"音轨音量","Track Volume"),vol,0.0,200.0,"%.0f%%",Action::AudioVolume,cur.pkg->id,cur.itemId))
          Send(Action::AudioVolume,cur.pkg->id,{},vol/100.0);
        ImGui::PopID();
      }
    }
    else if(u.type=="stage_audio_mix"){
      const auto& entries=CollectActionEntries(p);
      const bool anyAudio=std::any_of(entries.begin(),entries.end(),[&](const ActionEntry& e){
        return e.isTimeline&&TimelineHasAudio(*e.pkg,e.itemId);
      });
      if(anyAudio)DrawAudioMixControls("##stg_mix_mode","stg_audio_dist");
    }
    else if(u.type=="timeline_bar"){
      std::string targetTimeline=u.timeline;
      if(targetTimeline.empty()&&!u.stage.empty()){
        for(const auto& [tlId,tlState]:Playback(p.id).timelines){
          auto defIt=program.timelines.find(tlId);
          if(defIt!=program.timelines.end()&&defIt->second.stage==u.stage){targetTimeline=tlId;break;}
        }
        if(targetTimeline.empty()){
          for(const auto& [tlId,def]:program.timelines){
            if(def.stage==u.stage){targetTimeline=tlId;break;}
          }
        }
      }
      if(targetTimeline.empty()){
        const auto& state=Playback(p.id);
        if(state.selectedTimeline)targetTimeline=state.selectedTimeline->id;
        else if(!state.timelines.empty())targetTimeline=state.timelines.begin()->first;
        else if(program.timelines.size()==1)targetTimeline=program.timelines.begin()->first;
      }
      std::string heading=u.label;
      if(heading==u.id&&!targetTimeline.empty()&&program.timelines.count(targetTimeline)){
        const auto& def=program.timelines.at(targetTimeline);
        heading=!def.label.empty()?def.label:targetTimeline.substr(8);
      }
      const bool hasStage=!u.stage.empty()&&program.stages.count(u.stage)!=0;
      if(hasStage)DrawStageModeSelector(p,u.stage);
      if(hasStage){
        DrawFreeStageWorkspace(p,u.stage,targetTimeline,u.showProfile,u.showSpeed,u.showCamera,u.showAudio,u.showMix);
      }else{
        DrawTimelineBar(p,targetTimeline,heading,u.showProfile,u.showSpeed,u.stage,u.showCamera,u.showAudio,u.showMix,u.showFollow);
        if(!u.description.empty()&&TooltipHovered())
          WrappedTooltip(u.description.c_str());
      }
    }
    else if(u.type=="text"){if(u.variable.empty())ImGui::TextWrapped("%s",u.label.c_str());else ImGui::TextWrapped("%s: %.6g",u.label.c_str(),values.at(u.variable));}
    else Parameter(p,program.parameters.at(u.variable),u.type,u.label,u.alignRight);
    ImGui::EndDisabled();ImGui::PopID();return true;
  }
  void ProgramParameters(const EiemDirectory::Package& p){
    if(const auto& error=Playback(p.id).error;!error.empty())ImGui::TextWrapped("%s",error.c_str());
    try{const auto& program=*p.program;
      auto root=program.children.find("");
      if(root!=program.children.end())for(const auto& id:root->second){
        if(program.ui.at(id).scope=="actions")continue;
        ProgramNode(p,id);
      }
      for(const auto& row:program.parameters){const auto& parameter=row.second;
        if(hiddenShapes->count(row.first)||!parameter.exposed||program.placedParameters.count(row.first))continue;
        ImGui::PushID(row.first.c_str());Parameter(p,parameter,parameter.uiType,parameter.label);ImGui::PopID();}
    }catch(const std::exception& e){ImGui::TextWrapped(Localized(u8"UI 表达式错误: %s","UI expression error: %s"),e.what());}
  }
  void CustomSettings(const EiemDirectory::Package& p) {
    const bool expanded=ImGui::CollapsingHeader(Localized(u8"作者窗口###author-window","Author window###author-window"));
    Item(Action::BrowseCharacter,p.id,"author-window");
    if(!expanded)return;
    bool enabled=view->customGuiEnabled.at(p.id);
    if(CheckboxWrapped("allow_gui",Localized(u8"允许作者窗口","Allow author window"),&enabled))Send(Action::GuiEnabled,p.id,{},enabled?1:0);
    Item(Action::GuiEnabled,p.id);
    bool opened=store.GuiSession(p.id)!=0;
    const char* toggleLbl=opened?Localized(u8"关闭作者窗口","Close author window"):Localized(u8"打开作者窗口","Open author window");
    FlowSameLine(CalcButtonWidth(toggleLbl));
    ImGui::BeginDisabled(!enabled||!p.customGui.error.empty()||!p.loadError.empty());
    if(ImGui::Button(toggleLbl)&&
       !store.ToggleGui(*view,p.id))customErrors[p.id].clear();
    Item(Action::BrowseCharacter,p.id,"toggle-author-window");
    ImGui::EndDisabled();
    if(p.customGui.key.vk)TextDisabledWrapped(EiemFormatKeyChord(p.customGui.key).c_str());
    if(!p.customGui.error.empty())ImGui::TextWrapped("%s",p.customGui.error.c_str());
    if(auto failure=customErrors.find(p.id);failure!=customErrors.end())
      ImGui::TextWrapped("%s",failure->second.empty()?Localized(u8"作者面板打开数量已达上限","Too many author panels are open."):failure->second.c_str());
    if(auto editor=custom.find(p.id);editor!=custom.end()&&GetTickCount64()<editor->second.queueNoticeUntil)
      ImGui::TextWrapped("%s",QueueFullMessage());
    if(!p.program)if(const auto& error=Playback(p.id).error;!error.empty())
      ImGui::TextWrapped("%s",error.c_str());
  }
  void DrawCustom(const std::map<std::string,uint64_t>& open) {
    if(!view||!view->graph||open.empty())return;
    for(const auto& p:*view->graph)if(open.count(p.id)) {
      if(!view->customGuiEnabled.count(p.id)||!view->customGuiEnabled.at(p.id)||
         !p.customGui.error.empty()||!p.loadError.empty()){store.CloseGui(p.id);continue;}
      auto [item,created]=custom.try_emplace(p.id,p.id,customState,open.at(p.id));
      auto& editor=item->second;
      if(created)editor.script.LoadFile((p.root/"mod.ini").u8string(),p.customGui.script);
      EiemLuaUi::ImageLoader images=[&](const char* path,ImVec2 sampleSize){
        return customImages.Load(device.Get(),editor.session,p.root,path,sampleSize);
      };
      EiemVariables writes;
      const auto& state=Playback(p.id);
      if(editor.script.Draw(state.effective,writes,p.defaults,&images,state.clips,p.program.get())) {
        customErrors.erase(p.id);
        auto requests=editor.script.TakeRequests();
        if(!requests.empty()&&!store.Submit({view->revision,editor.session,Action::GuiRequests,p.id,{},0,std::move(requests)}))
          QueueFull(editor.queueNoticeUntil,"customGui=",p.id);
      } else {
        customErrors[p.id]=editor.script.error;
        store.Report("customGui="+p.id+" reason="+editor.script.error);
        store.CloseGui(p.id);
      }
      if(editor.script.closeRequested)store.CloseGui(p.id);
    }
  }
  void Keys(const EiemDirectory::Package& p,std::pair<std::string,std::string>& nextHold) {
    if(HasKeys(p)){
      bool active=view->keySwitchEnabled.at(p.id);
      if(CheckboxWrapped("mod_keys",Localized(u8"响应此 Mod 的快捷键","Enable shortcuts for this Mod"),&active))Send(Action::Keyboard,p.id,{},active?1:0);
      Item(Action::Keyboard,p.id);
    }
    if(p.program){
      if(const auto& error=Playback(p.id).error;!error.empty())ImGui::TextWrapped("%s",error.c_str());
      auto button=[&](const std::string& id,const std::string& label){
        ImGui::PushID(id.c_str());
        if(ImGui::Button(label.c_str()))Send(Action::InvokeAction,p.id,id);
        Item(Action::InvokeAction,p.id,id);
        ImGui::PopID();
      };
      std::set<std::string> offered;
      for(const auto& event:p.program->events){
        const auto& action=p.program->actions.at(event.action);
        const auto label="["+EiemFormatKeyChord(event.key)+"] "+action.label;
        if(action.exposed&&event.trigger!="hold"&&offered.insert(event.action).second)button(event.action,label);
        else ImGui::TextWrapped("%s",label.c_str());
      }
      if(p.program->ui.empty())for(const auto& [id,action]:p.program->actions)
        if(action.exposed&&!offered.count(id))button(id,action.label);
    }
    for(const auto& [id,clip]:p.shapeAnimations)
      if(clip.key.vk)ImGui::TextWrapped("[%s] %s",EiemFormatKeyChord(clip.key).c_str(),clip.label.c_str());
      for(const auto& b:p.bindings){
        ImGui::PushID(b.id.c_str());auto control=p.controls.find(b.variable);
        const auto& name=!b.label.empty()?b.label:(control==p.controls.end()?b.id:control->second.label);
        std::ostringstream label;label<<'['<<EiemFormatKeyChord(b.key)<<"]  "<<name;
        if(b.type=="hold")label<<Localized(u8"  按住 -> ","  Hold -> ")<<b.values.front();label<<"    "<<view->values.at(p.id).at(b.variable);
        const float btnH=std::max(28.f,ImGui::GetFrameHeight()+6.f);
        bool clicked=ImGui::Button(label.str().c_str(),{-1,btnH});
        Item(b.type=="hold"?Action::Hold:Action::Invoke,p.id,name);
        if(b.type=="hold"){if(ImGui::IsItemActive()&&ImGui::IsMouseDown(ImGuiMouseButton_Left))nextHold={p.id,b.id};}
        else if(clicked)Send(Action::Invoke,p.id,b.id);
        ImGui::PopID();
      }
  }
  void Parameters(const EiemDirectory::Package& p) {
    if(!p.customGui.script.empty())CustomSettings(p);
    if(p.program)ProgramParameters(p);
      for(const auto& row:p.controls){
        if(p.program&&p.program->parameters.count(row.first))continue;
        if(p.materialTracks.count(row.first)||hiddenShapes->count(row.first)||EffectToggle(p,row.first))continue;
        ImGui::PushID(row.first.c_str());double value=view->values.at(p.id).at(row.first);const auto& c=row.second;
        if(c.minimum==c.maximum)ImGui::TextWrapped("%s = %.3f",c.label.c_str(),value);
        else if(SliderWithNumber(c.label.c_str(),value,c.minimum,c.maximum,"%.3f",Action::Value,p.id,row.first))
          Send(Action::Value,p.id,row.first,value);
        ImGui::PopID();
      }
  }
  void Animations(const EiemDirectory::Package& p) {
    // Collect clips that belong internally to any [Timeline...] (including [Variant...] candidates)
    // so the action-group dropdown shows clean Action Groups instead of dumping raw body variants,
    // camera tracks, or audio tracks!
    std::set<std::string> timelineOwnedClips;
    const bool hasTimelines=p.program&&!p.program->timelines.empty();
    if(hasTimelines){
      for(const auto& [tlId,def]:p.program->timelines){
        for(const auto& raw:def.clips){
          for(const auto& cand:p.program->PlaybackCandidates(raw))timelineOwnedClips.insert(cand);
        }
        for(const auto& [slotId,raw]:def.slotClips){
          for(const auto& cand:p.program->PlaybackCandidates(raw))timelineOwnedClips.insert(cand);
        }
      }
    }

    // Determine currently selected Timeline (action group) if this Mod declares timelines.
    std::string selectedTl;
    if(hasTimelines){
      for(const auto& [sid,s]:view->stageSessions){
        if(s.kind==EiemAnim::SessionKind::StageGroup&&s.package==p.id){
          const auto clk=SessionClock(s);
          if(!clk.timelineId.empty()&&p.program->timelines.count(clk.timelineId)){
            selectedTl=clk.timelineId;
            break;
          }
        }
      }
      if(selectedTl.empty()){
        if(const auto& timelines=Playback(p.id).timelines;!timelines.empty())
          selectedTl=timelines.begin()->first;
      }
      if(selectedTl.empty()){
        if(const auto* pr=StagePrefs(p.id);pr&&!pr->selectedTimeline.empty()&&p.program->timelines.count(pr->selectedTimeline))
          selectedTl=pr->selectedTimeline;
      }
      if(selectedTl.empty())selectedTl=p.program->timelines.begin()->first;
    }

    auto current=p.shapeAnimations.find(view->animationSelection.at(p.id));
    if(current!=p.shapeAnimations.end()&&timelineOwnedClips.count(current->first))current=p.shapeAnimations.end();
    if(!hasTimelines&&current==p.shapeAnimations.end()&&p.shapeAnimations.size()==1)current=p.shapeAnimations.begin();

    std::string previewStr;
    if(!selectedTl.empty()&&current==p.shapeAnimations.end()){
      const auto& def=p.program->timelines.at(selectedTl);
      previewStr=!def.label.empty()?def.label:selectedTl.substr(8);
    }else if(current!=p.shapeAnimations.end()){
      previewStr=current->second.label;
    }else{
      previewStr=Localized(u8"选择动作组","Select an action group");
    }

    ImGui::TextUnformatted(Localized(u8"动作组","Action Group"));
    ImGui::SetNextItemWidth(-1);
    const bool pickGroup=ImGui::BeginCombo("##AnimationGroup",previewStr.c_str());
    Item(Action::AnimationSelect,p.id);
    if(pickGroup){
      if(hasTimelines)for(const auto& [id,group]:p.program->timelines){
        ImGui::PushID(id.c_str());
        std::string label=!group.label.empty()?group.label:id.substr(8);
        const bool tlPlaying=Playback(p.id).timelines.count(id)!=0||StageTimelinePlayState(p.id,id).first;
        if(tlPlaying)label+=Localized(u8"（播放中）"," (playing)");
        const bool isSel=(id==selectedTl&&current==p.shapeAnimations.end());
        if(ImGui::Selectable(label.c_str(),isSel))Send(Action::AnimationSelect,p.id,id);
        Item(Action::AnimationSelect,p.id,id);
        if(isSel)ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      }
      for(auto option=p.shapeAnimations.begin();option!=p.shapeAnimations.end();++option){
        const auto& clip=option->second;
        if(timelineOwnedClips.count(clip.id))continue;
        ImGui::PushID(clip.id.c_str());
        auto label=clip.key.vk?clip.label+"  ["+EiemFormatKeyChord(clip.key)+"]":clip.label;
        if(view->boundAnimations.count({p.id,clip.id}))label+=Localized(u8"（已接管）"," (active)");
        else if(!clip.DrivesGameRig()&&clip.faceTracks.empty()){
          const auto& state=Playback(p.id).clips.at(clip.id);
          if(state.playing)label+=state.paused?Localized(u8"（已暂停）"," (paused)"):
                                                   Localized(u8"（播放中）"," (playing)");
        }
        if(ImGui::Selectable(label.c_str(),option==current))Send(Action::AnimationSelect,p.id,clip.id);
        Item(Action::AnimationSelect,p.id,clip.id);
        if(option==current)ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }

    // Unified Stage Action Group view (same AnimSession deck for both Replace & Free Mode!).
    if(!selectedTl.empty()&&current==p.shapeAnimations.end()){
      const auto& def=p.program->timelines.at(selectedTl);
      ImGui::PushID(selectedTl.c_str());
      const bool hasStage=!def.stage.empty()&&p.program->stages.count(def.stage)!=0;
      if(hasStage){
        DrawStageModeSelector(p,def.stage);
        DrawFreeStageWorkspace(p,def.stage,selectedTl,true,true);
      }else{
        DrawTimelineBar(p,selectedTl,{},true,true,def.stage);
      }
      ImGui::PopID();
      return;
    }

    if(current!=p.shapeAnimations.end()){
      DrawStandaloneClipControls(p,current->first);
    }
  }
  static bool ContainsInsensitive(std::string_view haystack,std::string_view needle){
    if(needle.empty())return true;
    const auto lowHay=EiemCharacterMods::LowerAscii(haystack);
    const auto lowNeedle=EiemCharacterMods::LowerAscii(needle);
    return lowHay.find(lowNeedle)!=std::string::npos;
  }
  std::string GroupDisplayLabel(const std::string& id) const {
    return EiemCharacterMods::TargetDisplayLabel(id,english,(view&&view->displayNames)?view->displayNames.get():nullptr);
  }
  bool IsCharacterLive(const std::string& id) const {
    return view&&!id.empty()&&view->liveCharacters.count(id)!=0;
  }
  void DrawEffectCheckboxes(const EiemDirectory::Package& p){
    std::set<std::string> effectVariables;
    for(const auto& [id,effect]:p.effects){
      if(!effectVariables.insert(effect.variable).second)continue;
      auto control=p.controls.find(effect.variable);
      auto values=view->values.find(p.id);
      if(control==p.controls.end()||values==view->values.end()||!values->second.count(effect.variable))continue;
      if(p.program){
        auto param=p.program->parameters.find(effect.variable);
        if(param!=p.program->parameters.end()&&(!param->second.exposed||param->second.IsReadOnly()))continue;
      }
      bool enabled=values->second.at(effect.variable)>=.5;
      ImGui::PushID(effect.variable.c_str());
      if(CheckboxWrapped("eff",control->second.label.c_str(),&enabled))Send(Action::Value,p.id,effect.variable,enabled?1:0);
      Item(Action::Value,p.id,effect.variable);
      ImGui::PopID();
    }
  }
  void EffectsView(const EiemCharacterMods::Group& group){
    size_t standaloneCount=0,bundledCount=0;
    for(const auto& member:group.members){
      const auto& p=view->graph->at(member.package);
      if(EiemCharacterMods::IsStandaloneEffect(p))++standaloneCount;
      else ++bundledCount;
    }
    if(!effectsIncludeBundledExplicit)effectsIncludeBundled=(standaloneCount==0);
    if(bundledCount>0){
      char chkLbl[128];
      std::snprintf(chkLbl,sizeof(chkLbl),
          Localized(u8"包含角色/武器皮肤内置特效 (%zu)","Include skin/weapon bundled effects (%zu)"),bundledCount);
      if(CheckboxWrapped("fx_bundled",chkLbl,&effectsIncludeBundled))effectsIncludeBundledExplicit=true;
    }
    const char* filterKinds[]={
      Localized(u8"全部特效目标","All Effect Targets"),
      Localized(u8"仅角色特效","Character Effects"),
      Localized(u8"仅武器特效","Weapon Effects"),
      Localized(u8"其它/独立特效","Other / Standalone")
    };
    ImGui::SetNextItemWidth(-1);
    ImGui::Combo("##fx_kind_filter",&effectsFilterMode,filterKinds,4);
    if(group.members.size()>4){
      const bool hasFilter=modFilter[0]!='\0';
      const float clearW=hasFilter?(CalcButtonWidth("X",true)+ImGui::GetStyle().ItemSpacing.x):0.f;
      ImGui::SetNextItemWidth(std::max(100.f,ImGui::GetContentRegionAvail().x-clearW));
      ImGui::InputTextWithHint("##fx_search",
          Localized(u8"搜索特效 Mod / 角色 / 武器...","Search effect Mod / target..."),
          modFilter,sizeof(modFilter));
      if(hasFilter){ImGui::SameLine();if(ImGui::SmallButton("X##fx_clr"))modFilter[0]='\0';}
    }
    struct VisibleFx {
      const EiemDirectory::Package* pkg=nullptr;
      bool standalone=false;
      std::string targetSummary;
    };
    std::vector<VisibleFx> visible;
    for(const auto& member:group.members){
      const auto& p=view->graph->at(member.package);
      const bool standalone=EiemCharacterMods::IsStandaloneEffect(p);
      if(!standalone&&!effectsIncludeBundled)continue;
      std::set<std::string> targetIds;
      bool hasChar=false,hasWpn=false;
      auto collectTarget=[&](const std::string& path){
        if(path.empty())return;
        auto tid=EiemCharacterMods::AppearanceTarget(path);
        if(tid.empty())return;
        if(EiemCharacterMods::IsWeaponId(tid))hasWpn=true;
        else if(!EiemCharacterMods::IsNpcId(tid))hasChar=true;
        targetIds.insert(std::move(tid));
      };
      for(const auto& [eid,eff]:p.effects){
        collectTarget(eff.targetPath);
        collectTarget(eff.targetPrefab);
        for(const auto& lod:eff.lodTargets)collectTarget(lod.path);
      }
      if(effectsFilterMode==1&&!hasChar)continue;
      if(effectsFilterMode==2&&!hasWpn)continue;
      if(effectsFilterMode==3&&(hasChar||hasWpn))continue;
      std::string summary;
      for(const auto& tid:targetIds){
        if(!summary.empty())summary+=", ";
        summary+=GroupDisplayLabel(tid);
      }
      if(summary.empty())summary=Localized(u8"通用 / 独立目标","Standalone / Other");
      if(modFilter[0]!='\0'&&!ContainsInsensitive(Label(p)+" "+summary,modFilter))continue;
      visible.push_back({&p,standalone,std::move(summary)});
    }
    if(visible.empty()){
      TextDisabledWrapped(Localized(u8"当前筛选条件下没有特效 Mod","No effect Mods match the current filter"));
      return;
    }
    const bool foldCards=visible.size()>4;
    for(size_t idx=0;idx<visible.size();++idx){
      const auto& item=visible[idx];
      const auto& p=*item.pkg;
      ImGui::PushID(p.id.c_str());
      const std::string tag=item.standalone
          ?Localized(u8"独立特效","Standalone VFX")
          :Localized(u8"皮肤内置","Bundled");
      const std::string header=Label(p)+"  ["+tag+"]";
      bool open=true;
      if(foldCards){
        open=ImGui::CollapsingHeader(header.c_str(),idx==0?ImGuiTreeNodeFlags_DefaultOpen:0);
      }else{
        ImGui::SeparatorText(header.c_str());
      }
      if(open){
        std::string targetLine=std::string(Localized(u8"绑定目标：","Target: "))+item.targetSummary;
        TextDisabledWrapped(targetLine.c_str());
        DrawEffectCheckboxes(p);
        if(!p.loadError.empty())
          ImGui::TextWrapped(Localized(u8"保留上次有效配置: %s","Keeping the last valid configuration: %s"),p.loadError.c_str());
      }
      ImGui::PopID();
    }
  }
  void Appearance(const EiemCharacterMods::Group& group) {
    const auto choices=store.Appearance();
    const auto status=store.appearanceStatus.load();
    const std::string* active=nullptr;
    if(choices){auto entry=choices->find(group.id);if(entry!=choices->end())active=&entry->second;}
    std::vector<const EiemDirectory::Package*> baseMods;
    std::vector<const EiemDirectory::Package*> additiveMods;
    for(const auto& member:group.members){
      const auto& p=view->graph->at(member.package);
      if(member.appearance)baseMods.push_back(&p);
      if(group.id.empty()||member.additive||!p.loadError.empty())additiveMods.push_back(&p);
    }
    if(!group.id.empty()&&!baseMods.empty()){
      ImGui::BeginDisabled(status==AppearanceStatus::Pending||!store.requestAppearance);
      if(baseMods.size()<=6){
        auto option=[&](const char* label,const std::string& mod,bool selected,bool automatic){
          ImGui::PushID(automatic?"automatic":mod.c_str());
          if(ImGui::RadioButton(label,selected))Send(Action::Appearance,mod,group.id,automatic?1:0);
          Item(Action::Appearance,mod,automatic?"automatic":group.id);
          ImGui::PopID();
        };
        option(Localized(u8"按 Mod 现有规则组合","Use existing Mod rules"),{},!active,true);
        option(Localized(u8"原版外观","Original appearance"),{},active&&active->empty(),false);
        for(const auto* p:baseMods){
          option(Label(*p).c_str(),p->id,active&&p->id==*active,false);
        }
      }else{
        std::string preview=!active?std::string(Localized(u8"按 Mod 现有规则组合","Use existing Mod rules"))
            :active->empty()?std::string(Localized(u8"原版外观","Original appearance")):*active;
        if(active&&!active->empty()){
          for(const auto* p:baseMods)if(p->id==*active){preview=Label(*p);break;}
        }
        char skinHdr[96];
        std::snprintf(skinHdr,sizeof(skinHdr),Localized(u8"主外观选择（%zu 个可选）","Primary Appearance (%zu options)"),baseMods.size());
        ImGui::TextUnformatted(skinHdr);
        ImGui::SetNextItemWidth(-1);
        const bool opened=ImGui::BeginCombo("##appearance_pick",preview.c_str());
        Item(Action::Appearance,"",group.id);
        if(opened){
          ImGui::SetNextItemWidth(-1);
          ImGui::InputTextWithHint("##skin_filter",Localized(u8"搜索外观 Mod...","Search appearance Mod..."),
                                   appearanceFilter,sizeof(appearanceFilter));
          if(appearanceFilter[0]=='\0'){
            if(ImGui::Selectable(Localized(u8"按 Mod 现有规则组合","Use existing Mod rules"),!active))
              Send(Action::Appearance,{},group.id,1);
            Item(Action::Appearance,{},"automatic");
            if(ImGui::Selectable(Localized(u8"原版外观","Original appearance"),active&&active->empty()))
              Send(Action::Appearance,{},group.id,0);
            Item(Action::Appearance,{},group.id);
            ImGui::Separator();
          }
          for(const auto* p:baseMods){
            const auto lbl=Label(*p);
            if(appearanceFilter[0]!='\0'&&!ContainsInsensitive(lbl,appearanceFilter))continue;
            ImGui::PushID(p->id.c_str());
            const bool selected=active&&p->id==*active;
            if(ImGui::Selectable(lbl.c_str(),selected))Send(Action::Appearance,p->id,group.id,0);
            Item(Action::Appearance,p->id,group.id);
            if(selected)ImGui::SetItemDefaultFocus();
            ImGui::PopID();
          }
          ImGui::EndCombo();
        }
      }
      ImGui::EndDisabled();
      if(status==AppearanceStatus::Pending)TextDisabledWrapped(Localized(u8"正在刷新模型…","Refreshing the model..."));
      if(status==AppearanceStatus::Failed)ImGui::TextWrapped("%s",Localized(
        u8"外观选择、模型刷新或设置保存遇到错误。可重试或查看 EFF 日志。",
        "Could not apply or save the appearance. Try again or check the EFF log."));
    }
    const bool foldAdditive=additiveMods.size()>3;
    if(foldAdditive)ImGui::SeparatorText(Localized(u8"附加件与特效","Add-ons & Effects"));
    for(const auto& member:group.members){
      const auto& p=view->graph->at(member.package);
      const bool showRow=group.id.empty()||member.additive||!p.loadError.empty();
      if(!showRow)continue;
      ImGui::PushID(p.id.c_str());
      bool open=true;
      if(foldAdditive){
        open=ImGui::CollapsingHeader(Label(p).c_str());
      }else if(group.id.empty()||member.additive){
        ImGui::TextWrapped("%s",Label(p).c_str());
      }
      if(open){
        if(member.additive)DrawEffectCheckboxes(p);
        if(!p.loadError.empty())ImGui::TextWrapped(Localized(u8"保留上次有效配置: %s","Keeping the last valid configuration: %s"),p.loadError.c_str());
      }
      ImGui::PopID();
    }
  }
  void ToggleWideCompactLayout() {
    if(!hwnd||authorOnly)return;
    if(IsZoomed(hwnd))ShowWindow(hwnd,SW_RESTORE);
    const bool toWide=(width<940);
    UINT nextW=toWide?980u:640u;
    UINT nextH=toWide?std::max<UINT>(680u,height):640u;
    HMONITOR mon=MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};mi.cbSize=sizeof(mi);
    if(mon&&GetMonitorInfoW(mon,&mi)){
      const UINT workW=UINT(std::max<LONG>(420,mi.rcWork.right-mi.rcWork.left-32));
      const UINT workH=UINT(std::max<LONG>(320,mi.rcWork.bottom-mi.rcWork.top-32));
      nextW=std::min(nextW,workW);
      nextH=std::min(nextH,workH);
    }
    insWidth=nextW;insHeight=nextH;
    SetWindowPos(hwnd,nullptr,0,0,int(nextW),int(nextH),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    saveLayoutAt=GetTickCount64()+300;
  }
  bool ComparisonLocked() const {
    // The perf page can be closed (no fresh snapshot) while a comparison is running.
    return store.forceLod.Frozen()||(perfView&&EiemPanelPerfView::ComparisonActive(perfView->abTest.phase));
  }
  void SubmitGlobalAction(Action act) {
    if((act==Action::TriggerReload||act==Action::TriggerToggleMods)&&ComparisonLocked())return;
    Command cmd{};
    cmd.revision=view?view->revision:0;
    cmd.scope=view?view->scope:0;
    cmd.action=act;
    store.Submit(std::move(cmd));
  }
  void DrawGpuProbe(){
    using namespace EiemPanelWidgets;
    using State=EiemGpuProbe::State;
    auto& probe=store.gpuProbe;
    const auto state=probe.state.load(std::memory_order_acquire);
    ImGui::TextColored(palette.accent,"%s",Localized(u8"GPU 计算自检","GPU compute check"));
    if(state==State::Idle){
      TextDisabledWrapped(Localized(u8"在当前游戏设备上验证计算和异步读回。每次启动仅能运行一次。",
                                    "Test compute and async readback on the game's current device. Once per launch."));
      if(ImGui::Button(Localized(u8"运行一次###gpu_probe","Run once###gpu_probe")))probe.Request();
      Item(Action::BrowseCharacter,"gpu-probe","run");
      return;
    }
    if(state==State::Queued){
      ImGui::TextWrapped("%s",Localized(u8"等待游戏主线程就绪…","Waiting for the game thread…"));
      return;
    }
    const char* label=state==State::Waiting?Localized(u8"等待异步读回","Waiting for readback"):
        state==State::Passed?Localized(u8"通过：输入及两个输出均匹配","Passed: input and both outputs match"):
        state==State::Mismatch?Localized(u8"失败：数据不匹配","Failed: data mismatch"):
        state==State::Unsupported?Localized(u8"当前环境不支持","Unsupported"):
        state==State::Quarantined?Localized(u8"已停止，资源隔离至退出","Stopped; resources retained until exit"):
        Localized(u8"自检失败","Check failed");
    ImGui::TextWrapped("%s  |  %s  (%s)",EiemGpuProbe::Backend(probe.backend.load()),label,probe.detail.load());
  }
  void Settings(){
    using namespace EiemPanelWidgets;
    const bool abActive=ComparisonLocked();
    ImGui::PushStyleColor(ImGuiCol_ChildBg,palette.cardBg);
    ImGui::PushStyleColor(ImGuiCol_Border,palette.borderSubtle);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,9.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{14.f,12.f});
    if(ImGui::BeginChild("##settings_lang_card",{0.f,0.f},ImGuiChildFlags_Borders|ImGuiChildFlags_AutoResizeY)){
      ImGui::TextColored(palette.accent,"%s",Localized(u8"界面语言 / Language","Interface Language"));
      const Language current=CurrentLanguage();
      Language next=current;
      if(ImGui::RadioButton(u8"简体中文",current==Language::Simplified))next=Language::Simplified;
      Item(Action::BrowseCharacter,"settings","zh-CN");
      FlowSameLine(CalcRadioWidth(u8"繁體中文"));
      if(ImGui::RadioButton(u8"繁體中文",current==Language::Traditional))next=Language::Traditional;
      Item(Action::BrowseCharacter,"settings","zh-TW");
      FlowSameLine(CalcRadioWidth("English"));
      if(ImGui::RadioButton("English",current==Language::English))next=Language::English;
      Item(Action::BrowseCharacter,"settings","en");
      if(next!=current){
        SetLanguage(next);
        saveLayoutAt=GetTickCount64();
      }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);

    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_ChildBg,palette.cardBg);
    ImGui::PushStyleColor(ImGuiCol_Border,palette.borderSubtle);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,9.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{14.f,12.f});
    if(ImGui::BeginChild("##settings_theme_card",{0.f,0.f},ImGuiChildFlags_Borders|ImGuiChildFlags_AutoResizeY)){
      ImGui::TextColored(palette.accent,"%s",Localized(u8"视觉主题与透明浮窗","Visual Theme & Mini HUD"));
      const bool isDark=(themeMode==EiemPanelTheme::Mode::Dark);
      if(DrawNavPill(Localized(u8"曜石深灰 (Dark)##thm_dark","Obsidian Dark##thm_dark"),isDark,palette)){
        themeMode=EiemPanelTheme::Mode::Dark;themeDirty=true;saveLayoutAt=GetTickCount64()+300;
      }
      FlowSameLine(CalcButtonWidth(Localized(u8"磨砂浅银 (Light)","Frosted Light")));
      if(DrawNavPill(Localized(u8"磨砂浅银 (Light)##thm_light","Frosted Light##thm_light"),!isDark,palette)){
        themeMode=EiemPanelTheme::Mode::Light;themeDirty=true;saveLayoutAt=GetTickCount64()+300;
      }
      ImGui::Spacing();
      float panelOpacityPct=panelOpacity*100.f;
      ImGui::TextWrapped("%s",Localized(u8"整体界面不透明度 (主面板)","Panel Opacity (Whole UI)"));
      ImGui::SetNextItemWidth(-1);
      if(ImGui::SliderFloat("##panel_opacity",&panelOpacityPct,25.f,100.f,"%.0f%%")){
        panelOpacity=std::clamp(panelOpacityPct/100.f,0.25f,1.0f);
        ApplyPanelOpacity();
        saveLayoutAt=GetTickCount64()+400;
      }
      ImGui::Spacing();
      float opacityPct=themeOpacity*100.f;
      ImGui::TextWrapped("%s",Localized(u8"浮窗不透明度 (Mini HUD)","Mini HUD Glass Opacity"));
      ImGui::SetNextItemWidth(-1);
      if(ImGui::SliderFloat("##hud_opacity",&opacityPct,72.f,100.f,"%.0f%%")){
        themeOpacity=std::clamp(opacityPct/100.f,0.72f,1.0f);
        themeDirty=true;
        saveLayoutAt=GetTickCount64()+400;
      }
      ImGui::Spacing();
      bool nextHud=miniHudEnabled;
      if(CheckboxWrapped("mini_hud_chk",Localized(u8"启用角落轻量性能浮窗 (Mini Perf HUD，鼠标穿透)","Enable corner Mini Perf HUD (click-through overlay)"),&nextHud)){
        miniHudEnabled=nextHud;
        store.miniHudEnabled.store(miniHudEnabled,std::memory_order_relaxed);
        saveLayoutAt=GetTickCount64()+300;
      }
      if(miniHudEnabled){
        const char* corners[]={
          Localized(u8"左上角","Top-Left"),
          Localized(u8"右上角（推荐）","Top-Right (Default)"),
          Localized(u8"左下角","Bottom-Left"),
          Localized(u8"右下角","Bottom-Right"),
        };
        ImGui::SetNextItemWidth(220.f);
        if(ImGui::Combo(Localized(u8"浮窗位置##hud_corner","HUD Corner##hud_corner"),&miniHudCorner,corners,4)){
          saveLayoutAt=GetTickCount64()+300;
        }
      }
      ImGui::Spacing();
      const char* layBtn=(width>=940)?Localized(u8"切换紧凑单栏 (640×640)","Switch to Compact (640x640)")
                                     :Localized(u8"展开宽屏双栏 (980×680)","Expand to 2-Column Wide (980x680)");
      if(DrawAccentButton(layBtn,palette,false))ToggleWideCompactLayout();
      ImGui::BeginDisabled(abActive);
      FlowSameLine(CalcButtonWidth(Localized(u8"F10 热重载 Mod","F10 Reload Mods")));
      if(DrawAccentButton(Localized(u8"F10 热重载 Mod","F10 Reload Mods"),palette,false))
        SubmitGlobalAction(Action::TriggerReload);
      Item(Action::TriggerReload,"settings");
      const bool hiddenNow=store.modsHidden.load(std::memory_order_relaxed);
      const char* togBtn=hiddenNow?Localized(u8"F11 恢复全部 Mod","F11 Restore Mods")
                                  :Localized(u8"F11 隐藏全部 Mod","F11 Hide All Mods");
      FlowSameLine(CalcButtonWidth(togBtn));
      if(DrawNavPill(togBtn,hiddenNow,palette))SubmitGlobalAction(Action::TriggerToggleMods);
      Item(Action::TriggerToggleMods,"settings");
      ImGui::EndDisabled();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);

    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_ChildBg,palette.cardBg);
    ImGui::PushStyleColor(ImGuiCol_Border,palette.borderSubtle);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,9.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{14.f,12.f});
    if(ImGui::BeginChild("##settings_force_lod_card",{0.f,0.f},ImGuiChildFlags_Borders|ImGuiChildFlags_AutoResizeY)){
      ImGui::TextColored(palette.accent,"%s",Localized(u8"远距高模 LOD0 锁定","Engine Force LOD0 Lock"));
      if(abActive)TextDisabledWrapped(Localized(
          u8"A/B 对照期间锁定 LOD0、F10 和 F11。请在性能页取消测试或等待自动恢复。",
          "LOD0, F10 and F11 are locked during A/B tests. Cancel in Performance or wait for automatic restoration."));
      ImGui::BeginDisabled(abActive);
      const auto curLod=store.forceLod.Read();
      auto nextLod=curLod;
      const char* offLbl=Localized(u8"关闭（原生）##lod_off","Off (Native)##lod_off");
      const char* charLbl=Localized(u8"仅角色 / NPC（推荐）##lod_char","Characters & NPCs##lod_char");
      const char* allLbl=Localized(u8"全场景（高负载）##lod_all","All Scene (Heavy)##lod_all");
      if(DrawNavPill(offLbl,curLod.mode==EiemForceLod::Mode::Off,palette))
        nextLod.mode=EiemForceLod::Mode::Off;
      Item(Action::BrowseCharacter,"settings","force-lod-off");
      FlowSameLine(CalcButtonWidth(Localized(u8"仅角色 / NPC（推荐）","Characters & NPCs")));
      if(DrawNavPill(charLbl,curLod.mode==EiemForceLod::Mode::Character,palette))
        nextLod.mode=EiemForceLod::Mode::Character;
      Item(Action::BrowseCharacter,"settings","force-lod-char");
      FlowSameLine(CalcButtonWidth(Localized(u8"全场景（高负载）","All Scene (Heavy)")));
      if(DrawNavPill(allLbl,curLod.mode==EiemForceLod::Mode::All,palette))
        nextLod.mode=EiemForceLod::Mode::All;
      Item(Action::BrowseCharacter,"settings","force-lod-all");

      ImGui::Spacing();
      bool nextClothFace=curLod.keepFarClothFace;
      if(CheckboxWrapped("force_lod_cloth_chk",Localized(
          u8"开启 LOD0 时保持远处角色布料物理与面部表情更新",
          "Keep distant character cloth physics & facial updates active while LOD0 lock is enabled"),
          &nextClothFace)){
        nextLod.keepFarClothFace=nextClothFace;
      }
      Item(Action::BrowseCharacter,"settings","force-lod-cloth");
      ImGui::EndDisabled();

      const bool modeChanged=nextLod.mode!=curLod.mode;
      const bool clothFaceChanged=nextLod.keepFarClothFace!=curLod.keepFarClothFace;
      if((modeChanged||clothFaceChanged)&&store.forceLod.WriteOverrides(nextLod,modeChanged,clothFaceChanged)){
        if(modeChanged){
          savedForceLodMode=int(nextLod.mode);hasSavedForceLodMode=true;
        }
        if(clothFaceChanged){
          savedForceLodClothFace=nextLod.keepFarClothFace;hasSavedForceLodClothFace=true;
        }
        saveLayoutAt=GetTickCount64()+300;
      }

      const auto status=store.forceLod.View();
      if(status&&status->skippedExternal){
        TextDisabledWrapped(Localized(
            u8"检测到独立 EFMI-ForceLOD0.dll，已跳过内置 LOD0 钩子以避免冲突。",
            "Standalone EFMI-ForceLOD0.dll detected; built-in LOD0 hooks skipped to avoid conflicts."));
      }else if(status&&!status->ready){
        TextDisabledWrapped(Localized(
            u8"当前游戏版本未匹配到 LOD0 引擎接口，已保持原生 LOD。",
            "LOD0 engine entry points unavailable on this game build; native LOD preserved."));
      }else if(store.modsHidden.load(std::memory_order_relaxed)){
        TextDisabledWrapped(Localized(
            u8"F11 已隐藏 Mod，当前使用游戏原生 LOD。恢复 Mod 后应用上方设置。",
            "F11: Mods hidden, native LOD active. Restoring Mods applies the settings above."));
      }else{
        TextDisabledWrapped(Localized(
            u8"角色模式优先保留远处角色和 NPC 的细节；全场景还会提高环境细节，可能增加 GPU 负载。仅启用当前版本支持的功能。",
            "Character favors distant actor detail. All also increases world detail and GPU load. Only supported features are applied."));
      }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);

    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_ChildBg,palette.cardBg);
    ImGui::PushStyleColor(ImGuiCol_Border,palette.borderSubtle);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,9.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{14.f,12.f});
    if(ImGui::BeginChild("##settings_font_card",{0.f,0.f},ImGuiChildFlags_Borders|ImGuiChildFlags_AutoResizeY)){
      ImGui::TextColored(palette.accent,"%s",Localized(u8"界面字体大小","Interface Font Size"));
      struct FontPreset { const char* zh; const char* en; float px; };
      const FontPreset presets[]={
        {u8"小 (14)","Small (14)",14.f},
        {u8"标准 (17)","Default (17)",17.f},
        {u8"大 (20)","Large (20)",20.f},
        {u8"特大 (24)","XL (24)",24.f},
      };
      float nextFont=fontSize;
      for(size_t i=0;i<std::size(presets);++i){
        const char* lbl=Localized(presets[i].zh,presets[i].en);
        if(i>0)FlowSameLine(CalcButtonWidth(lbl));
        const bool active=std::fabs(fontSize-presets[i].px)<0.3f;
        if(DrawNavPill(lbl,active,palette))nextFont=presets[i].px;
      }
      const char* minusLbl=" - ";
      const char* plusLbl=" + ";
      const char* resetFontLbl=Localized(u8"恢复默认","Reset");
      if(ImGui::Button(minusLbl))nextFont=std::max(12.f,nextFont-1.f);
      ImGui::SameLine();
      const float trailingW=CalcButtonWidth(plusLbl)+CalcButtonWidth(resetFontLbl)+2.f*ImGui::GetStyle().ItemSpacing.x;
      const float sliderW=std::max(110.f,ImGui::GetContentRegionAvail().x-trailingW);
      ImGui::SetNextItemWidth(sliderW);
      ImGui::SliderFloat("##font_size",&nextFont,12.f,28.f,"%.1f px");
      FlowSameLine(CalcButtonWidth(plusLbl));
      if(ImGui::Button(plusLbl))nextFont=std::min(28.f,nextFont+1.f);
      FlowSameLine(CalcButtonWidth(resetFontLbl));
      if(ImGui::Button(resetFontLbl))nextFont=17.f;
      nextFont=std::clamp(std::round(nextFont*2.f)*0.5f,12.f,28.f);
      if(std::fabs(nextFont-fontSize)>0.01f){
        fontSize=nextFont;
        saveLayoutAt=GetTickCount64()+500;
      }
      TextDisabledWrapped(Localized(
          u8"预览：终末地 EFF 面板排版与字体缩放 123.45 / Preview AaBbCc",
          "Preview: Endfield EFF layout & font scaling 123.45 / 预览文字"));
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);

    ImGui::Spacing();
    ImGui::Separator();
    DrawGpuProbe();
    ImGui::Spacing();
    if(!store.logDirectory.empty())
      ImGui::TextLinkOpenURL(Localized(u8"打开日志目录","Open log folder"),store.logDirectory.c_str());
    ImGui::SameLine();
    ImGui::TextLinkOpenURL(Localized(u8"报告问题 / GitHub Issues","Report an issue"),
      "https://github.com/ssice-a/EFF/issues/new?template=runtime-bug.yml");
  }
  // The studio pages were coloured for a dark panel. On the light theme text is darkened and fills are
  // turned pastel so both stay readable.
  ImVec4 StudioText(const ImVec4& c) const {
    return themeMode==EiemPanelTheme::Mode::Light?ImVec4(c.x*0.48f,c.y*0.48f,c.z*0.48f,c.w):c;
  }
  ImVec4 StudioFill(const ImVec4& c) const {
    return themeMode==EiemPanelTheme::Mode::Light?ImVec4(c.x*0.42f+0.58f,c.y*0.42f+0.58f,c.z*0.42f+0.58f,c.w):c;
  }
  // The UI loop sleeps while nothing changes. The studio pages also depend on results that arrive without a
  // window message (scans, auto-align status) and on their delayed saves, so they ask for a frame themselves.
  // Studio target lists follow the Mods page: in-scene characters first with a star, and the same
  // "in-scene only" switch (onlyLiveCharacters), so toggling it on one page changes every page.
  bool SortStudioTargets(std::vector<std::string>& list,std::set<std::string>& seen) const {
    if(view)for(const auto& id:view->liveCharacters)
      if(id!="minghe"&&EiemGlobalMaterials::KnownCharacterZhName(id)&&seen.insert(id).second)list.push_back(id);
    const auto split=std::stable_partition(list.begin(),list.end(),
      [&](const std::string& id){return IsCharacterLive(id);});
    return split!=list.begin();
  }
  bool StudioTargetListed(const std::string& id,const std::string& selected,bool hasLive) const {
    return !onlyLiveCharacters||!hasLive||id==selected||IsCharacterLive(id);
  }
  std::string StudioTargetText(const std::string& id,const std::string& label) const {
    return IsCharacterLive(id)?std::string(u8"★ ")+label:label;
  }
  void DrawStudioLiveToggle(bool hasLive){
    const char* label=Localized(u8"★ 仅看在场角色","★ In-Scene Only");
    FlowSameLine(CalcCheckboxWidth(label));
    ImGui::BeginDisabled(!hasLive);
    CheckboxWrapped("studio_only_live",label,&onlyLiveCharacters);
    ImGui::EndDisabled();
  }
  bool StudioWantsFrame(ULONGLONG now,ULONGLONG lastFrame) const {
    for(const ULONGLONG at:{saveMatAt,saveBodyAt,saveFaceAt,saveAttachAt,savePhysicsAt})
      if(at&&now>=at)return true;
    if(!shown||!store.open)return false;
    const bool live=globalScanNoticeUntil!=0||(studioPage!=StudioPage::Mods&&!showSettings&&!showPerf&&!showGameUi);
    return live&&now-lastFrame>=400;
  }
  void DrawStudioNav() {
    using EiemPanelWidgets::DrawNavPill;
    bool first=true;
    auto navBtn=[&](const char* label,StudioPage target){
      if(!first)FlowSameLine(CalcButtonWidth(label));
      first=false;
      const bool covered=showSettings||showPerf||showGameUi;
      const bool activePage=!covered&&studioPage==target;
      if(!DrawNavPill(label,activePage,palette))return;
      studioPage=(activePage&&target!=StudioPage::Mods)?StudioPage::Mods:target;
      showSettings=showPerf=showGameUi=false;
      if(studioPage==StudioPage::Materials||studioPage==StudioPage::Tattoo)store.globalMaterials.RequestScan();
      else if(studioPage==StudioPage::Body||studioPage==StudioPage::Physics)store.bodySculpt.RequestScan();
      else if(studioPage==StudioPage::Face)store.faceStudio.RequestScan();
      else if(studioPage==StudioPage::Attach)store.globalAttachments.RequestScan();
      saveLayoutAt=GetTickCount64()+500;
    };
    navBtn(Localized(u8"Mod###nav-mods","Mods###nav-mods"),StudioPage::Mods);
    navBtn(Localized(u8"材质###nav-mat","Mat###nav-mat"),StudioPage::Materials);
    navBtn(Localized(u8"淫纹###nav-tattoo","Tattoo###nav-tattoo"),StudioPage::Tattoo);
    navBtn(Localized(u8"身材###nav-body","Body###nav-body"),StudioPage::Body);
    navBtn(Localized(u8"表情###nav-face","Face###nav-face"),StudioPage::Face);
    navBtn(Localized(u8"挂饰###nav-att","Attach###nav-att"),StudioPage::Attach);
    navBtn(Localized(u8"物理###nav-phys","Phys###nav-phys"),StudioPage::Physics);
    const char* scanLbl=Localized(u8"扫描角色###scan-all-chars","Scan Chars###scan-all-chars");
    FlowSameLine(CalcButtonWidth(scanLbl));
    if(EiemPanelWidgets::DrawAccentButton(scanLbl,palette,false)){
      store.globalMaterials.RequestScan();
      store.bodySculpt.RequestScan();
      store.faceStudio.RequestScan();
      store.globalAttachments.RequestScan();
      globalScanNotice=Localized(u8"已全场景扫描角色（同步刷新 材质 / 身材 / 表情 / 挂饰）",
                                 "Global scene character scan triggered (Materials / Body / Face / Attach)");
      globalScanNoticeUntil=GetTickCount64()+3000;
    }
    if(globalScanNoticeUntil&&GetTickCount64()>=globalScanNoticeUntil)globalScanNoticeUntil=0;
    if(!globalScanNotice.empty()&&globalScanNoticeUntil){
      auto bcat=store.bodySculpt.ReadCatalog();
      if(bcat&&!bcat->detectedCharacters.empty()){
        ImGui::TextColored(palette.good,Localized(u8"%s · 已发现 %zu 名角色","%s · Found %zu chars"),
                           globalScanNotice.c_str(),bcat->detectedCharacters.size());
      }else{
        ImGui::TextColored(palette.good,"%s",globalScanNotice.c_str());
      }
    }
    ImGui::Separator();
  }
  void CommitGlobalMaterials(bool immediateSave=false){
    store.globalMaterials.WriteConfig(matCfg);
    if(immediateSave){
      store.globalMaterials.SaveNow();
      saveMatAt=0;
    }else{
      saveMatAt=GetTickCount64()+500;
    }
  }
  void GlobalMaterialsView(){
    static uint64_t lastAlignSyncSeq=0;
    const auto alignSnap=store.globalMaterials.ReadAutoAlignStatus();
    if(!matCfgLoaded||alignSnap.first!=lastAlignSyncSeq){
      matCfg=store.globalMaterials.ReadConfig();
      matCfgLoaded=true;
      lastAlignSyncSeq=alignSnap.first;
    }
    auto catalog=store.globalMaterials.ReadCatalog();
    if(!catalog)store.globalMaterials.RequestScan();
    // Auto-pick first live character on first scan so editing is per-character by default!
    if(!matTargetAutoPicked&&catalog&&!catalog->detectedCharacters.empty()){
      selectedMatTarget=catalog->detectedCharacters.front();
      matTargetAutoPicked=true;
    }
    // Build combined character list: live detected characters (order preserved) + any saved per-char profiles
    std::vector<std::string> charList;
    std::set<std::string> charSeen;
    if(catalog)for(const auto& cid:catalog->detectedCharacters)if(!cid.empty()&&charSeen.insert(cid).second)charList.push_back(cid);
    for(const auto& [cid,prof]:matCfg.perChar)if(!cid.empty()&&charSeen.insert(cid).second)charList.push_back(cid);
    if(!selectedMatTarget.empty()&&charSeen.insert(selectedMatTarget).second)charList.push_back(selectedMatTarget);
    const bool hasLiveTargets=SortStudioTargets(charList,charSeen);

    bool topChanged=false,profChanged=false;
    int firstEnableAlignSlot=-1;
    if(ImGui::Checkbox(Localized(u8"启用材质覆写","Enable Material Overrides"),&matCfg.masterEnabled))topChanged=true;
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"扫描角色材质","Scan Live Shaders"))){
      store.globalMaterials.RequestScan();
      matNotice=Localized(u8"已触发材质扫描…","Shader scan requested...");
      matNoticeUntil=GetTickCount64()+2000;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"复制 INI 规则","Copy INI Rules"))){
      auto ini=EiemGlobalMaterials::ExportIniRules(matCfg,catalog.get());
      ImGui::SetClipboardText(ini.c_str());
      matNotice=Localized(u8"已复制 mod.ini 规则到剪贴板","Copied mod.ini rules to clipboard");
      matNoticeUntil=GetTickCount64()+2500;
    }
    // Target selector row: Per-character independent by default + Apply to Global button!
    auto targetLabel=[&](const std::string& id)->std::string {
      if(id.empty()){
        std::string s=Localized(u8"全局默认 (所有角色)","Global Default (All Characters)");
        if(matCfg.global.HasAnyActive())s+=" [*]";
        return s;
      }
      std::string s=std::string(Localized(u8"角色: ","Character: "))+EiemGlobalMaterials::FormatCharacterLabel(id,!english);
      auto it=matCfg.perChar.find(id);
      if(it!=matCfg.perChar.end()&&it->second.HasAnyActive())s+=" [*]";
      return s;
    };
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Localized(u8"编辑目标","Target"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(265);
    if(ImGui::BeginCombo("##mat-target",StudioTargetText(selectedMatTarget,targetLabel(selectedMatTarget)).c_str())){
      for(const auto& cid:charList){
        if(!StudioTargetListed(cid,selectedMatTarget,hasLiveTargets))continue;
        if(ImGui::Selectable(StudioTargetText(cid,targetLabel(cid)).c_str(),selectedMatTarget==cid)){
          selectedMatTarget=cid;
          matTargetAutoPicked=true;
        }
      }
      if(!charList.empty())ImGui::Separator();
      if(ImGui::Selectable(targetLabel("").c_str(),selectedMatTarget.empty())){
        selectedMatTarget.clear();
        matTargetAutoPicked=true;
      }
      ImGui::EndCombo();
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"套用至全局","Apply to Global"))){
      if(!selectedMatTarget.empty()){
        auto it=matCfg.perChar.find(selectedMatTarget);
        matCfg.global=(it!=matCfg.perChar.end())?it->second:EiemGlobalMaterials::Profile{};
        matCfg.perChar.clear();
        selectedMatTarget.clear();
      }else{
        matCfg.perChar.clear();
      }
      topChanged=true;
      matNotice=Localized(u8"已套用至全局（全角色立即生效）","Applied to Global (all characters updated)");
      matNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"重置当前","Reset Current"))){
      if(selectedMatTarget.empty()){
        matCfg.global=EiemGlobalMaterials::Profile{};
      }else{
        matCfg.perChar.erase(selectedMatTarget);
      }
      topChanged=true;
      matNotice=Localized(u8"已重置当前目标并恢复原生材质","Current target reset to native");
      matNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"全部重置","Reset All"))){
      matCfg=EiemGlobalMaterials::Config{};
      topChanged=true;
      matNotice=Localized(u8"已重置全部角色与全局材质","Reset all characters and global");
      matNoticeUntil=GetTickCount64()+2500;
    }
    DrawStudioLiveToggle(hasLiveTargets);

    if(catalog){
      ImGui::TextDisabled(Localized(u8"已发现 %zu 个角色 · %zu 个着色器 · %zu 个渲染器 · 反射=%s",
        "Detected %zu chars · %zu shaders · %zu renderers · reflection=%s"),
        catalog->detectedCharacters.size(),catalog->shaders.size(),catalog->totalRenderers,
        catalog->reflectionAvailable?Localized(u8"可用","OK"):Localized(u8"受限","limited"));
    }else{
      ImGui::TextDisabled("%s",Localized(u8"正在等待游戏主线程扫描角色材质…","Waiting for game thread to scan live shaders..."));
    }
    if(!matNotice.empty()&&GetTickCount64()<matNoticeUntil){
      ImGui::TextColored(StudioText({0.45f,0.92f,0.62f,1.f}),"%s",matNotice.c_str());
    }
    ImGui::Separator();
    // Working copy of active profile; written back only when changed so unselected characters stay clean!
    EiemGlobalMaterials::Profile workProf;
    if(selectedMatTarget.empty()){
      workProf=matCfg.global;
    }else{
      auto it=matCfg.perChar.find(selectedMatTarget);
      if(it!=matCfg.perChar.end())workProf=it->second;
    }
    bool& changed=profChanged;
    if(ImGui::BeginTabBar("##global-mat-tabs")){
      // Tab 1: Skin & Outline (expanded directly without CollapsingHeader)
      if(ImGui::BeginTabItem(Localized(u8"皮肤###mat-skin","Skin###mat-skin"))){
        auto& q=workProf.quick;
        ImGui::TextDisabled("%s",Localized(u8"皮肤：肤色 / 晒黑 / 白皙 / 泛红 / 油亮","Skin: Tone / Tan / Pale / Blush / Gloss"));
        if(ImGui::Button(Localized(u8"原版","Default"))){
          q.skinEnabled=false;q.skinShadowEnabled=false;q.skinGlossEnabled=false;
          q.skinTint={1.f,1.f,1.f};q.skinHue=0.f;q.skinSat=1.f;q.skinVal=1.f;
          q.skinShadowTint={1.f,1.f,1.f};q.skinRoughMul=1.f;q.skinSpecMul=1.f;
          changed=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"冷白皙","Fair"))){
          q.skinEnabled=true;q.skinTint={1.08f,1.06f,1.10f};q.skinHue=0.f;q.skinSat=0.82f;q.skinVal=1.10f;changed=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"小麦晒黑","Tan"))){
          q.skinEnabled=true;q.skinTint={0.86f,0.68f,0.54f};q.skinHue=-0.01f;q.skinSat=1.22f;q.skinVal=0.84f;changed=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"古铜黑皮","Bronze"))){
          q.skinEnabled=true;q.skinTint={0.66f,0.47f,0.35f};q.skinHue=-0.015f;q.skinSat=1.28f;q.skinVal=0.72f;changed=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"微醺泛红","Blush"))){
          q.skinEnabled=true;q.skinTint={1.06f,0.90f,0.90f};q.skinSat=1.18f;q.skinVal=1.0f;
          q.skinShadowEnabled=true;q.skinShadowTint={1.15f,0.78f,0.80f};changed=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"油亮高光","Oil Gloss"))){
          q.skinGlossEnabled=true;q.skinRoughMul=3.20f;q.skinSpecMul=2.20f;changed=true;
        }
        if(ImGui::Checkbox(Localized(u8"启用肤色调整","Enable Skin Tone"),&q.skinEnabled))changed=true;
        if(q.skinEnabled){
          if(ImGui::ColorEdit3(Localized(u8"肤色染色 (乘)","Skin Tint (Mul)"),q.skinTint.data()))changed=true;
          float hueDeg=q.skinHue*360.f;
          if(ImGui::SliderFloat(Localized(u8"肤色色相 (°)","Skin Hue (°)"),&hueDeg,-60.f,60.f,"%.1f")){q.skinHue=hueDeg/360.f;changed=true;}
          if(ImGui::SliderFloat(Localized(u8"肤色饱和度","Skin Saturation"),&q.skinSat,0.f,2.f,"%.2f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"肤色明度","Skin Brightness"),&q.skinVal,0.2f,1.8f,"%.2f"))changed=true;
        }
        if(ImGui::Checkbox(Localized(u8"启用阴影偏色","Enable Shadow Tint"),&q.skinShadowEnabled))changed=true;
        if(q.skinShadowEnabled){
          if(ImGui::ColorEdit3(Localized(u8"阴影染色 (乘)","Shadow Tint (Mul)"),q.skinShadowTint.data()))changed=true;
        }
        if(ImGui::Checkbox(Localized(u8"启用高光/油亮调整","Enable Smoothness / Specular"),&q.skinGlossEnabled))changed=true;
        if(q.skinGlossEnabled){
          if(ImGui::SliderFloat(Localized(u8"光滑/油亮倍率 (_Smoothness)","Smoothness Mul (_Smoothness)"),&q.skinRoughMul,0.f,4.f,"%.2f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"高光强度倍率 (_Specular)","Specular Mul (_Specular)"),&q.skinSpecMul,0.f,4.f,"%.2f"))changed=true;
        }
        ImGui::Separator();
        ImGui::TextDisabled("%s",Localized(u8"描边：黑边开关 / 粗细 / 颜色","Outline: Toggle / Width / Color"));
        if(ImGui::Checkbox(Localized(u8"启用描边覆写","Enable Outline Override"),&q.outlineEnabled))changed=true;
        if(q.outlineEnabled){
          if(ImGui::Checkbox(Localized(u8"一键去除二次元黑边","Disable Outlines"),&q.outlineDisable))changed=true;
          if(!q.outlineDisable){
            if(ImGui::SliderFloat(Localized(u8"描边粗细倍率","Outline Width Mul"),&q.outlineWidthMul,0.f,3.f,"%.2f"))changed=true;
          }
          if(ImGui::Checkbox(Localized(u8"自定义描边颜色","Override Outline Color"),&q.outlineColorEnabled))changed=true;
          if(q.outlineColorEnabled){
            if(ImGui::ColorEdit3(Localized(u8"描边颜色","Outline Color"),q.outlineColor.data()))changed=true;
          }
        }
        ImGui::Separator();
        ImGui::TextDisabled("%s",Localized(u8"身体即时叠图：牛奶 / 涂鸦 / 自订 独立启用与参数","Body Live Overlay: Independent Milk / Graffiti / Custom"));
        ImGui::TextColored(StudioText({0.55f,0.92f,0.85f,1.f}),"%s",Localized(u8"支持一键 3D 网格自动对准小腹，亦可手动微调（仅支持纯 EFF Mod）","Supports 3D Mesh Auto-Align Belly + manual tuning (Pure EFF Mod only)"));
        auto drawBodyLayerControls=[&](const char* idTag,EiemGlobalMaterials::QuickStudio::BodyOverlayLayer& ly,int alignSlot){
          ImGui::PushID(idTag);
          ImGui::PushStyleColor(ImGuiCol_Button,StudioFill({0.16f,0.52f,0.68f,1.f}));
          const char* btnLabel=(alignSlot==2)
              ?Localized(u8"一键 3D 网格自动贴合全身涂鸦","Auto-Align Body Graffiti (3D Bake)")
              :((alignSlot==1)
                ?Localized(u8"一键 3D 网格自动贴合全身牛奶","Auto-Align Body Milk (3D Bake)")
                :((alignSlot==3)
                  ?Localized(u8"一键 3D 网格自动贴合全身自订","Auto-Align Body Custom (3D Bake)")
                  :Localized(u8"一键自动对准小腹 (3D 网格)","Auto-Align Belly (3D Mesh)")));
          if(ImGui::Button(btnLabel)){
            store.globalMaterials.RequestAutoAlignBelly(selectedMatTarget,alignSlot);
          }
          ImGui::PopStyleColor();
          {
            auto [aseq,amsg]=store.globalMaterials.ReadAutoAlignStatus();
            if(aseq>0&&!amsg.empty()&&store.globalMaterials.ReadAutoAlignStatusSlot()==alignSlot){
              ImGui::SameLine();
              ImGui::TextColored(StudioText({0.55f,0.95f,0.75f,1.f}),"%s",amsg.c_str());
            }else if(!ly.bakedTex.empty()){
              ImGui::SameLine();
              ImGui::TextColored(StudioText({0.45f,0.92f,0.72f,1.f}),"%s",Localized(u8"(3D 已烘焙)","(3D Baked)"));
            }
          }
          if(ImGui::SliderFloat(Localized(u8"叠图浓淡","Opacity"),&ly.alpha,0.05f,1.5f,"%.2f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"叠图缩放","Scale"),&ly.scale,0.05f,2.0f,"%.2f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"水平偏移 (OX)","Offset X"),&ly.offsetX,-0.50f,0.50f,"%.3f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"垂直偏移 (OY)","Offset Y"),&ly.offsetY,-0.50f,0.50f,"%.3f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"旋转角度 (°)","Rotate (°)"),&ly.rotate,-180.f,180.f,"%.1f"))changed=true;
          if(ImGui::Checkbox(Localized(u8"平铺重复","Tile Repeat"),&ly.tile))changed=true;
          ImGui::SameLine();
          if(ImGui::Checkbox(Localized(u8"上下翻转","Flip Y"),&ly.flipY))changed=true;
          ImGui::SameLine();
          if(ImGui::SmallButton(Localized(u8"重置参数","Reset"))){
            ly.alpha=1.0f;ly.scale=1.0f;ly.offsetX=0.f;ly.offsetY=0.f;
            ly.rotate=0.f;ly.flipY=false;ly.tile=false;ly.autoAligned=false;
            ly.bakedTex.clear();
            if(alignSlot==1)q.bodyMilkDensity=1;
            if(alignSlot==2)q.bodyGraffitiStyle=0;
            changed=true;
          }
          ImGui::PopID();
        };
        if(ImGui::Checkbox(Localized(u8"启用身体牛奶叠图###body-milk-en","Enable Body Milk Overlay###body-milk-en"),&q.bodyMilk.enabled)){changed=true;if(q.bodyMilk.enabled&&!q.bodyMilk.autoAligned&&std::fabs(q.bodyMilk.offsetX)<1e-4f&&std::fabs(q.bodyMilk.offsetY)<1e-4f)firstEnableAlignSlot=1;}
        if(q.bodyMilk.enabled){
          ImGui::Indent(12.f);
          ImGui::TextUnformatted(Localized(u8"牛奶浓度：","Milk Density:"));
          const char* denLabels[3]={
            Localized(u8"轻度 (20%)###bm-den0","Light (20%)###bm-den0"),
            Localized(u8"中度 (50%)###bm-den1","Medium (50%)###bm-den1"),
            Localized(u8"重度 (80%)###bm-den2","Heavy (80%)###bm-den2")
          };
          for(int d=0;d<3;++d){
            ImGui::SameLine();
            const bool active=(q.bodyMilkDensity==d);
            if(active)ImGui::PushStyleColor(ImGuiCol_Button,StudioFill({0.24f,0.62f,0.48f,1.f}));
            if(ImGui::SmallButton(denLabels[d])&&q.bodyMilkDensity!=d){
              q.bodyMilkDensity=d;
              changed=true;
              if(q.bodyMilk.autoAligned||!q.bodyMilk.bakedTex.empty()){
                q.bodyMilk.bakedTex.clear();
                firstEnableAlignSlot=1;
              }
            }
            if(active)ImGui::PopStyleColor();
          }
          drawBodyLayerControls("body-milk",q.bodyMilk,1);
          ImGui::Unindent(12.f);
        }
        if(ImGui::Checkbox(Localized(u8"启用身体涂鸦叠图###body-graf-en","Enable Body Graffiti Overlay###body-graf-en"),&q.bodyGraffiti.enabled)){changed=true;if(q.bodyGraffiti.enabled&&!q.bodyGraffiti.autoAligned&&std::fabs(q.bodyGraffiti.offsetX)<1e-4f&&std::fabs(q.bodyGraffiti.offsetY)<1e-4f)firstEnableAlignSlot=2;}
        if(q.bodyGraffiti.enabled){
          ImGui::Indent(12.f);
          ImGui::TextUnformatted(Localized(u8"涂鸦款式：","Graffiti Style:"));
          const char* grafLabels[3]={
            Localized(u8"简易###bg-sty0","Simple###bg-sty0"),
            Localized(u8"预设###bg-sty1","Preset###bg-sty1"),
            Localized(u8"QOS###bg-sty2","QOS###bg-sty2")
          };
          for(int s=0;s<3;++s){
            ImGui::SameLine();
            const bool active=(q.bodyGraffitiStyle==s);
            if(active)ImGui::PushStyleColor(ImGuiCol_Button,StudioFill({0.24f,0.62f,0.48f,1.f}));
            if(ImGui::SmallButton(grafLabels[s])&&q.bodyGraffitiStyle!=s){
              q.bodyGraffitiStyle=s;
              changed=true;
              if(q.bodyGraffiti.autoAligned||!q.bodyGraffiti.bakedTex.empty()){
                q.bodyGraffiti.bakedTex.clear();
                firstEnableAlignSlot=2;
              }
            }
            if(active)ImGui::PopStyleColor();
          }
          drawBodyLayerControls("body-graf",q.bodyGraffiti,2);
          ImGui::Unindent(12.f);
        }
        if(ImGui::Checkbox(Localized(u8"启用身体自订叠图###body-cust-en","Enable Body Custom Overlay###body-cust-en"),&q.bodyCustom.enabled)){changed=true;if(q.bodyCustom.enabled&&!q.bodyCustom.autoAligned&&std::fabs(q.bodyCustom.offsetX)<1e-4f&&std::fabs(q.bodyCustom.offsetY)<1e-4f)firstEnableAlignSlot=3;}
        if(q.bodyCustom.enabled){
          ImGui::Indent(12.f);
          char btexBuf[512]{};
          std::strncpy(btexBuf,q.bodyCustomTex.c_str(),sizeof(btexBuf)-1);
          ImGui::SetNextItemWidth(-120.f);
          if(ImGui::InputTextWithHint("##body-cust-tex",Localized(u8"选择本地透明 .png 或 .dds 贴图","Select local transparent .png or .dds"),btexBuf,sizeof(btexBuf))){
            q.bodyCustomTex=btexBuf;q.bodyCustom.bakedTex.clear();q.bodyCustom.autoAligned=false;changed=true;
          }
          ImGui::SameLine();
          if(ImGui::Button(Localized(u8"浏览...###body-cust-browse","Browse...###body-cust-browse"))){
            wchar_t fileBuf[MAX_PATH]{};
            OPENFILENAMEW ofn{};
            ofn.lStructSize=sizeof(ofn);
            ofn.hwndOwner=hwnd;
            ofn.lpstrFilter=L"Overlay Textures (*.png;*.dds)\0*.png;*.dds\0All Files (*.*)\0*.*\0";
            ofn.lpstrFile=fileBuf;
            ofn.nMaxFile=MAX_PATH;
            ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
            if(GetOpenFileNameW(&ofn)){
              int ulen=WideCharToMultiByte(CP_UTF8,0,fileBuf,-1,nullptr,0,nullptr,nullptr);
              if(ulen>1){
                std::string u8(size_t(ulen-1),'\0');
                WideCharToMultiByte(CP_UTF8,0,fileBuf,-1,u8.data(),ulen,nullptr,nullptr);
                q.bodyCustomTex=std::move(u8);q.bodyCustom.bakedTex.clear();q.bodyCustom.autoAligned=false;changed=true;
              }
            }
          }
          ImGui::SameLine();
          if(ImGui::SmallButton(Localized(u8"清空###body-cust-clr","Clear###body-cust-clr"))){
            q.bodyCustomTex.clear();q.bodyCustom.bakedTex.clear();q.bodyCustom.autoAligned=false;changed=true;
          }
          drawBodyLayerControls("body-cust",q.bodyCustom,3);
          ImGui::Unindent(12.f);
        }

        ImGui::EndTabItem();
      }
      // Tab 2: Hair Dye & Hair Live Overlay (expanded directly without CollapsingHeader)
      if(ImGui::BeginTabItem(Localized(u8"头发###mat-hair","Hair###mat-hair"))){
        auto& q=workProf.quick;
        ImGui::TextDisabled("%s",Localized(u8"染发：发色色相 / 饱和度 / 明度 / 染色","Hair Dye: Hue / Saturation / Brightness / Tint"));
        if(ImGui::Checkbox(Localized(u8"启用染发","Enable Hair Dye"),&q.hairEnabled))changed=true;
        if(q.hairEnabled){
          float hueDeg=q.hairHue*360.f;
          if(ImGui::SliderFloat(Localized(u8"发色色相偏移 (°)","Hair Hue Shift (°)"),&hueDeg,-180.f,180.f,"%.1f")){q.hairHue=hueDeg/360.f;changed=true;}
          if(ImGui::SliderFloat(Localized(u8"发色饱和度","Hair Saturation"),&q.hairSat,0.f,2.5f,"%.2f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"发色明度","Hair Brightness"),&q.hairVal,0.1f,2.5f,"%.2f"))changed=true;
          if(ImGui::ColorEdit3(Localized(u8"发色染色 (乘)","Hair Tint (Mul)"),q.hairTint.data()))changed=true;
          if(ImGui::Button(Localized(u8"重置发色","Reset Hair"))){
            q.hairHue=0.f;q.hairSat=1.f;q.hairVal=1.f;q.hairTint={1.f,1.f,1.f};changed=true;
          }
        }
        ImGui::Separator();
        ImGui::TextDisabled("%s",Localized(u8"头发即时叠图 (内置牛奶 + 自订 .png / .dds)","Hair Live Overlay (Built-in Milk + Custom .png/.dds)"));
        if(ImGui::Checkbox(Localized(u8"启用头发即时叠图","Enable Hair Overlay"),&q.hairOverlayEnabled)){
          if(q.hairOverlayEnabled&&!q.hairOverlayMilk&&q.hairOverlayTex.empty())q.hairOverlayMilk=true;
          changed=true;
        }
        if(q.hairOverlayEnabled){
          const bool wasHairMilk=q.hairOverlayMilk;
          if(wasHairMilk){
            ImGui::PushStyleColor(ImGuiCol_Button,StudioFill({0.18f,0.52f,0.88f,1.f}));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,StudioFill({0.24f,0.60f,0.96f,1.f}));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,StudioFill({0.14f,0.44f,0.78f,1.f}));
          }
          if(ImGui::Button(wasHairMilk?Localized(u8"[开] 牛奶###hair-milk","[ON] Milk###hair-milk"):Localized(u8"牛奶###hair-milk","Milk###hair-milk"))){
            q.hairOverlayMilk=!q.hairOverlayMilk;
            changed=true;
          }
          if(wasHairMilk)ImGui::PopStyleColor(3);
          if(ImGui::SliderFloat(Localized(u8"叠图浓淡###hair-ov-alpha","Opacity###hair-ov-alpha"),&q.hairOverlayAlpha,0.05f,1.5f,"%.2f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"叠图缩放###hair-ov-scale","Scale###hair-ov-scale"),&q.hairOverlayScale,0.20f,2.0f,"%.2f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"水平偏移 (OX)###hair-ov-ox","Offset X###hair-ov-ox"),&q.hairOverlayOffsetX,-0.50f,0.50f,"%.3f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"垂直偏移 (OY)###hair-ov-oy","Offset Y###hair-ov-oy"),&q.hairOverlayOffsetY,-0.50f,0.50f,"%.3f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"旋转角度 (°)###hair-ov-rot","Rotate (°)###hair-ov-rot"),&q.hairOverlayRotate,-180.f,180.f,"%.1f"))changed=true;
          if(ImGui::Checkbox(Localized(u8"平铺重复 (缩放时填满全发)###hair-ov-tile","Tile Repeat###hair-ov-tile"),&q.hairOverlayTile))changed=true;
          ImGui::SameLine();
          if(ImGui::Checkbox(Localized(u8"上下翻转###hair-ov-flip","Flip Y###hair-ov-flip"),&q.hairOverlayFlipY))changed=true;
          ImGui::SameLine();
          if(ImGui::SmallButton(Localized(u8"重置位置与缩放###hair-ov-rst","Reset###hair-ov-rst"))){
            q.hairOverlayAlpha=1.0f;q.hairOverlayScale=1.0f;q.hairOverlayOffsetX=0.f;q.hairOverlayOffsetY=0.f;
            q.hairOverlayRotate=0.f;q.hairOverlayFlipY=false;q.hairOverlayTile=true;
            changed=true;
          }
          char htexBuf[512]{};
          std::strncpy(htexBuf,q.hairOverlayTex.c_str(),sizeof(htexBuf)-1);
          ImGui::SetNextItemWidth(-120.f);
          if(ImGui::InputTextWithHint("##hair-ov-tex",Localized(u8"可选：额外本地透明 .png 或 .dds","Optional: local transparent .png or .dds"),htexBuf,sizeof(htexBuf))){
            q.hairOverlayTex=htexBuf;changed=true;
          }
          ImGui::SameLine();
          if(ImGui::Button(Localized(u8"浏览...###hair-ov-browse","Browse...###hair-ov-browse"))){
            wchar_t fileBuf[MAX_PATH]{};
            OPENFILENAMEW ofn{};
            ofn.lStructSize=sizeof(ofn);
            ofn.hwndOwner=hwnd;
            ofn.lpstrFilter=L"Overlay Textures (*.png;*.dds)\0*.png;*.dds\0All Files (*.*)\0*.*\0";
            ofn.lpstrFile=fileBuf;
            ofn.nMaxFile=MAX_PATH;
            ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
            if(GetOpenFileNameW(&ofn)){
              int ulen=WideCharToMultiByte(CP_UTF8,0,fileBuf,-1,nullptr,0,nullptr,nullptr);
              if(ulen>1){
                std::string u8(size_t(ulen-1),'\0');
                WideCharToMultiByte(CP_UTF8,0,fileBuf,-1,u8.data(),ulen,nullptr,nullptr);
                q.hairOverlayTex=std::move(u8);changed=true;
              }
            }
          }
          ImGui::SameLine();
          if(ImGui::SmallButton(Localized(u8"清空###hair-ov-clr","Clear###hair-ov-clr"))){
            q.hairOverlayTex.clear();changed=true;
          }
        }
        ImGui::EndTabItem();
      }
      // Tab 2: Live Shader Inspector & Custom Overrides
      if(ImGui::BeginTabItem(Localized(u8"实时探针 / 自定义覆写###inspector","Shader Inspector & Custom###inspector"))){
        using MO=EiemControlRenderRules::MaterialOverride;
        if(catalog&&!catalog->shaders.empty()){
          if(inspectorShaderIdx<0||inspectorShaderIdx>=int(catalog->shaders.size()))inspectorShaderIdx=0;
          const auto& cur=catalog->shaders[size_t(inspectorShaderIdx)];
          ImGui::SetNextItemWidth(-1);
          if(ImGui::BeginCombo("##inspect-shader",cur.name.c_str())){
            for(int i=0;i<int(catalog->shaders.size());++i){
              const auto& s=catalog->shaders[size_t(i)];
              std::string label=s.name+" ("+std::to_string(s.properties.size())+")";
              if(ImGui::Selectable(label.c_str(),i==inspectorShaderIdx))inspectorShaderIdx=i;
            }
            ImGui::EndCombo();
          }
          ImGui::InputTextWithHint("##prop-filter",Localized(u8"筛选属性名 (如 Outline / Rough / Color / Shadow)","Filter property (e.g. Outline / Rough / Color / Shadow)"),propFilter,sizeof(propFilter));
          const std::string filterLow=EiemGlobalMaterials::LowerAscii(propFilter);
          if(ImGui::BeginChild("##shader-props",ImVec2(0,190),true)){
            for(size_t pi=0;pi<cur.properties.size();++pi){
              const auto& p=cur.properties[pi];
              if(!filterLow.empty()&&EiemGlobalMaterials::LowerAscii(p.name).find(filterLow)==std::string::npos)continue;
              if(p.type==EiemGlobalMaterials::ShaderProp::Int)continue;
              ImGui::PushID(int(pi));
              const char* tname=p.type==0?"Color":p.type==1?"Vec4":p.type==2?"Float":p.type==3?"Range":"Tex";
              if(ImGui::SmallButton("+")){
                EiemGlobalMaterials::CustomOverride entry;
                entry.enabled=true;
                entry.characterOnly=true;
                entry.shader=cur.name;
                entry.property=p.name;
                if(p.type==EiemGlobalMaterials::ShaderProp::Color){
                  entry.kind=MO::Color;entry.op=MO::Multiply;entry.values={1.f,1.f,1.f,1.f};
                }else if(p.type==EiemGlobalMaterials::ShaderProp::Vector){
                  entry.kind=MO::Vector;entry.op=MO::Set;entry.values=p.hasSample?p.sample:std::array<float,4>{0.f,0.f,0.f,0.f};
                }else if(p.type==EiemGlobalMaterials::ShaderProp::Texture){
                  entry.kind=MO::Texture;entry.op=MO::Set;entry.texturePath="file:masks/custom.dds";
                }else{
                  entry.kind=MO::Float;entry.op=MO::Set;entry.values={p.hasSample?p.sample[0]:1.f,0.f,0.f,0.f};
                }
                workProf.custom.push_back(std::move(entry));
                changed=true;
              }
              ImGui::SameLine();
              if(p.hasSample&&(p.type==2||p.type==3)){
                ImGui::Text("[%s] %s = %.3f",tname,p.name.c_str(),p.sample[0]);
              }else if(p.hasSample&&(p.type==0||p.type==1)){
                ImGui::Text("[%s] %s = (%.2f, %.2f, %.2f, %.2f)",tname,p.name.c_str(),p.sample[0],p.sample[1],p.sample[2],p.sample[3]);
              }else{
                ImGui::Text("[%s] %s",tname,p.name.c_str());
              }
              ImGui::PopID();
            }
          }
          ImGui::EndChild();
        }else{
          ImGui::TextDisabled("%s",Localized(u8"点击上方「扫描角色材质」查看当前角色的完整 Shader 属性清单。","Click 'Scan Live Shaders' above to inspect live shader properties."));
        }
        ImGui::SeparatorText(Localized(u8"已激活的自定义覆写","Active Custom Overrides"));
        int removeIdx=-1;
        for(int i=0;i<int(workProf.custom.size());++i){
          auto& c=workProf.custom[size_t(i)];
          ImGui::PushID(i);
          if(ImGui::Checkbox("##en",&c.enabled))changed=true;
          ImGui::SameLine();
          ImGui::Text("%s :: %s",c.shader.c_str(),c.property.c_str());
          ImGui::SameLine();
          if(ImGui::SmallButton("X"))removeIdx=i;
          if(c.kind!=MO::Texture){
            const char* ops[]={"Set (=)","Mul (*)","Add (+)","HSV"};
            int opCount=c.kind==MO::Color?4:3;
            int opIdx=int(c.op);
            if(opIdx>=opCount)opIdx=0;
            ImGui::SetNextItemWidth(95);
            if(ImGui::Combo("##op",&opIdx,ops,opCount)){
              c.op=MO::Op(opIdx);
              if(c.op==MO::Multiply)c.values={1.f,1.f,1.f,1.f};
              else if(c.op==MO::Add)c.values={0.f,0.f,0.f,0.f};
              else if(c.op==MO::HsvShift)c.values={0.f,1.f,1.f,1.f};
              changed=true;
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-1);
            if(c.kind==MO::Float){
              if(ImGui::DragFloat("##val",&c.values[0],0.01f,-100.f,100.f,"%.3f"))changed=true;
            }else if(c.kind==MO::Color&&c.op==MO::HsvShift){
              float h=c.values[0]*360.f;
              if(ImGui::DragFloat("##h",&h,1.f,-180.f,180.f,"H %.0f°")){c.values[0]=h/360.f;changed=true;}
              if(ImGui::SliderFloat("S",&c.values[1],0.f,2.5f,"%.2f"))changed=true;
              if(ImGui::SliderFloat("V",&c.values[2],0.f,2.5f,"%.2f"))changed=true;
            }else if(c.kind==MO::Color){
              if(ImGui::ColorEdit4("##col",c.values.data(),ImGuiColorEditFlags_Float|ImGuiColorEditFlags_HDR))changed=true;
            }else{
              if(ImGui::DragFloat4("##vec",c.values.data(),0.01f))changed=true;
            }
          }else{
            char buf[260]={};
            strncpy_s(buf,c.texturePath.c_str(),sizeof(buf)-1);
            ImGui::SetNextItemWidth(-1);
            if(ImGui::InputText("##tex",buf,sizeof(buf))){c.texturePath=buf;changed=true;}
          }
          ImGui::Separator();
          ImGui::PopID();
        }
        if(removeIdx>=0){
          workProf.custom.erase(workProf.custom.begin()+removeIdx);
          changed=true;
        }
        ImGui::EndTabItem();
      }
      // Tab 3: Built-in Rain / Snow / Body Water Streaks & Outfit Dissolve (EFF_Material_Control)
      if(ImGui::BeginTabItem(Localized(u8"雨雪与水流###mat-weather","Rain & Snow###mat-weather"))){
        auto& w=matCfg.weather;
        ImGui::TextDisabled("%s",Localized(
            u8"全局雨雪覆写 · 身体清晰水流（纯电介质水膜，自动排除 UI/剧情）· 换装消融",
            "Global rain/snow override · Body water streaks (pure dielectric, excludes UI/cutscenes) · Outfit dissolve"));
        if(ImGui::Button(Localized(u8"关闭覆写###wx-off","Disable Override###wx-off"))){
          w.weatherOverride=false;w.bodyWaterStreaks=false;topChanged=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"细雨微湿###wx-light","Light Rain###wx-light"))){
          w.weatherOverride=true;w.rainIntensity=0.45f;w.wetnessIntensity=0.55f;w.snowIntensity=0.0f;
          w.bodyWaterStreaks=true;w.bodyStreakLevel=0;topChanged=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"暴雨湿身###wx-heavy","Heavy Rain###wx-heavy"))){
          w.weatherOverride=true;w.rainIntensity=1.0f;w.wetnessIntensity=0.90f;w.snowIntensity=0.0f;
          w.bodyWaterStreaks=true;w.bodyStreakLevel=2;topChanged=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"大雪积雪###wx-snow","Heavy Snow###wx-snow"))){
          w.weatherOverride=true;w.rainIntensity=0.0f;w.wetnessIntensity=0.25f;w.snowIntensity=1.0f;
          w.bodyWaterStreaks=false;topChanged=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"恢复默认###wx-reset","Reset###wx-reset"))){
          w=EiemGlobalMaterials::WeatherConfig{};topChanged=true;
        }
        ImGui::Separator();
        if(ImGui::Checkbox(Localized(u8"强制覆盖角色雨雪###wx-en","Force Character Rain / Snow Override###wx-en"),&w.weatherOverride)){
          if(!w.weatherOverride)w.bodyWaterStreaks=false;
          topChanged=true;
        }
        ImGui::BeginDisabled(!w.weatherOverride);
        if(ImGui::SliderFloat(Localized(u8"流动水流强度（0=关闭）###wx-rain","Rain Stream Intensity (0=Off)###wx-rain"),&w.rainIntensity,0.f,1.f,"%.2f")){
          if(w.rainIntensity<=1e-4f)w.bodyWaterStreaks=false;
          topChanged=true;
        }
        if(ImGui::SliderFloat(Localized(u8"湿润强度（0=关闭）###wx-wet","Wetness Intensity (0=Off)###wx-wet"),&w.wetnessIntensity,0.f,1.f,"%.2f"))topChanged=true;
        if(ImGui::SliderFloat(Localized(u8"积雪强度（0=关闭）###wx-snow-val","Snow Intensity (0=Off)###wx-snow-val"),&w.snowIntensity,0.f,1.f,"%.2f"))topChanged=true;
        ImGui::EndDisabled();
        ImGui::Separator();
        const bool rainActive=w.weatherOverride&&w.rainIntensity>1e-4f;
        if(!rainActive&&w.bodyWaterStreaks){
          w.bodyWaterStreaks=false;
          topChanged=true;
        }
        ImGui::BeginDisabled(!rainActive);
        if(ImGui::Checkbox(Localized(u8"身体清晰水流效果（仅大世界/舞台；UI保留原生水珠）###wx-streak-en",
                                     "Body Water Streaks (World/Stage only; UI keeps native drops)###wx-streak-en"),&w.bodyWaterStreaks))topChanged=true;
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!rainActive||!w.bodyWaterStreaks);
        const char* streakLevels[]={
          Localized(u8"自然（柔和，与原版高光一致）","Natural (soft, matches vanilla spec)"),
          Localized(u8"清晰（默认推荐）","Clear (recommended)"),
          Localized(u8"强化（最醒目）","Strong (most visible)")
        };
        if(ImGui::Combo(Localized(u8"身体水流明显度###wx-streak-lvl","Body Streak Visibility###wx-streak-lvl"),&w.bodyStreakLevel,streakLevels,3)){
          w.bodyStreakLevel=std::clamp(w.bodyStreakLevel,0,2);
          topChanged=true;
        }
        ImGui::EndDisabled();
        if(ImGui::Checkbox(Localized(u8"同时作用于敌人模型###wx-enemies","Include Enemy Models###wx-enemies"),&w.includeEnemies))topChanged=true;
        ImGui::Separator();
        if(ImGui::Checkbox(Localized(u8"换装消融过渡（按键切换部件时的流光扫屏效果）###wx-dissolve",
                                     "Outfit Dissolve Transition (key-toggled part sweep)###wx-dissolve"),&w.dissolveEnabled))topChanged=true;
        ImGui::TextDisabled("%s",Localized(
            u8"说明：雨雪覆写与换装消融为全局独立生效，不受上方单角色目标或材质覆写总开关影响；自动保存至 eff_global_materials.ini。",
            "Note: Rain/Snow & Dissolve apply globally regardless of Target/Enable Material Overrides; auto-saved to eff_global_materials.ini."));
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
    if(profChanged){
      if(selectedMatTarget.empty())matCfg.global=std::move(workProf);
      else if(workProf.HasAnyActive()||!workProf.custom.empty())matCfg.perChar[selectedMatTarget]=std::move(workProf);
      else matCfg.perChar.erase(selectedMatTarget);
    }
    static bool pendingMatCommit=false;
    static ULONGLONG lastMatCommitTick=0;
    if(topChanged||profChanged)pendingMatCommit=true;
    if(pendingMatCommit){
      const ULONGLONG nowTick=GetTickCount64();
      const bool dragging=ImGui::IsAnyItemActive()&&ImGui::IsMouseDown(0);
      if(!dragging||firstEnableAlignSlot>=0||(nowTick-lastMatCommitTick)>=80){
        CommitGlobalMaterials();
        pendingMatCommit=false;
        lastMatCommitTick=nowTick;
      }
    }
    if(firstEnableAlignSlot>=0)store.globalMaterials.RequestAutoAlignBelly(selectedMatTarget,firstEnableAlignSlot);
  }
  void WombTattooView(){
    static uint64_t lastAlignSyncSeqTattoo=0;
    const auto alignSnap=store.globalMaterials.ReadAutoAlignStatus();
    if(!matCfgLoaded||alignSnap.first!=lastAlignSyncSeqTattoo){
      matCfg=store.globalMaterials.ReadConfig();
      matCfgLoaded=true;
      lastAlignSyncSeqTattoo=alignSnap.first;
    }
    auto catalog=store.globalMaterials.ReadCatalog();
    if(!catalog)store.globalMaterials.RequestScan();
    if(!matTargetAutoPicked&&catalog&&!catalog->detectedCharacters.empty()){
      selectedMatTarget=catalog->detectedCharacters.front();
      matTargetAutoPicked=true;
    }
    std::vector<std::string> charList;
    std::set<std::string> charSeen;
    if(catalog)for(const auto& cid:catalog->detectedCharacters)if(!cid.empty()&&charSeen.insert(cid).second)charList.push_back(cid);
    for(const auto& [cid,prof]:matCfg.perChar)if(!cid.empty()&&charSeen.insert(cid).second)charList.push_back(cid);
    if(!selectedMatTarget.empty()&&charSeen.insert(selectedMatTarget).second)charList.push_back(selectedMatTarget);
    const bool hasLiveTargets=SortStudioTargets(charList,charSeen);

    auto resetProfileTattoo=[](EiemGlobalMaterials::Profile& prof){
      auto& g=prof.quick;
      g.glowEnabled=false;
      g.glowEmit=true;
      g.glowPattern=1;
      g.glowCustomTex.clear();
      g.glowAnimMode=0;
      g.glowSpeed=0.15f;
      g.glowBrightness=5.5f;
      g.glowMinRatio=0.08f;
      g.glowUseTint=false;
      g.glowColor={1.0f,0.25f,0.78f};
      g.glowScale=0.22f;
      g.glowAspect=1.0f;
      g.glowOffsetX=0.0f;
      g.glowOffsetY=0.0f;
      g.glowRotate=0.0f;
      g.glowFlipY=false;
      g.glowNeonCore=true;
      g.glowAutoAligned=false;
      g.glowUse3D=true;
      g.glow3DMap.clear();
      g.glowPerPattern.clear();
    };

    bool topChanged=false,profChanged=false;
    int firstEnableAlignSlot=-1;
    if(ImGui::Checkbox(Localized(u8"启用淫纹叠图###tat-master","Enable Womb Tattoo Overlay###tat-master"),&matCfg.masterEnabled))topChanged=true;
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"扫描角色材质###tat-scan","Scan Live Shaders###tat-scan"))){
      store.globalMaterials.RequestScan();
      matNotice=Localized(u8"已触发材质扫描…","Shader scan requested...");
      matNoticeUntil=GetTickCount64()+2000;
    }
    auto targetLabel=[&](const std::string& id)->std::string {
      if(id.empty()){
        std::string s=Localized(u8"全局默认 (所有角色)","Global Default (All Characters)");
        if(matCfg.global.quick.glowEnabled)s+=" [*]";
        return s;
      }
      std::string s=std::string(Localized(u8"角色: ","Character: "))+EiemGlobalMaterials::FormatCharacterLabel(id,!english);
      auto it=matCfg.perChar.find(id);
      if(it!=matCfg.perChar.end()&&it->second.quick.glowEnabled)s+=" [*]";
      return s;
    };
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Localized(u8"编辑目标","Target"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(265);
    if(ImGui::BeginCombo("##tat-target",StudioTargetText(selectedMatTarget,targetLabel(selectedMatTarget)).c_str())){
      for(const auto& cid:charList){
        if(!StudioTargetListed(cid,selectedMatTarget,hasLiveTargets))continue;
        if(ImGui::Selectable(StudioTargetText(cid,targetLabel(cid)).c_str(),selectedMatTarget==cid)){
          selectedMatTarget=cid;
          matTargetAutoPicked=true;
        }
      }
      if(!charList.empty())ImGui::Separator();
      if(ImGui::Selectable(targetLabel("").c_str(),selectedMatTarget.empty())){
        selectedMatTarget.clear();
        matTargetAutoPicked=true;
      }
      ImGui::EndCombo();
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"套用至全局###tat-apply-global","Apply to Global###tat-apply-global"))){
      if(!selectedMatTarget.empty()){
        auto it=matCfg.perChar.find(selectedMatTarget);
        matCfg.global=(it!=matCfg.perChar.end())?it->second:EiemGlobalMaterials::Profile{};
        matCfg.perChar.clear();
        selectedMatTarget.clear();
      }else{
        matCfg.perChar.clear();
      }
      topChanged=true;
      matNotice=Localized(u8"已套用至全局（全角色立即生效）","Applied to Global (all characters updated)");
      matNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"重置当前###tat-reset-cur","Reset Current###tat-reset-cur"))){
      if(selectedMatTarget.empty()){
        resetProfileTattoo(matCfg.global);
      }else if(auto it=matCfg.perChar.find(selectedMatTarget);it!=matCfg.perChar.end()){
        resetProfileTattoo(it->second);
        if(!it->second.HasAnyActive()&&it->second.custom.empty())matCfg.perChar.erase(it);
      }
      topChanged=true;
      matNotice=Localized(u8"已重置当前目标的淫纹设置","Reset current target womb tattoo");
      matNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"重置全部###tat-reset-all","Reset All###tat-reset-all"))){
      resetProfileTattoo(matCfg.global);
      for(auto it=matCfg.perChar.begin();it!=matCfg.perChar.end();){
        resetProfileTattoo(it->second);
        if(!it->second.HasAnyActive()&&it->second.custom.empty())it=matCfg.perChar.erase(it);
        else ++it;
      }
      topChanged=true;
      matNotice=Localized(u8"已重置全部角色与全局的淫纹设置","Reset all characters and global womb tattoos");
      matNoticeUntil=GetTickCount64()+2500;
    }
    DrawStudioLiveToggle(hasLiveTargets);
    if(!matNotice.empty()&&GetTickCount64()<matNoticeUntil){
      ImGui::TextColored(StudioText({0.45f,0.92f,0.62f,1.f}),"%s",matNotice.c_str());
    }
    ImGui::Separator();

    EiemGlobalMaterials::Profile workProf;
    if(selectedMatTarget.empty()){
      workProf=matCfg.global;
    }else{
      auto it=matCfg.perChar.find(selectedMatTarget);
      if(it!=matCfg.perChar.end())workProf=it->second;
    }
    auto& q=workProf.quick;
    bool& changed=profChanged;

    ImGui::TextColored(StudioText({0.98f,0.58f,0.92f,1.f}),"%s",Localized(u8"淫纹（仅支持纯 EFF Mod，不支持 EFMI 桥接）","Womb Tattoo (Pure EFF Mod Only, No EFMI Bridge)"));
    if(ImGui::Checkbox(Localized(u8"启用淫纹###glow-tat-en","Enable Womb Tattoo###glow-tat-en"),&q.glowEnabled)){
      changed=true;
      if(q.glowEnabled&&!matCfg.masterEnabled){matCfg.masterEnabled=true;topChanged=true;}
      if(q.glowEnabled&&((q.glowUse3D&&q.glow3DMap.empty())||(!q.glowAutoAligned&&std::fabs(q.glowOffsetX)<1e-4f&&std::fabs(q.glowOffsetY)<1e-4f)))firstEnableAlignSlot=0;
    }
    if(q.glowEnabled){
      ImGui::Spacing();
      ImGui::TextDisabled("%s",Localized(u8"淫纹图案选择（每张独立记忆位置与大小 / 颜色与发光）","Pattern (per-pattern position/size & color/glow memory)"));
      for(int pid=1;pid<=11;++pid){
        if(pid>1&&pid!=7)ImGui::SameLine();
        const bool sel=(q.glowPattern==pid);
        if(sel)ImGui::PushStyleColor(ImGuiCol_Button,StudioFill({0.78f,0.22f,0.62f,1.f}));
        char lbl[16];
        std::snprintf(lbl,sizeof(lbl),"#%d###gtp%d",pid,pid);
        if(ImGui::SmallButton(lbl)){
          q.SwitchGlowPattern(pid);
          changed=true;
        }
        if(sel)ImGui::PopStyleColor();
      }
      ImGui::SameLine();
      {
        const bool sel=(q.glowPattern==0);
        if(sel)ImGui::PushStyleColor(ImGuiCol_Button,StudioFill({0.78f,0.22f,0.62f,1.f}));
        if(ImGui::SmallButton(Localized(u8"自订###gtp0","Custom###gtp0"))){
          q.SwitchGlowPattern(0);
          changed=true;
        }
        if(sel)ImGui::PopStyleColor();
      }
      if(q.glowPattern==0){
        char gtexBuf[512]{};
        std::strncpy(gtexBuf,q.glowCustomTex.c_str(),sizeof(gtexBuf)-1);
        ImGui::SetNextItemWidth(-120.f);
        if(ImGui::InputTextWithHint("##glow-cust-tex",Localized(u8"选择本地透明 .png 淫纹图案","Select local transparent .png pattern"),gtexBuf,sizeof(gtexBuf))){
          q.glowCustomTex=gtexBuf;changed=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"浏览...###glow-cust-browse","Browse...###glow-cust-browse"))){
          wchar_t fileBuf[MAX_PATH]{};
          OPENFILENAMEW ofn{};
          ofn.lStructSize=sizeof(ofn);
          ofn.hwndOwner=hwnd;
          ofn.lpstrFilter=L"PNG Images (*.png)\0*.png\0All Files (*.*)\0*.*\0";
          ofn.lpstrFile=fileBuf;
          ofn.nMaxFile=MAX_PATH;
          ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
          if(GetOpenFileNameW(&ofn)){
            int ulen=WideCharToMultiByte(CP_UTF8,0,fileBuf,-1,nullptr,0,nullptr,nullptr);
            if(ulen>1){
              std::string u8(size_t(ulen-1),'\0');
              WideCharToMultiByte(CP_UTF8,0,fileBuf,-1,u8.data(),ulen,nullptr,nullptr);
              q.glowCustomTex=std::move(u8);changed=true;
            }
          }
        }
        ImGui::SameLine();
        if(ImGui::SmallButton(Localized(u8"清空###glow-cust-clr","Clear###glow-cust-clr"))){
          q.glowCustomTex.clear();changed=true;
        }
      }

      ImGui::Spacing();
      if(ImGui::BeginTabBar("##womb-tattoo-tabs")){
        if(ImGui::BeginTabItem(Localized(u8"颜色与发光###wt-color","Color & Glow###wt-color"))){
          ImGui::Spacing();
          if(ImGui::Checkbox(Localized(u8"启用发光特效（HDR Bloom）###glow-emit-en","Enable Glow Effect (HDR Bloom)###glow-emit-en"),&q.glowEmit))changed=true;
          if(!q.glowEmit){
            ImGui::TextDisabled("%s",Localized(u8"当前：普通淫纹模式（直接合成到 _BaseMap）","Mode: Normal Womb Tattoo (_BaseMap)"));
          }else{
            ImGui::TextDisabled("%s",Localized(u8"当前：发光淫纹模式（原生 8K _EmissionMap + HDR Bloom）","Mode: Glow Womb Tattoo (8K _EmissionMap + HDR Bloom)"));
          }
          if(q.glowEmit){
            const char* animLabels[3]={
              Localized(u8"平滑呼吸光 (Smoothstep)","Smoothstep Breath"),
              Localized(u8"极光流光变色 (Aurora)","Aurora Rainbow"),
              Localized(u8"恒亮 (Steady)","Steady Glow")
            };
            if(ImGui::Combo(Localized(u8"动态光效模式###gt-anim","Animation Mode###gt-anim"),&q.glowAnimMode,animLabels,3))changed=true;
            if(q.glowAnimMode!=2){
              if(ImGui::SliderFloat(Localized(u8"呼吸/流光速度###gt-spd","Anim Speed (Hz)###gt-spd"),&q.glowSpeed,0.05f,2.50f,"%.2f"))changed=true;
              if(ImGui::SliderFloat(Localized(u8"呼吸低谷亮度比###gt-min","Valley Ratio###gt-min"),&q.glowMinRatio,0.02f,1.00f,"%.2f"))changed=true;
            }
            if(ImGui::SliderFloat(Localized(u8"HDR 发光强度 (Bloom)###gt-bri","HDR Brightness (Bloom)###gt-bri"),&q.glowBrightness,0.30f,10.0f,"%.2f"))changed=true;
            if(ImGui::Checkbox(Localized(u8"B2 霓虹白热内核 + 暗墨防灰###gt-nc","B2 Neon White-Hot Core###gt-nc"),&q.glowNeonCore))changed=true;
          }
          if(!q.glowEmit||q.glowAnimMode!=1){
            if(ImGui::Checkbox(Localized(u8"自定义霓虹染光（取消则原色还原）###gt-tint","Custom Neon Tint (off = Original)###gt-tint"),&q.glowUseTint))changed=true;
            if(q.glowUseTint){
              struct Swatch { const char* name; float r,g,b; };
              static constexpr Swatch kSwatches[]={
                {"Pink",1.00f,0.18f,0.72f},
                {"Orchid",0.76f,0.22f,1.00f},
                {"Crimson",1.00f,0.10f,0.18f},
                {"Gold",1.00f,0.78f,0.16f},
                {"Cyan",0.12f,0.92f,1.00f},
                {"Azure",0.18f,0.45f,1.00f},
                {"Emerald",0.16f,1.00f,0.48f},
                {"WhitePink",1.00f,0.72f,0.90f}
              };
              for(int si=0;si<8;++si){
                if(si>0)ImGui::SameLine();
                ImGui::PushID(si);
                if(ImGui::ColorButton(kSwatches[si].name,{kSwatches[si].r,kSwatches[si].g,kSwatches[si].b,1.f},0,{22.f,22.f})){
                  q.glowColor={kSwatches[si].r,kSwatches[si].g,kSwatches[si].b};
                  changed=true;
                }
                ImGui::PopID();
              }
              if(ImGui::ColorEdit3(Localized(u8"调色盘###gt-col","Color Palette###gt-col"),q.glowColor.data()))changed=true;
            }
          }
          ImGui::Spacing();
          ImGui::PushStyleColor(ImGuiCol_Button,StudioFill({0.58f,0.22f,0.52f,1.f}));
          if(ImGui::Button(Localized(u8"套用颜色与发光至全部图案###gt-apply-vis-all","Apply Color & Glow to All Patterns###gt-apply-vis-all"))){
            q.ApplyGlowVisualToAllSlots();
            changed=true;
            matNotice=Localized(u8"已套用颜色与发光至全部图案（#1~#11 及自订）","Applied Color & Glow to all patterns");
            matNoticeUntil=GetTickCount64()+2500;
          }
          ImGui::PopStyleColor();
          ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem(Localized(u8"位置与大小###wt-pos","Position & Size###wt-pos"))){
          ImGui::Spacing();
          if(ImGui::Checkbox(Localized(u8"3D 网格投影（跨角色大小统一 / 跨接缝不断裂）###gt-use3d","3D Mesh Projection (Uniform Size & Seamless)###gt-use3d"),&q.glowUse3D)){
            changed=true;
            firstEnableAlignSlot=0;
          }
          ImGui::PushStyleColor(ImGuiCol_Button,StudioFill({0.16f,0.52f,0.68f,1.f}));
          if(ImGui::Button(Localized(u8"一键自动对准小腹 (3D 网格)###gt-auto-align","Auto-Align Belly (3D Mesh)###gt-auto-align"))){
            store.globalMaterials.RequestAutoAlignBelly(selectedMatTarget,0);
          }
          ImGui::PopStyleColor();
          {
            auto [aseq,amsg]=store.globalMaterials.ReadAutoAlignStatus();
            if(aseq>0&&!amsg.empty()&&store.globalMaterials.ReadAutoAlignStatusSlot()==0){
              ImGui::SameLine();
              ImGui::TextColored(StudioText({0.55f,0.95f,0.75f,1.f}),"%s",amsg.c_str());
            }
          }
          if(ImGui::SliderFloat(Localized(u8"水平偏移 (OX)###gt-ox","Offset X###gt-ox"),&q.glowOffsetX,-0.50f,0.50f,"%.3f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"垂直偏移 (OY)###gt-oy","Offset Y###gt-oy"),&q.glowOffsetY,-0.50f,0.50f,"%.3f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"图案缩放 (Scale)###gt-sc","Scale###gt-sc"),&q.glowScale,q.glowUse3D?0.10f:0.03f,q.glowUse3D?2.50f:1.20f,"%.3f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"纵横比去畸变 (Aspect)###gt-asp","Aspect Ratio###gt-asp"),&q.glowAspect,0.35f,2.50f,"%.2f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"旋转角度###gt-rot","Rotate (°)###gt-rot"),&q.glowRotate,-180.f,180.f,"%.1f"))changed=true;
          if(ImGui::Checkbox(Localized(u8"垂直翻转###gt-flip","Flip Y###gt-flip"),&q.glowFlipY))changed=true;
          ImGui::Spacing();
          ImGui::PushStyleColor(ImGuiCol_Button,StudioFill({0.20f,0.48f,0.62f,1.f}));
          if(ImGui::Button(Localized(u8"套用位置与大小至全部图案###gt-apply-pos-all","Apply Position & Size to All Patterns###gt-apply-pos-all"))){
            q.ApplyGlowTransformToAllSlots();
            changed=true;
            matNotice=Localized(u8"已套用位置与大小至全部图案（#1~#11 及自订）","Applied Position & Size to all patterns");
            matNoticeUntil=GetTickCount64()+2500;
          }
          ImGui::PopStyleColor();
          ImGui::SameLine();
          if(ImGui::SmallButton(Localized(u8"重置当前淫纹###gt-rst","Reset Current Tattoo###gt-rst"))){
            q.glowScale=q.glowUse3D?1.0f:0.22f;q.glowAspect=1.0f;q.glowOffsetX=0.f;q.glowOffsetY=0.f;
            q.glowRotate=0.f;q.glowFlipY=false;q.glowBrightness=5.5f;q.glowMinRatio=0.08f;
            q.glowSpeed=0.15f;q.glowAnimMode=0;q.glowUseTint=false;q.glowNeonCore=true;q.glowEmit=true;
            changed=true;
          }
          ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
      }
      if(changed)q.SaveCurrentGlowToSlot();
    }

    if(profChanged){
      if(selectedMatTarget.empty())matCfg.global=std::move(workProf);
      else if(workProf.HasAnyActive()||!workProf.custom.empty())matCfg.perChar[selectedMatTarget]=std::move(workProf);
      else matCfg.perChar.erase(selectedMatTarget);
    }
    static bool pendingTatCommit=false;
    static ULONGLONG lastTatCommitTick=0;
    if(topChanged||profChanged)pendingTatCommit=true;
    if(pendingTatCommit){
      const ULONGLONG nowTick=GetTickCount64();
      const bool dragging=ImGui::IsAnyItemActive()&&ImGui::IsMouseDown(0);
      if(!dragging||firstEnableAlignSlot>=0||(nowTick-lastTatCommitTick)>=80){
        CommitGlobalMaterials();
        pendingTatCommit=false;
        lastTatCommitTick=nowTick;
      }
    }
    if(firstEnableAlignSlot>=0)store.globalMaterials.RequestAutoAlignBelly(selectedMatTarget,firstEnableAlignSlot);
  }
  void CommitBodySculpt(bool immediateSave=false){
    store.bodySculpt.WriteConfig(bodyCfg);
    if(immediateSave){store.bodySculpt.SaveNow();saveBodyAt=0;}
    else saveBodyAt=GetTickCount64()+500;
  }
  void BodySculptView(){
    if(!bodyCfgLoaded){bodyCfg=store.bodySculpt.ReadConfig();bodyCfgLoaded=true;}
    auto catalog=store.bodySculpt.ReadCatalog();
    if(!catalog)store.bodySculpt.RequestScan();
    if(!bodyTargetAutoPicked&&catalog&&!catalog->detectedCharacters.empty()){
      selectedBodyTarget=catalog->detectedCharacters.front();
      bodyTargetAutoPicked=true;
    }
    // Preserve visible-first ordering from catalog so on-screen character is listed first!
    std::vector<std::string> charList;
    std::set<std::string> charSeen;
    if(catalog)for(const auto& cid:catalog->detectedCharacters)if(!cid.empty()&&charSeen.insert(cid).second)charList.push_back(cid);
    for(const auto& [cid,prof]:bodyCfg.perChar)if(!cid.empty()&&charSeen.insert(cid).second)charList.push_back(cid);
    if(!selectedBodyTarget.empty()&&charSeen.insert(selectedBodyTarget).second)charList.push_back(selectedBodyTarget);
    const bool hasLiveTargets=SortStudioTargets(charList,charSeen);

    bool topChanged=false,profChanged=false;
    if(ImGui::Checkbox(Localized(u8"启用身材覆写","Enable Body Sculpt"),&bodyCfg.masterEnabled))topChanged=true;
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"扫描角色骨骼","Scan Bones"))){
      store.bodySculpt.RequestScan();
      bodyNotice=Localized(u8"已触发骨骼树扫描（同步导出 eff_bones_dump.txt）","Bone scan requested (eff_bones_dump.txt updated)");
      bodyNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"复制 INI 规则","Copy INI"))){
      auto ini=EiemBodySculpt::ExportIniRules(bodyCfg);
      ImGui::SetClipboardText(ini.c_str());
      bodyNotice=Localized(u8"已复制身材 INI 规则到剪贴板","Copied body sculpt INI rules");
      bodyNoticeUntil=GetTickCount64()+2500;
    }

    auto targetLabel=[&](const std::string& id)->std::string{
      if(id.empty()){
        std::string s=Localized(u8"全局默认 (所有角色)","Global Default (All Characters)");
        if(bodyCfg.global.HasAnyActive())s+=" [*]";
        return s;
      }
      std::string s=std::string(Localized(u8"角色: ","Character: "))+EiemGlobalMaterials::FormatCharacterLabel(id,!english);
      auto it=bodyCfg.perChar.find(id);
      if(it!=bodyCfg.perChar.end()&&it->second.HasAnyActive())s+=" [*]";
      return s;
    };
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Localized(u8"编辑目标","Target"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(265);
    if(ImGui::BeginCombo("##body-target",StudioTargetText(selectedBodyTarget,targetLabel(selectedBodyTarget)).c_str())){
      for(const auto& cid:charList){
        if(!StudioTargetListed(cid,selectedBodyTarget,hasLiveTargets))continue;
        if(ImGui::Selectable(StudioTargetText(cid,targetLabel(cid)).c_str(),selectedBodyTarget==cid)){
          selectedBodyTarget=cid;bodyTargetAutoPicked=true;
        }
      }
      if(!charList.empty())ImGui::Separator();
      if(ImGui::Selectable(targetLabel("").c_str(),selectedBodyTarget.empty())){
        selectedBodyTarget.clear();bodyTargetAutoPicked=true;
      }
      ImGui::EndCombo();
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"套用至全局","Apply Global"))){
      if(!selectedBodyTarget.empty()){
        auto it=bodyCfg.perChar.find(selectedBodyTarget);
        bodyCfg.global=(it!=bodyCfg.perChar.end())?it->second:EiemBodySculpt::Profile{};
        bodyCfg.perChar.clear();
        selectedBodyTarget.clear();
      }else bodyCfg.perChar.clear();
      topChanged=true;
      bodyNotice=Localized(u8"已套用至全局（全角色立即生效）","Applied to Global");
      bodyNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"重置当前","Reset"))){
      if(selectedBodyTarget.empty())bodyCfg.global=EiemBodySculpt::Profile{};
      else bodyCfg.perChar.erase(selectedBodyTarget);
      topChanged=true;
      bodyNotice=Localized(u8"已恢复当前目标原生比例","Current target restored");
      bodyNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"全部重置","Reset All"))){
      bodyCfg=EiemBodySculpt::Config{};
      topChanged=true;
      bodyNotice=Localized(u8"已恢复全部角色原生身材","All targets restored");
      bodyNoticeUntil=GetTickCount64()+2500;
    }
    DrawStudioLiveToggle(hasLiveTargets);

    if(catalog){
      const EiemBodySculpt::CharacterBones* selRig=nullptr;
      if(!selectedBodyTarget.empty()){
        for(const auto& c:catalog->characters)if(c.character==selectedBodyTarget){selRig=&c;break;}
      }
      if(selRig){
        const auto dispName=EiemGlobalMaterials::FormatCharacterLabel(selRig->character,!english);
        ImGui::TextDisabled(Localized(u8"当前目标 %s：胸骨=%zu · 臀骨=%zu（无则自动臀胯回退）· 腰=%s · 腿=%s",
          "Target %s: bust=%zu · glute=%zu (auto fallback) · waist=%s · legs=%s"),
          dispName.c_str(),selRig->bustBones,selRig->gluteBones,
          selRig->hasWaist?"OK":"-",selRig->hasLegs?"OK":"-");
        if(selRig->bustBones==0){
          ImGui::TextColored(StudioText({1.f,0.78f,0.35f,1.f}),"%s",
            Localized(u8"提示：该角色骨架不含胸骨（如男性/无胸骨角色），胸部滑杆对该角色不生效；切换目标或点「套用至全局」即可编辑其他角色。",
                      "Note: This rig has no breast bones; switch target or click Apply Global for other characters."));
        }
      }else{
        ImGui::TextDisabled(Localized(u8"全局模式 · 已发现 %zu 个角色 · %zu 副骨架（含大世界与预览页）","Global mode · Detected %zu chars · %zu live rigs"),
          catalog->detectedCharacters.size(),catalog->characters.size());
      }
    }else{
      ImGui::TextDisabled("%s",Localized(u8"正在等待游戏主线程扫描角色骨骼…","Waiting for game thread to scan live bones..."));
    }
    if(!bodyNotice.empty()&&GetTickCount64()<bodyNoticeUntil){
      ImGui::TextColored(StudioText({0.45f,0.92f,0.62f,1.f}),"%s",bodyNotice.c_str());
    }
    ImGui::Separator();

    EiemBodySculpt::Profile workProf;
    if(selectedBodyTarget.empty())workProf=bodyCfg.global;
    else if(auto it=bodyCfg.perChar.find(selectedBodyTarget);it!=bodyCfg.perChar.end())workProf=it->second;
    bool& changed=profChanged;

    if(ImGui::BeginTabBar("##body-sculpt-tabs")){
      if(ImGui::BeginTabItem(Localized(u8"快捷身材调参###body-quick","Quick Body Sculpt###body-quick"))){
        auto& q=workProf.quick;
        if(ImGui::Checkbox(Localized(u8"启用快捷身材","Enable Quick Sculpt"),&q.enabled))changed=true;
        ImGui::SameLine();
        if(ImGui::Checkbox(Localized(u8"防子骨连带缩放","Counter-Scale Children"),&q.counterScaleChildren))changed=true;

        // One-click presets
        if(ImGui::Button(Localized(u8"原版","Default"))){q=EiemBodySculpt::QuickBody{};changed=true;}
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"丰满御姐","Curvy"))){
          q=EiemBodySculpt::QuickBody{};q.enabled=true;q.bustScale=1.28f;q.bustDepth=0.012f;
          q.waistScale=0.88f;q.gluteScale=1.25f;q.gluteDepth=0.010f;q.thighGirth=1.10f;changed=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"极致沙漏","Hourglass"))){
          q=EiemBodySculpt::QuickBody{};q.enabled=true;q.bustScale=1.45f;q.bustDepth=0.020f;
          q.waistScale=0.78f;q.gluteScale=1.40f;q.gluteDepth=0.018f;q.hipWidth=1.08f;q.thighGirth=1.15f;changed=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"修长超模","Tall Model"))){
          q=EiemBodySculpt::QuickBody{};q.enabled=true;q.heightScale=1.06f;q.headScale=0.92f;
          q.waistScale=0.88f;q.legLength=1.06f;changed=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"娇小可爱","Petite"))){
          q=EiemBodySculpt::QuickBody{};q.enabled=true;q.heightScale=0.90f;q.headScale=1.08f;
          q.bustScale=0.90f;q.waistScale=0.95f;changed=true;
        }

        auto sliderF=[&](const char* lbl,float& v,float lo,float hi,const char* fmt="%.3f"){
          if(ImGui::SliderFloat(lbl,&v,lo,hi,fmt)){q.enabled=true;changed=true;}
        };
        if(ImGui::CollapsingHeader(Localized(u8"胸部：丰胸 / 胸深 / 胸距 / 胸高###bust","Bust: Size / Depth / Spacing / Height###bust"),ImGuiTreeNodeFlags_DefaultOpen)){
          sliderF(Localized(u8"丰胸倍率","Bust Size"),q.bustScale,0.50f,2.20f,"%.2fx");
          sliderF(Localized(u8"胸前挺偏移","Bust Forward"),q.bustDepth,-0.12f,0.15f,"%.3f");
          sliderF(Localized(u8"胸距调整 (-聚拢/+外扩)","Bust Spacing"),q.bustSpacing,-0.12f,0.12f,"%.3f");
          sliderF(Localized(u8"胸高调整","Bust Height"),q.bustHeight,-0.12f,0.12f,"%.3f");
        }
        if(ImGui::CollapsingHeader(Localized(u8"腰臀：腰细 / 丰臀 / 臀翘 / 胯宽###waist-glute","Waist & Glutes###waist-glute"),ImGuiTreeNodeFlags_DefaultOpen)){
          sliderF(Localized(u8"腰细倍率","Waist Girth"),q.waistScale,0.55f,1.45f,"%.2fx");
          sliderF(Localized(u8"丰臀倍率","Glute Size"),q.gluteScale,0.50f,2.20f,"%.2fx");
          sliderF(Localized(u8"臀部后翘","Glute Depth"),q.gluteDepth,-0.12f,0.15f,"%.3f");
          sliderF(Localized(u8"胯宽倍率","Hip Width"),q.hipWidth,0.70f,1.45f,"%.2fx");
        }
        if(ImGui::CollapsingHeader(Localized(u8"腿部与头身比：身高 / 头大小 / 腿粗 / 腿长 / 肩宽###legs-prop","Legs & Proportions###legs-prop"),ImGuiTreeNodeFlags_DefaultOpen)){
          sliderF(Localized(u8"整体身高","Height"),q.heightScale,0.70f,1.30f,"%.2fx");
          sliderF(Localized(u8"头身比 / 头大小","Head Scale"),q.headScale,0.65f,1.40f,"%.2fx");
          sliderF(Localized(u8"大腿粗细","Thigh Girth"),q.thighGirth,0.65f,1.50f,"%.2fx");
          sliderF(Localized(u8"小腿粗细","Calf Girth"),q.calfGirth,0.65f,1.50f,"%.2fx");
          sliderF(Localized(u8"双腿修长","Leg Length"),q.legLength,0.85f,1.25f,"%.2fx");
          sliderF(Localized(u8"肩宽调整","Shoulder Width"),q.shoulderWidth,0.75f,1.30f,"%.2fx");
        }
        ImGui::EndTabItem();
      }
      if(ImGui::BeginTabItem(Localized(u8"实时骨骼探针 / 自定义骨骼###bone-probe","Live Bone Probe & Custom###bone-probe"))){
        if(catalog&&!catalog->characters.empty()){
          if(boneRigIdx<0||boneRigIdx>=int(catalog->characters.size()))boneRigIdx=0;
          const auto& rig=catalog->characters[size_t(boneRigIdx)];
          auto rigLabel=[](const EiemBodySculpt::CharacterBones& c){
            return c.character+(c.isPreview?" [UI]":" [World]")+" ("+std::to_string(c.totalBones)+
                   " bones, bust="+std::to_string(c.bustBones)+", glute="+std::to_string(c.gluteBones)+")";
          };
          ImGui::SetNextItemWidth(-1);
          if(ImGui::BeginCombo("##bone-rig",rigLabel(rig).c_str())){
            for(int i=0;i<int(catalog->characters.size());++i){
              if(ImGui::Selectable(rigLabel(catalog->characters[size_t(i)]).c_str(),i==boneRigIdx))boneRigIdx=i;
            }
            ImGui::EndCombo();
          }
          ImGui::InputTextWithHint("##bone-filter",Localized(u8"筛选骨名 (如 xiong / breast / thigh / head / spine)","Filter bone name..."),boneFilter,sizeof(boneFilter));
          ImGui::Checkbox(Localized(u8"仅显示蒙皮/语义骨骼","Skinned / Semantic Bones Only"),&boneSkinnedOnly);
          const auto filterLow=EiemGlobalMaterials::LowerAscii(boneFilter);
          if(ImGui::BeginChild("##bone-list",ImVec2(0,175),true)){
            for(size_t bi=0;bi<rig.bones.size();++bi){
              const auto& b=rig.bones[bi];
              if(boneSkinnedOnly&&!b.skinned&&b.semanticTag.empty())continue;
              if(!filterLow.empty()&&EiemGlobalMaterials::LowerAscii(b.relPath).find(filterLow)==std::string::npos&&
                 EiemGlobalMaterials::LowerAscii(b.semanticTag).find(filterLow)==std::string::npos)continue;
              ImGui::PushID(int(bi));
              if(ImGui::SmallButton("+")){
                EiemBodySculpt::CustomBoneRule rule;
                rule.enabled=true;
                rule.bonePath=b.parentName.empty()?"**/"+b.name:"**/"+b.parentName+"/"+b.name;
                workProf.custom.push_back(std::move(rule));
                changed=true;
              }
              ImGui::SameLine();
              if(!b.semanticTag.empty())ImGui::TextColored(StudioText({0.45f,0.90f,1.f,1.f}),"[%s] %s",b.semanticTag.c_str(),b.name.c_str());
              else ImGui::Text("%s  (%s)",b.name.c_str(),b.parentName.c_str());
              if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",b.relPath.c_str());
              ImGui::PopID();
            }
          }
          ImGui::EndChild();
        }else{
          ImGui::TextDisabled("%s",Localized(u8"点击上方「扫描角色骨骼」查看当前角色的完整骨骼树。","Click 'Scan Bones' above to inspect live bones."));
        }
        ImGui::SeparatorText(Localized(u8"已添加的自定义骨骼覆写","Custom Bone TRS Overrides"));
        if(ImGui::SmallButton(Localized(u8"+ 手动添加规则","+ Add Rule"))){
          EiemBodySculpt::CustomBoneRule rule;
          rule.bonePath="**/Bip001_Head";
          workProf.custom.push_back(std::move(rule));
          changed=true;
        }
        int removeIdx=-1;
        for(int i=0;i<int(workProf.custom.size());++i){
          auto& c=workProf.custom[size_t(i)];
          ImGui::PushID(i);
          if(ImGui::Checkbox("##en",&c.enabled))changed=true;
          ImGui::SameLine();
          char pathBuf[192]={};
          strncpy_s(pathBuf,c.bonePath.c_str(),sizeof(pathBuf)-1);
          ImGui::SetNextItemWidth(-40);
          if(ImGui::InputText("##bpath",pathBuf,sizeof(pathBuf))){c.bonePath=pathBuf;changed=true;}
          ImGui::SameLine();
          if(ImGui::SmallButton("X"))removeIdx=i;
          if(ImGui::Checkbox(Localized(u8"等比缩放","Uniform"),&c.uniformScale))changed=true;
          ImGui::SameLine();
          if(ImGui::Checkbox(Localized(u8"防子骨连带","Counter-Child"),&c.counterScaleChildren))changed=true;
          if(c.uniformScale){
            float sc=c.scale[0];
            if(ImGui::SliderFloat(Localized(u8"缩放","Scale"),&sc,0.2f,3.0f,"%.2fx")){
              c.scale={sc,sc,sc};changed=true;
            }
          }else{
            if(ImGui::DragFloat3(Localized(u8"缩放 XYZ","Scale XYZ"),c.scale.data(),0.01f,0.1f,4.0f,"%.2f"))changed=true;
          }
          if(ImGui::DragFloat3(Localized(u8"位移偏移","Pos Offset"),c.posOffset.data(),0.002f,-0.5f,0.5f,"%.3f"))changed=true;
          if(ImGui::DragFloat3(Localized(u8"旋转偏移 (°)","Rot Offset (°)"),c.rotEuler.data(),0.5f,-180.f,180.f,"%.1f"))changed=true;
          ImGui::Separator();
          ImGui::PopID();
        }
        if(removeIdx>=0){workProf.custom.erase(workProf.custom.begin()+removeIdx);changed=true;}
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
    if(profChanged){
      if(selectedBodyTarget.empty())bodyCfg.global=std::move(workProf);
      else if(workProf.HasAnyActive()||!workProf.custom.empty())bodyCfg.perChar[selectedBodyTarget]=std::move(workProf);
      else bodyCfg.perChar.erase(selectedBodyTarget);
    }
    if(topChanged||profChanged)CommitBodySculpt();
  }

  void CommitFaceStudio(bool immediateSave=false){
    store.faceStudio.WriteConfig(faceCfg);
    if(immediateSave){store.faceStudio.SaveNow();saveFaceAt=0;}
    else saveFaceAt=GetTickCount64()+500;
  }
  void FaceStudioView(){
    if(!faceCfgLoaded){faceCfg=store.faceStudio.ReadConfig();faceCfgLoaded=true;}
    auto catalog=store.faceStudio.ReadCatalog();
    if(!catalog)store.faceStudio.RequestScan();
    if(!faceTargetAutoPicked&&catalog&&!catalog->detectedCharacters.empty()){
      selectedFaceTarget=catalog->detectedCharacters.front();
      faceTargetAutoPicked=true;
    }
    std::vector<std::string> charList;
    std::set<std::string> charSeen;
    if(catalog)for(const auto& cid:catalog->detectedCharacters)if(!cid.empty()&&charSeen.insert(cid).second)charList.push_back(cid);
    for(const auto& [cid,prof]:faceCfg.perChar)if(!cid.empty()&&charSeen.insert(cid).second)charList.push_back(cid);
    if(!selectedFaceTarget.empty()&&charSeen.insert(selectedFaceTarget).second)charList.push_back(selectedFaceTarget);
    const bool hasLiveTargets=SortStudioTargets(charList,charSeen);

    bool topChanged=false,profChanged=false;
    if(ImGui::Checkbox(Localized(u8"启用表情覆写","Enable Expression Studio"),&faceCfg.masterEnabled))topChanged=true;
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"扫描角色表情","Scan Live Faces"))){
      store.faceStudio.RequestScan();
      faceNotice=Localized(u8"已触发面捕骨 & BlendShape 扫描（导出 eff_face_dump.txt）","Face scan requested (eff_face_dump.txt updated)");
      faceNoticeUntil=GetTickCount64()+2500;
    }

    auto targetLabel=[&](const std::string& id)->std::string{
      if(id.empty()){
        std::string s=Localized(u8"全局默认 (所有角色)","Global Default (All Characters)");
        if(faceCfg.global.HasAnyActive())s+=" [*]";
        return s;
      }
      std::string s=std::string(Localized(u8"角色: ","Character: "))+EiemGlobalMaterials::FormatCharacterLabel(id,!english);
      auto it=faceCfg.perChar.find(id);
      if(it!=faceCfg.perChar.end()&&it->second.HasAnyActive())s+=" [*]";
      return s;
    };
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Localized(u8"编辑目标","Target"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(265);
    if(ImGui::BeginCombo("##face-target",StudioTargetText(selectedFaceTarget,targetLabel(selectedFaceTarget)).c_str())){
      for(const auto& cid:charList){
        if(!StudioTargetListed(cid,selectedFaceTarget,hasLiveTargets))continue;
        if(ImGui::Selectable(StudioTargetText(cid,targetLabel(cid)).c_str(),selectedFaceTarget==cid)){
          selectedFaceTarget=cid;faceTargetAutoPicked=true;
        }
      }
      if(!charList.empty())ImGui::Separator();
      if(ImGui::Selectable(targetLabel("").c_str(),selectedFaceTarget.empty())){
        selectedFaceTarget.clear();faceTargetAutoPicked=true;
      }
      ImGui::EndCombo();
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"套用至全局","Apply Global"))){
      if(!selectedFaceTarget.empty()){
        auto it=faceCfg.perChar.find(selectedFaceTarget);
        faceCfg.global=(it!=faceCfg.perChar.end())?it->second:EiemFaceStudio::Profile{};
        faceCfg.perChar.clear();
        selectedFaceTarget.clear();
      }else faceCfg.perChar.clear();
      topChanged=true;
      faceNotice=Localized(u8"已套用至全局","Applied to Global");
      faceNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"重置当前","Reset"))){
      if(selectedFaceTarget.empty())faceCfg.global=EiemFaceStudio::Profile{};
      else faceCfg.perChar.erase(selectedFaceTarget);
      topChanged=true;
      faceNotice=Localized(u8"已恢复当前角色原生表情","Current target restored");
      faceNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"全部重置","Reset All"))){
      faceCfg=EiemFaceStudio::Config{};
      topChanged=true;
      faceNotice=Localized(u8"已恢复全部角色原生表情","All targets restored");
      faceNoticeUntil=GetTickCount64()+2500;
    }
    DrawStudioLiveToggle(hasLiveTargets);

    const EiemFaceStudio::CharacterFaceInfo* activeInfo=nullptr;
    if(catalog&&!catalog->characters.empty()){
      if(!selectedFaceTarget.empty()){
        for(const auto& c:catalog->characters)if(c.character==selectedFaceTarget){activeInfo=&c;break;}
      }
      if(!activeInfo)activeInfo=&catalog->characters.front();
      ImGui::TextDisabled(Localized(u8"已发现 %zu 个角色 · 当前角色面捕控制=%zu · BlendShape=%zu",
        "Detected %zu chars · Morphs=%zu · BlendShapes=%zu"),
        catalog->characters.size(),activeInfo->morphControls.size(),activeInfo->blendShapes.size());
    }else{
      ImGui::TextDisabled("%s",Localized(u8"点击上方「扫描角色表情」捕获当前角色面捕通道与形态键…","Click 'Scan Live Faces' to discover facial controls..."));
    }
    if(!faceNotice.empty()&&GetTickCount64()<faceNoticeUntil){
      ImGui::TextColored(StudioText({0.45f,0.92f,0.62f,1.f}),"%s",faceNotice.c_str());
    }
    ImGui::Separator();

    EiemFaceStudio::Profile workProf;
    if(selectedFaceTarget.empty())workProf=faceCfg.global;
    else if(auto it=faceCfg.perChar.find(selectedFaceTarget);it!=faceCfg.perChar.end())workProf=it->second;
    bool& changed=profChanged;

    if(ImGui::Checkbox(Localized(u8"启用当前目标表情覆写","Enable Override for Target"),&workProf.enabled))changed=true;
    // One-click Expression Presets (auto-mapped to real live controls)
    using P=EiemFaceStudio::Preset;
    auto presetBtn=[&](const char* lbl,P p,bool sameLine){
      if(sameLine)ImGui::SameLine();
      if(ImGui::Button(lbl)){
        EiemFaceStudio::ApplyPreset(workProf,p,activeInfo);
        changed=true;
      }
    };
    presetBtn(Localized(u8"还原原版","Neutral"),P::None,false);
    presetBtn(Localized(u8"脸红害羞","Blush"),P::Blush,true);
    presetBtn(Localized(u8"微笑","Smile"),P::Smile,true);
    presetBtn(Localized(u8"眯眼笑","Squint"),P::Squint,true);
    presetBtn(Localized(u8"张嘴惊讶","Open"),P::OpenMouth,true);
    presetBtn(Localized(u8"Wink 眨眼","Wink"),P::Wink,false);
    presetBtn(Localized(u8"桃粉心动眼","Heart"),P::HeartEye,true);
    presetBtn(Localized(u8"迷离/阿嘿颜","Ahegao"),P::Ahegao,true);
    presetBtn(Localized(u8"黑脸阴影","Gloom"),P::Gloom,true);

    if(ImGui::BeginTabBar("##face-studio-tabs")){
      if(ImGui::BeginTabItem(Localized(u8"快捷调参 (面部 / 瞳孔)###face-shader","Quick Studio (Face / Pupils)###face-shader"))){
        // --- Face ---
        if(ImGui::CollapsingHeader(Localized(u8"面部：开口 / 吐舌 / 脸红与阴影贴图###face-region","Face: Mouth / Tongue / EmotionMap###face-region"),ImGuiTreeNodeFlags_DefaultOpen)){
          if(ImGui::SliderFloat(Localized(u8"开口程度","Mouth Open"),&workProf.mouthOpenAmount,0.f,2.f,"%.2f")){
            if(workProf.mouthOpenAmount>1e-3f)workProf.enabled=true;
            changed=true;
          }
          if(ImGui::SliderFloat(Localized(u8"吐舌程度","Tongue Out"),&workProf.tongueOutAmount,0.f,2.f,"%.2f")){
            if(workProf.tongueOutAmount>1e-3f)workProf.enabled=true;
            changed=true;
          }
          ImGui::Separator();
          if(ImGui::Checkbox(Localized(u8"启用脸部表情贴图 (_UseEmotionMap)","Enable _UseEmotionMap"),&workProf.emotionMapEnabled)){
            if(workProf.emotionMapEnabled)workProf.enabled=true;
            changed=true;
          }
          if(workProf.emotionMapEnabled){
            ImGui::TextDisabled("%s",Localized(u8"实机通道：1 = 黑脸阴影 · 2 = 粉红脸红","Live slots: 1 = Dark Gloom Shadow · 2 = Pink Blush"));
            if(ImGui::SliderFloat(Localized(u8"表情通道索引 (_EmotionIndex)","Emotion Index (_EmotionIndex)"),&workProf.emotionIndex,0.f,8.f,"%.0f")){
              workProf.emotionIndex=std::round(workProf.emotionIndex);
              workProf.enabled=true;changed=true;
            }
            if(ImGui::SmallButton(Localized(u8"1: 黑脸阴影","1: Gloom"))){workProf.emotionIndex=1.f;workProf.enabled=true;changed=true;}
            ImGui::SameLine();
            if(ImGui::SmallButton(Localized(u8"2: 粉红脸红","2: Blush"))){workProf.emotionIndex=2.f;workProf.enabled=true;changed=true;}
            ImGui::SameLine();
            if(ImGui::SmallButton("-1")){workProf.emotionIndex=std::max(0.f,std::floor(workProf.emotionIndex-1.f));workProf.enabled=true;changed=true;}
            ImGui::SameLine();
            if(ImGui::SmallButton("+1")){workProf.emotionIndex=std::min(8.f,std::floor(workProf.emotionIndex+1.f));workProf.enabled=true;changed=true;}
            if(ImGui::SliderFloat(Localized(u8"贴图混合强度 (_EmotionBlend)","Emotion Blend (_EmotionBlend)"),&workProf.emotionBlend,0.f,1.f,"%.2f")){
              workProf.enabled=true;changed=true;
            }
          }
          ImGui::Separator();
          if(ImGui::Checkbox(Localized(u8"脸部即时叠图 (内置涂鸦 / 牛奶 + 自订 .png / .dds)","Face Overlay (Built-in Graffiti / Milk + Custom .png/.dds)"),&workProf.faceOverlayEnabled)){
            if(workProf.faceOverlayEnabled)workProf.enabled=true;
            changed=true;
          }
          if(workProf.faceOverlayEnabled){
            auto toggleBtn=[&](const char* labelOn,const char* labelOff,bool& flag,const ImVec4& darkCol){
              const ImVec4 activeCol=StudioFill(darkCol);
              const bool wasOn=flag;
              if(wasOn){
                ImGui::PushStyleColor(ImGuiCol_Button,activeCol);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(std::min(1.f,activeCol.x+0.08f),std::min(1.f,activeCol.y+0.08f),std::min(1.f,activeCol.z+0.08f),1.f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive,activeCol);
              }
              if(ImGui::Button(wasOn?labelOn:labelOff,ImVec2(120.f,0.f))){
                flag=!flag;
                workProf.enabled=true;
                changed=true;
              }
              if(wasOn)ImGui::PopStyleColor(3);
            };
            toggleBtn(Localized(u8"[开] 涂鸦##face-graf","[ON] Graffiti##face-graf"),
                      Localized(u8"涂鸦##face-graf","Graffiti##face-graf"),
                      workProf.faceOverlayGraffiti,ImVec4(0.76f,0.22f,0.44f,1.f));
            ImGui::SameLine();
            toggleBtn(Localized(u8"[开] 牛奶##face-milk","[ON] Milk##face-milk"),
                      Localized(u8"牛奶##face-milk","Milk##face-milk"),
                      workProf.faceOverlayMilk,ImVec4(0.24f,0.56f,0.88f,1.f));
            ImGui::SameLine();
            ImGui::TextDisabled("%s",Localized(u8"(可同时开启，共用下方参数)","(Stackable, shared sliders)"));

            char fTexBuf[512]{};
            std::strncpy(fTexBuf,workProf.faceOverlayTex.c_str(),sizeof(fTexBuf)-1);
            ImGui::SetNextItemWidth(-120.f);
            if(ImGui::InputTextWithHint("##face-overlay-tex",Localized(u8"额外自订透明 .png 或 .dds 路径 (可选)","Optional extra transparent .png or .dds path"),fTexBuf,sizeof(fTexBuf))){
              workProf.faceOverlayTex=fTexBuf;workProf.enabled=true;changed=true;
            }
            ImGui::SameLine();
            if(ImGui::Button(Localized(u8"浏览...##face-ov","Browse...##face-ov"))){
              wchar_t fileBuf[MAX_PATH]{};
              OPENFILENAMEW ofn{};
              ofn.lStructSize=sizeof(ofn);
              ofn.hwndOwner=hwnd;
              ofn.lpstrFilter=L"Face Overlays (*.png;*.dds)\0*.png;*.dds\0All Files (*.*)\0*.*\0";
              ofn.lpstrFile=fileBuf;
              ofn.nMaxFile=MAX_PATH;
              ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
              if(GetOpenFileNameW(&ofn)){
                int ulen=WideCharToMultiByte(CP_UTF8,0,fileBuf,-1,nullptr,0,nullptr,nullptr);
                if(ulen>1){
                  std::string u8(size_t(ulen-1),'\0');
                  WideCharToMultiByte(CP_UTF8,0,fileBuf,-1,u8.data(),ulen,nullptr,nullptr);
                  workProf.faceOverlayTex=std::move(u8);
                  workProf.enabled=true;changed=true;
                }
              }
            }
            ImGui::SameLine();
            if(ImGui::SmallButton(Localized(u8"清空##face-ov","Clear##face-ov"))){
              workProf.faceOverlayTex.clear();changed=true;
            }
            if(ImGui::SliderFloat(Localized(u8"脸部叠图浓淡","Overlay Opacity"),&workProf.faceOverlayAlpha,0.05f,1.5f,"%.2f")){
              workProf.enabled=true;changed=true;
            }
            if(ImGui::SliderFloat(Localized(u8"脸部叠图缩放 (1.0=原UV 1:1)","Overlay Scale (1.0=UV 1:1)"),&workProf.faceOverlayScale,0.05f,2.0f,"%.2f")){
              workProf.enabled=true;changed=true;
            }
            if(ImGui::SliderFloat(Localized(u8"脸部水平偏移 (OX)","Face Offset X"),&workProf.faceOverlayOffsetX,-0.50f,0.50f,"%.3f")){
              workProf.enabled=true;changed=true;
            }
            if(ImGui::SliderFloat(Localized(u8"脸部垂直偏移 (OY)","Face Offset Y"),&workProf.faceOverlayOffsetY,-0.50f,0.50f,"%.3f")){
              workProf.enabled=true;changed=true;
            }
            if(ImGui::SliderFloat(Localized(u8"脸部叠图旋转 (°)","Face Overlay Rotate (°)"),&workProf.faceOverlayRotate,-180.f,180.f,"%.1f")){
              workProf.enabled=true;changed=true;
            }
            if(ImGui::SmallButton(Localized(u8"重置位置与缩放##face-ov","Reset Transform##face-ov"))){
              workProf.faceOverlayAlpha=1.0f;
              workProf.faceOverlayScale=1.0f;
              workProf.faceOverlayOffsetX=0.f;
              workProf.faceOverlayOffsetY=0.f;
              workProf.faceOverlayRotate=0.f;
              workProf.faceOverlayFlipY=false;
              workProf.enabled=true;changed=true;
            }
            ImGui::SameLine();
            if(ImGui::Checkbox(Localized(u8"翻转脸部叠图上下","Flip Face Overlay Y"),&workProf.faceOverlayFlipY)){
              workProf.enabled=true;changed=true;
            }
          }
        }
        // --- Pupils ---
        if(ImGui::CollapsingHeader(Localized(u8"瞳孔：翻白眼 / 瞳纹与爱心眼 / 高光 / 瞳色###pupil-region","Pupils: Eye Roll / Patterns / Highlight / Color###pupil-region"),ImGuiTreeNodeFlags_DefaultOpen)){
          if(ImGui::SliderFloat(Localized(u8"翻白眼程度","Eye Roll"),&workProf.eyeRollAmount,0.f,2.f,"%.2f")){
            if(workProf.eyeRollAmount>1e-3f)workProf.enabled=true;
            changed=true;
          }
          ImGui::Separator();
          if(ImGui::Checkbox(Localized(u8"瞳纹 / 爱心眼 (实时融合原版虹膜 _BaseMap，侧面不漂移)","Pupil Pattern / Heart-Eye (UV-Locked _BaseMap)"),&workProf.heartMatcapEnabled)){
            if(workProf.heartMatcapEnabled)workProf.enabled=true;
            changed=true;
          }
          if(workProf.heartMatcapEnabled){
            if(!workProf.heartEyeUseMatcap){
              const char* patNamesZh[]={u8"爱心眼(晶莹)",u8"爱心眼(不透)",u8"星星 (Star)",u8"漩涡 (Swirl)",u8"十字闪光 (Sparkle)",u8"双重小爱心 (Twin Hearts)",u8"自订透明贴图 (.png / .dds)"};
              const char* patNamesEn[]={"Heart-Eye (Crystal)","Heart-Eye (Opaque)","Star","Hypno Swirl","Cross Sparkle","Twin Mini Hearts","Custom Texture (.png / .dds)"};
              const char* patNames[7];
              for(int i=0;i<7;++i)patNames[i]=Localized(patNamesZh[i],patNamesEn[i]);
              static constexpr int uiToPat[7]={0,6,1,2,3,4,5};
              static constexpr int patToUi[7]={0,2,3,4,5,6,1};
              int curUi=patToUi[std::clamp(workProf.heartPattern,0,6)];
              if(ImGui::Combo(Localized(u8"瞳纹样式","Pattern"),&curUi,patNames,7)){
                const bool wasTexColor=(workProf.heartPattern==5||workProf.heartPattern==6);
                const int newPat=uiToPat[std::clamp(curUi,0,6)];
                const bool isTexColor=(newPat==5||newPat==6);
                workProf.heartPattern=newPat;
                if(isTexColor&&!wasTexColor)workProf.heartColor={1.f,1.f,1.f};
                else if(!isTexColor&&wasTexColor&&workProf.heartColor[0]>0.99f&&workProf.heartColor[1]>0.99f&&workProf.heartColor[2]>0.99f)
                  workProf.heartColor={0.96f,0.24f,0.54f};
                workProf.enabled=true;changed=true;
              }
              if(workProf.heartPattern==5){
                char texBuf[512]{};
                std::strncpy(texBuf,workProf.heartCustomTex.c_str(),sizeof(texBuf)-1);
                ImGui::SetNextItemWidth(-120.f);
                if(ImGui::InputTextWithHint("##pupil-tex",Localized(u8"本地透明 .png 或 .dds 路径","Local transparent .png or .dds path"),texBuf,sizeof(texBuf))){
                  workProf.heartCustomTex=texBuf;workProf.enabled=true;changed=true;
                }
                ImGui::SameLine();
                if(ImGui::Button(Localized(u8"浏览...","Browse..."))){
                  wchar_t fileBuf[MAX_PATH]{};
                  OPENFILENAMEW ofn{};
                  ofn.lStructSize=sizeof(ofn);
                  ofn.hwndOwner=hwnd;
                  ofn.lpstrFilter=L"Pupil Textures (*.png;*.dds)\0*.png;*.dds\0All Files (*.*)\0*.*\0";
                  ofn.lpstrFile=fileBuf;
                  ofn.nMaxFile=MAX_PATH;
                  ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
                  if(GetOpenFileNameW(&ofn)){
                    int ulen=WideCharToMultiByte(CP_UTF8,0,fileBuf,-1,nullptr,0,nullptr,nullptr);
                    if(ulen>1){
                      std::string u8(size_t(ulen-1),'\0');
                      WideCharToMultiByte(CP_UTF8,0,fileBuf,-1,u8.data(),ulen,nullptr,nullptr);
                      workProf.heartCustomTex=std::move(u8);
                      workProf.enabled=true;changed=true;
                    }
                  }
                }
                ImGui::SameLine();
                if(ImGui::SmallButton(Localized(u8"清空","Clear"))){
                  workProf.heartCustomTex.clear();changed=true;
                }
              }
              if(ImGui::ColorEdit3(Localized(u8"瞳纹颜色","Pattern Color"),workProf.heartColor.data())){
                workProf.enabled=true;changed=true;
              }
              auto swatch=[&](const char* lbl,float r,float g,float b,bool same){
                if(same)ImGui::SameLine();
                if(ImGui::SmallButton(lbl)){workProf.heartColor={r,g,b};workProf.enabled=true;changed=true;}
              };
              swatch(Localized(u8"桃粉","Pink"),0.96f,0.24f,0.54f,false);
              swatch(Localized(u8"金黄","Gold"),1.00f,0.82f,0.18f,true);
              swatch(Localized(u8"紫魅","Violet"),0.74f,0.28f,1.00f,true);
              swatch(Localized(u8"天蓝","Cyan"),0.18f,0.82f,1.00f,true);
              swatch(Localized(u8"原色白","White"),1.00f,1.00f,1.00f,true);
              if(ImGui::SliderFloat(Localized(u8"瞳纹大小","Pattern Size"),&workProf.heartSize,0.15f,0.65f,"%.2f")){
                workProf.enabled=true;changed=true;
              }
              if(ImGui::SliderFloat(Localized(u8"瞳纹浓淡","Pattern Opacity"),&workProf.heartMatcapIntensity,0.1f,1.5f,"%.2f")){
                workProf.enabled=true;changed=true;
              }
              if(ImGui::SliderFloat(Localized(u8"水平偏移 (OX)","Offset X (OX)"),&workProf.heartOffsetX,-0.35f,0.35f,"%.3f")){
                workProf.enabled=true;changed=true;
              }
              if(ImGui::SliderFloat(Localized(u8"垂直偏移 (OY)","Offset Y (OY)"),&workProf.heartOffsetY,-0.35f,0.35f,"%.3f")){
                workProf.enabled=true;changed=true;
              }
              if(ImGui::SmallButton(Localized(u8"归零偏移","Reset Offset"))){
                workProf.heartOffsetX=0.f;workProf.heartOffsetY=0.f;workProf.enabled=true;changed=true;
              }
              ImGui::SameLine();
              if(ImGui::Checkbox(Localized(u8"翻转瞳纹上下","Flip Pattern Y"),&workProf.heartFlipY)){
                workProf.enabled=true;changed=true;
              }
            }else{
              if(ImGui::SliderFloat(Localized(u8"MatCap 亮度","MatCap Brightness"),&workProf.heartMatcapIntensity,0.2f,3.0f,"%.2f")){
                workProf.enabled=true;changed=true;
              }
              if(ImGui::SliderFloat(Localized(u8"MatCap 贴合度 (_MatcapNormalScale)","MatCap Fit (_MatcapNormalScale)"),&workProf.heartMatcapNormalScale,0.0f,1.5f,"%.2f")){
                workProf.enabled=true;changed=true;
              }
            }
            if(ImGui::Checkbox(Localized(u8"切换为视角 MatCap 投影 (实验)","Use View MatCap Mode (Optional)"),&workProf.heartEyeUseMatcap)){
              workProf.enabled=true;changed=true;
            }
          }
          ImGui::Separator();
          if(ImGui::Checkbox(Localized(u8"覆写瞳孔高光 (3D高光骨 + Shader)","Override Eye Highlight (3D Bone + Shader)"),&workProf.eyeHighlightOverride)){
            if(workProf.eyeHighlightOverride)workProf.enabled=true;
            changed=true;
          }
          if(workProf.eyeHighlightOverride){
            if(ImGui::SliderFloat(Localized(u8"瞳孔高光 (0=完全失神 / 1=原版 / 2=放大)","Eye Highlight (0=Dead / 1=Native / 2=Big)"),&workProf.eyeHighlightEnable,0.f,2.f,"%.2f")){
              workProf.enabled=true;changed=true;
            }
            if(ImGui::ColorEdit3(Localized(u8"高光染色 (_EyeHighLightColor)","Highlight Tint"),workProf.eyeHighlightTint.data())){
              workProf.enabled=true;changed=true;
            }
          }
          ImGui::Separator();
          if(ImGui::Checkbox(Localized(u8"启用变瞳色 (色相 / 饱和度 / 明度 / 染色)","Enable Eye Color (Hue / Sat / Val / Tint)"),&workProf.eyeTintOverride)){
            if(workProf.eyeTintOverride)workProf.enabled=true;
            changed=true;
          }
          if(workProf.eyeTintOverride){
            float hueDeg=workProf.eyeHue*360.f;
            if(ImGui::SliderFloat(Localized(u8"瞳色色相偏移 (°)","Eye Hue Shift (°)"),&hueDeg,-180.f,180.f,"%.1f")){
              workProf.eyeHue=hueDeg/360.f;workProf.enabled=true;changed=true;
            }
            if(ImGui::SliderFloat(Localized(u8"瞳色饱和度","Eye Saturation"),&workProf.eyeSat,0.f,2.5f,"%.2f")){
              workProf.enabled=true;changed=true;
            }
            if(ImGui::SliderFloat(Localized(u8"瞳色明度","Eye Brightness"),&workProf.eyeVal,0.1f,2.5f,"%.2f")){
              workProf.enabled=true;changed=true;
            }
            if(ImGui::ColorEdit3(Localized(u8"瞳色染色 (乘)","Eye Tint (Mul)"),workProf.eyeTintColor.data())){
              workProf.enabled=true;changed=true;
            }
            if(ImGui::SmallButton(Localized(u8"重置瞳色","Reset Eye Color"))){
              workProf.eyeHue=0.f;workProf.eyeSat=1.f;workProf.eyeVal=1.f;workProf.eyeTintColor={1.f,1.f,1.f};changed=true;
            }
          }
        }
        ImGui::EndTabItem();
      }
      if(ImGui::BeginTabItem(Localized(u8"原生面捕骨 (SkeletalMorph)###face-morph","SkeletalMorph Controls###face-morph"))){
        ImGui::InputTextWithHint("##morph-filter",Localized(u8"筛选通道 (eye / brow / mouth / smile / close)","Filter morph control..."),morphFilter,sizeof(morphFilter));
        ImGui::Checkbox(Localized(u8"仅显示已激活通道","Active Only"),&morphActiveOnly);
        ImGui::SameLine();
        if(ImGui::SmallButton(Localized(u8"清空面捕权重","Clear Morphs"))){workProf.morphWeights.clear();changed=true;}
        const auto filterLow=EiemGlobalMaterials::LowerAscii(morphFilter);
        std::vector<std::string> list;
        std::set<std::string> seen;
        if(activeInfo)for(const auto& n:activeInfo->morphControls)if(seen.insert(n).second)list.push_back(n);
        for(const auto& [n,v]:workProf.morphWeights)if(seen.insert(n).second)list.push_back(n);
        if(list.empty()){
          ImGui::TextDisabled("%s",Localized(u8"暂未捕获到 SkeletalMorphCore 通道（请进入大世界或角色预览后点击扫描）。","No SkeletalMorphCore controls discovered yet."));
        }else if(ImGui::BeginChild("##morph-scroll",ImVec2(0,250),true)){
          for(size_t i=0;i<list.size();++i){
            const auto& name=list[i];
            if(!filterLow.empty()&&EiemGlobalMaterials::LowerAscii(name).find(filterLow)==std::string::npos)continue;
            float val=0.f;
            if(auto it=workProf.morphWeights.find(name);it!=workProf.morphWeights.end())val=it->second;
            if(morphActiveOnly&&std::fabs(val)<=1e-4f)continue;
            ImGui::PushID(int(i));
            if(ImGui::SliderFloat(name.c_str(),&val,-0.5f,2.5f,"%.2f")){
              workProf.enabled=true;
              if(std::fabs(val)<=1e-4f)workProf.morphWeights.erase(name);
              else workProf.morphWeights[name]=val;
              changed=true;
            }
            ImGui::PopID();
          }
          ImGui::EndChild();
        }
        ImGui::EndTabItem();
      }
      if(ImGui::BeginTabItem(Localized(u8"形态键 (BlendShapes)###face-bs","BlendShapes###face-bs"))){
        ImGui::InputTextWithHint("##bs-filter",Localized(u8"筛选 BlendShape 名称","Filter BlendShape..."),shapeFilter,sizeof(shapeFilter));
        ImGui::Checkbox(Localized(u8"仅显示已激活","Active Only"),&shapeActiveOnly);
        ImGui::SameLine();
        if(ImGui::SmallButton(Localized(u8"清空形态键","Clear Shapes"))){workProf.blendShapes.clear();changed=true;}
        const auto filterLow=EiemGlobalMaterials::LowerAscii(shapeFilter);
        std::vector<std::string> list;
        std::set<std::string> seen;
        if(activeInfo)for(const auto& n:activeInfo->blendShapes)if(seen.insert(n).second)list.push_back(n);
        for(const auto& [n,v]:workProf.blendShapes)if(seen.insert(n).second)list.push_back(n);
        if(list.empty()){
          ImGui::TextDisabled("%s",Localized(u8"当前角色网格未包含原生 BlendShape（终末地原版脸主要使用 SkeletalMorph 面捕骨；含形态键的 Mod 脸会在此显示）。","No BlendShapes found on live character meshes."));
        }else if(ImGui::BeginChild("##bs-scroll",ImVec2(0,250),true)){
          for(size_t i=0;i<list.size();++i){
            const auto& name=list[i];
            if(!filterLow.empty()&&EiemGlobalMaterials::LowerAscii(name).find(filterLow)==std::string::npos)continue;
            float val=0.f;
            if(auto it=workProf.blendShapes.find(name);it!=workProf.blendShapes.end())val=it->second;
            if(shapeActiveOnly&&std::fabs(val)<=1e-3f)continue;
            ImGui::PushID(int(i));
            if(ImGui::SliderFloat(name.c_str(),&val,0.f,100.f,"%.1f")){
              workProf.enabled=true;
              if(std::fabs(val)<=1e-3f)workProf.blendShapes.erase(name);
              else workProf.blendShapes[name]=val;
              changed=true;
            }
            ImGui::PopID();
          }
          ImGui::EndChild();
        }
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
    if(profChanged){
      if(selectedFaceTarget.empty())faceCfg.global=std::move(workProf);
      else if(workProf.HasAnyActive())faceCfg.perChar[selectedFaceTarget]=std::move(workProf);
      else faceCfg.perChar.erase(selectedFaceTarget);
    }
    if(topChanged||profChanged)CommitFaceStudio();
  }

  void CommitGlobalAttachments(bool immediateSave=false){
    store.globalAttachments.WriteConfig(attachCfg);
    attachCfgSyncedRev=store.globalAttachments.revision.load(std::memory_order_acquire);
    if(immediateSave){store.globalAttachments.SaveNow();saveAttachAt=0;}
    else saveAttachAt=GetTickCount64()+500;
  }
  void GlobalAttachmentsView(){
    const uint64_t storeRev=store.globalAttachments.revision.load(std::memory_order_acquire);
    if(!attachCfgLoaded||storeRev!=attachCfgSyncedRev){
      attachCfg=store.globalAttachments.ReadConfig();
      attachCfgLoaded=true;
      attachCfgSyncedRev=storeRev;
    }
    auto catalog=store.globalAttachments.ReadCatalog();
    if(catalog&&catalog->alignSeq!=lastSeenAlignSeq){
      lastSeenAlignSeq=catalog->alignSeq;
      if(!catalog->lastAlignMessage.empty()){
        attachNotice=catalog->lastAlignMessage;
        attachNoticeUntil=GetTickCount64()+4000;
      }
    }
    if(!catalog)store.globalAttachments.RequestScan();
    if(!attachTargetAutoPicked&&catalog&&!catalog->detectedCharacters.empty()){
      selectedAttachTarget=catalog->detectedCharacters.front();
      attachTargetAutoPicked=true;
    }
    std::vector<std::string> charList;
    std::set<std::string> charSeen;
    if(catalog)for(const auto& cid:catalog->detectedCharacters)if(!cid.empty()&&charSeen.insert(cid).second)charList.push_back(cid);
    for(const auto& [cid,prof]:attachCfg.perChar)if(!cid.empty()&&charSeen.insert(cid).second)charList.push_back(cid);
    if(!selectedAttachTarget.empty()&&charSeen.insert(selectedAttachTarget).second)charList.push_back(selectedAttachTarget);
    const bool hasLiveTargets=SortStudioTargets(charList,charSeen);

    bool topChanged=false,profChanged=false;
    if(ImGui::Checkbox(Localized(u8"启用跨体型挂饰","Enable Global Attachments"),&attachCfg.masterEnabled))topChanged=true;
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"刷新状态","Refresh"))){
      store.globalAttachments.RequestScan();
      attachNotice=Localized(u8"已刷新角色列表与挂载状态","Refreshed characters and mount status");
      attachNoticeUntil=GetTickCount64()+2000;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"复制 INI","Copy INI"))){
      auto ini=EiemGlobalAttachments::ExportIniRules(attachCfg);
      ImGui::SetClipboardText(ini.c_str());
      attachNotice=Localized(u8"已复制挂饰 INI 规则到剪贴板","Copied attachment INI rules");
      attachNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"清空全部","Clear All"))){
      attachCfg.global=EiemGlobalAttachments::Profile{};
      attachCfg.perChar.clear();
      topChanged=true;
      attachNotice=Localized(u8"已清空所有角色与全局挂饰","Cleared all global and per-character attachments");
      attachNoticeUntil=GetTickCount64()+2500;
    }

    auto targetLabel=[&](const std::string& id)->std::string{
      if(id.empty()){
        std::string s=Localized(u8"全局默认 (所有角色)","Global Default (All Characters)");
        if(attachCfg.global.HasAnyActive())s+=" [*]";
        return s;
      }
      std::string s=std::string(Localized(u8"角色: ","Character: "))+EiemGlobalMaterials::FormatCharacterLabel(id,!english);
      auto it=attachCfg.perChar.find(id);
      if(it!=attachCfg.perChar.end()&&!it->second.rules.empty())s+=" [*]";
      return s;
    };
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Localized(u8"编辑目标","Target"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(265);
    if(ImGui::BeginCombo("##attach-target",StudioTargetText(selectedAttachTarget,targetLabel(selectedAttachTarget)).c_str())){
      for(const auto& cid:charList){
        if(!StudioTargetListed(cid,selectedAttachTarget,hasLiveTargets))continue;
        if(ImGui::Selectable(StudioTargetText(cid,targetLabel(cid)).c_str(),selectedAttachTarget==cid)){
          selectedAttachTarget=cid;attachTargetAutoPicked=true;
        }
      }
      if(!charList.empty())ImGui::Separator();
      if(ImGui::Selectable(targetLabel("").c_str(),selectedAttachTarget.empty())){
        selectedAttachTarget.clear();attachTargetAutoPicked=true;
      }
      ImGui::EndCombo();
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"套用到全局","Apply Global"))){
      if(!selectedAttachTarget.empty()){
        auto it=attachCfg.perChar.find(selectedAttachTarget);
        attachCfg.global=(it!=attachCfg.perChar.end())?it->second:EiemGlobalAttachments::Profile{};
        attachCfg.perChar.clear();
        selectedAttachTarget.clear();
      }else attachCfg.perChar.clear();
      topChanged=true;
      attachNotice=Localized(u8"已套用至全局","Applied to Global");
      attachNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"清空当前","Clear"))){
      if(selectedAttachTarget.empty())attachCfg.global=EiemGlobalAttachments::Profile{};
      else attachCfg.perChar.erase(selectedAttachTarget);
      topChanged=true;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"全部自动对齐","Auto Align All"))){
      store.globalAttachments.RequestAutoAlign(selectedAttachTarget,-1,attachAlignZoneIdx);
      attachNotice=Localized(u8"正在扫描身体网格并自动对齐全部部件...","Scanning body mesh & aligning all parts...");
      attachNoticeUntil=GetTickCount64()+3000;
    }
    DrawStudioLiveToggle(hasLiveTargets);
    static const char* kAlignZonesZh[]={u8"对齐区域: 自动识别",u8"对齐区域: 胯下玩具",u8"对齐区域: 双胸乳钉",u8"对齐区域: 背部翅膀",u8"对齐区域: 颈部项圈",u8"对齐区域: 头部饰品",u8"对齐区域: 四肢环饰"};
    static const char* kAlignZonesEn[]={"Zone: Auto","Zone: Crotch","Zone: Dual Breast","Zone: Back/Wings","Zone: Neck","Zone: Head","Zone: Limb"};
    if(attachAlignZoneIdx<0||attachAlignZoneIdx>=IM_ARRAYSIZE(kAlignZonesZh))attachAlignZoneIdx=0;
    ImGui::SetNextItemWidth(210);
    if(ImGui::BeginCombo("##attach-align-zone",Localized(kAlignZonesZh[attachAlignZoneIdx],kAlignZonesEn[attachAlignZoneIdx]))){
      for(int zi=0;zi<IM_ARRAYSIZE(kAlignZonesZh);++zi){
        if(ImGui::Selectable(Localized(kAlignZonesZh[zi],kAlignZonesEn[zi]),zi==attachAlignZoneIdx))attachAlignZoneIdx=zi;
      }
      ImGui::EndCombo();
    }
    if(catalog){
      ImGui::TextDisabled(Localized(u8"已生效挂载=%zu · 加载中=%zu · 仅支持手动汇入",
        "Live Mounted=%zu · Pending=%zu · Manual Import Only"),
        catalog->activeMounted,catalog->pendingCount);
      if(catalog->failedCount>0&&!catalog->lastError.empty()){
        ImGui::TextColored(StudioText({1.f,0.58f,0.38f,1.f}),Localized(u8"加载失败(%zu): %s","Failed(%zu): %s"),
          catalog->failedCount,catalog->lastError.c_str());
      }
    }
    if(!attachNotice.empty()&&GetTickCount64()<attachNoticeUntil){
      ImGui::TextColored(StudioText({0.45f,0.92f,0.62f,1.f}),"%s",attachNotice.c_str());
    }
    if(!attachCfg.masterEnabled){
      bool anyRules=attachCfg.global.HasAnyActive();
      for(const auto& [cid,prof]:attachCfg.perChar)anyRules=anyRules||prof.HasAnyActive();
      if(anyRules)ImGui::TextColored(StudioText({1.f,0.72f,0.30f,1.f}),"%s",Localized(
        u8"「启用跨体型挂饰」未勾选：下面的挂饰都不会生效","\"Enable Global Attachments\" is off: none of the rules below will mount"));
    }
    ImGui::Separator();

    EiemGlobalAttachments::Profile workProf;
    if(selectedAttachTarget.empty())workProf=attachCfg.global;
    else if(auto it=attachCfg.perChar.find(selectedAttachTarget);it!=attachCfg.perChar.end())workProf=it->second;
    bool& changed=profChanged;

    // Manual import section
    struct BonePreset{const char* path;const char* zh;const char* en;};
    static const BonePreset kCommonBones[]={
      {"**/Bip001_Head",       u8"头顶 (Bip001_Head)",       "Head (Bip001_Head)"},
      {"**/Bip001_Spine2",     u8"背部/胸口 (Bip001_Spine2)","Back/Chest (Bip001_Spine2)"},
      {"**/Bip001_Pelvis",     u8"腰部/骨盆 (Bip001_Pelvis)","Waist/Pelvis (Bip001_Pelvis)"},
      {"**/Bip001_Neck",       u8"颈部 (Bip001_Neck)",       "Neck (Bip001_Neck)"},
      {"**/Bip001_L_Hand",     u8"左手 (Bip001_L_Hand)",     "Left Hand (Bip001_L_Hand)"},
      {"**/Bip001_R_Hand",     u8"右手 (Bip001_R_Hand)",     "Right Hand (Bip001_R_Hand)"},
      {"**/Bip001_L_Clavicle", u8"左肩 (Bip001_L_Clavicle)", "Left Shoulder (Bip001_L_Clavicle)"},
      {"**/Bip001_R_Clavicle", u8"右肩 (Bip001_R_Clavicle)", "Right Shoulder (Bip001_R_Clavicle)"},
      {"**/Bip001",            u8"脚底/根骨 (Bip001)",        "Root (Bip001)"},
    };
    if(quickAttachBoneIdx<0||quickAttachBoneIdx>=IM_ARRAYSIZE(kCommonBones))quickAttachBoneIdx=0;
    ImGui::SetNextItemWidth(250);
    if(ImGui::BeginCombo(Localized(u8"挂点骨骼","Mount Bone"),
        Localized(kCommonBones[quickAttachBoneIdx].zh,kCommonBones[quickAttachBoneIdx].en))){
      for(int i=0;i<IM_ARRAYSIZE(kCommonBones);++i){
        if(ImGui::Selectable(Localized(kCommonBones[i].zh,kCommonBones[i].en),i==quickAttachBoneIdx)){
          quickAttachBoneIdx=i;
        }
      }
      ImGui::EndCombo();
    }

    ImGui::SetNextItemWidth(-128);
    ImGui::InputTextWithHint("##game-prefab-add",
      Localized(u8"手动汇入: mod:<pkg>/<eff> · game:assets/.../*.prefab · part:<pkg>/<Part>","Manual import: mod:<pkg>/<eff> · game:assets/.../*.prefab · part:<pkg>/<Part>"),
      newGamePrefabPath,sizeof(newGamePrefabPath));
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"+ 手动汇入","+ Import"))){
      std::string src=EiemGlobalMaterials::TrimLine(newGamePrefabPath);
      if(!EiemGlobalAttachments::IsValidSource(src)){
        attachNotice=Localized(u8"路径无效：需为 mod:<pkg>/<eff>、game:assets/.../*.prefab 或 part:<pkg>/<Part>","Invalid path: use mod:<pkg>/<eff>, game:assets/.../*.prefab or part:<pkg>/<Part>");
        attachNoticeUntil=GetTickCount64()+3000;
      }else{
        EiemGlobalAttachments::AttachRule r;
        r.enabled=true;
        r.bonePath=kCommonBones[quickAttachBoneIdx].path;
        r.source=std::move(src);
        workProf.rules.push_back(std::move(r));
        newGamePrefabPath[0]='\0';
        changed=true;
        attachNotice=Localized(u8"已手动汇入挂饰规则","Imported attachment rule");
        attachNoticeUntil=GetTickCount64()+2000;
      }
    }

    // EFF-EX: skinned Mod Parts (toys / accessories) bound to the target body's own bones.
    if(ImGui::CollapsingHeader(Localized(u8"从 Mod 部件挂载 (蒙皮配饰)","Mount a Mod Part (skinned accessory)"))){
      ImGui::TextDisabled("%s",Localized(
        u8"部件绑定到目标角色自己的骨骼并沿用 Mod 的形态键动画；位置=身体空间偏移(米)，旋转/缩放以部件中心为轴；骨骼栏位不使用。",
        "Binds to the target's own bones and keeps the Mod's shape-key animation; Pos = body-space offset (m), Rot/Scale pivot on the part centre; Bone is unused."));
      ImGui::SetNextItemWidth(-128);
      ImGui::InputTextWithHint("##part-filter",Localized(u8"筛选: 中文名 / 包名 / 部件名","Filter: label, package, or part"),attachPartFilter,sizeof(attachPartFilter));
      ImGui::SameLine();
      if(ImGui::Button(Localized(u8"刷新部件","Refresh Parts")))store.globalAttachments.RequestScan();
      if(!catalog||catalog->availableParts.empty()){
        ImGui::TextDisabled("%s",Localized(u8"(没有已加载的 Format 3 部件；按「刷新部件」)","(no loaded Format 3 parts; press Refresh Parts)"));
      }else{
        std::string filterLow=EiemGlobalMaterials::LowerAscii(EiemGlobalMaterials::TrimLine(attachPartFilter));
        int shown=0,hidden=0;
        if(ImGui::BeginChild("##part-list",{0,210},true)){
          for(const auto& src:catalog->availableParts){
            auto lblIt=catalog->availablePartLabels.find(src);
            const std::string display=(lblIt!=catalog->availablePartLabels.end()&&!lblIt->second.empty())?lblIt->second:src.substr(5);
            if(!filterLow.empty()&&
               EiemGlobalMaterials::LowerAscii(src).find(filterLow)==std::string::npos&&
               EiemGlobalMaterials::LowerAscii(display).find(filterLow)==std::string::npos)continue;
            if(shown>=80){++hidden;continue;}
            ImGui::PushID(src.c_str());
            if(ImGui::SmallButton("+")){
              EiemGlobalAttachments::AttachRule r;
              r.enabled=true;
              r.bonePath="**/Bip001_Pelvis";
              r.source=src;
              if(lblIt!=catalog->availablePartLabels.end()&&!lblIt->second.empty()){
                const auto sep=lblIt->second.find(" / ");
                r.label=(sep!=std::string::npos&&sep+3<lblIt->second.size())?lblIt->second.substr(sep+3):lblIt->second;
              }
              workProf.rules.push_back(std::move(r));
              changed=true;
              attachNotice=Localized(u8"已加入部件配饰","Added part accessory");
              attachNoticeUntil=GetTickCount64()+2000;
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(display.c_str());
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",src.c_str());
            ImGui::PopID();
            ++shown;
          }
          if(hidden>0)ImGui::TextDisabled(Localized(u8"… 另有 %d 项，请输入筛选","… %d more, type a filter"),hidden);
        }
        ImGui::EndChild();
      }
    }

    ImGui::SeparatorText(Localized(u8"已汇入的骨骼挂饰","Imported Bone Attachments"));
    int removeIdx=-1;
    for(int i=0;i<int(workProf.rules.size());++i){
      auto& r=workProf.rules[size_t(i)];
      ImGui::PushID(i);
      if(ImGui::Checkbox("##en",&r.enabled))changed=true;
      ImGui::SameLine();
      const bool validSrc=EiemGlobalAttachments::IsValidSource(r.source);
      const bool partSrc=EiemGlobalAttachments::IsValidModPartSource(r.source);
      if(!validSrc){
        ImGui::TextColored(StudioText({1.f,0.45f,0.45f,1.f}),Localized(u8"[无效路径] %s","[Invalid] %s"),r.label.empty()?r.source.c_str():r.label.c_str());
      }else{
        ImGui::Text("%s",r.label.empty()?r.source.c_str():r.label.c_str());
      }
      if(partSrc){
        ImGui::SameLine();
        if(ImGui::SmallButton(Localized(u8"自动对齐","Auto Align"))){
          store.globalAttachments.RequestAutoAlign(selectedAttachTarget,i,attachAlignZoneIdx);
          attachNotice=Localized(u8"正在自动对齐...","Auto aligning...");
          attachNoticeUntil=GetTickCount64()+2500;
        }
      }
      ImGui::SameLine();
      if(ImGui::SmallButton(Localized(u8"重置坐标","Reset TRS"))){
        r.position={0.f,0.f,0.f};r.rotation={0.f,0.f,0.f};r.scale={1.f,1.f,1.f};changed=true;
      }
      ImGui::SameLine();
      if(ImGui::SmallButton("X"))removeIdx=i;
      char bBuf[192]={},sBuf[256]={};
      strncpy_s(bBuf,r.bonePath.c_str(),sizeof(bBuf)-1);
      strncpy_s(sBuf,r.source.c_str(),sizeof(sBuf)-1);
      if(ImGui::InputText(Localized(u8"骨骼","Bone"),bBuf,sizeof(bBuf))){r.bonePath=bBuf;changed=true;}
      if(ImGui::InputText(Localized(u8"来源","Source"),sBuf,sizeof(sBuf))){r.source=sBuf;changed=true;}
      const bool isDualBreast=partSrc&&catalog&&catalog->dualBreastParts.count(r.source)!=0;
      if(isDualBreast)ImGui::TextColored(StudioText({0.55f,0.85f,1.f,1.f}),"%s",Localized(
        u8"对称双胸模式：X=左右胸距(对称扩缩)，Y/Z=前后上下，缩放各绕自身乳头中心(不变形)",
        "Symmetric Dual-Breast: X=symmetric spacing, Y/Z=depth/height, Scale pivots per nipple"));
      else if(partSrc)ImGui::TextDisabled("%s",Localized(u8"部件配饰：位置为身体空间偏移(米)，旋转缩放以部件中心为轴",
                                                   "Part accessory: Pos in body space (m), Rot/Scale about the part centre"));
      if(ImGui::DragFloat3(Localized(u8"位置 XYZ","Pos XYZ"),r.position.data(),partSrc?0.001f:0.005f,-5.f,5.f,"%.3f"))changed=true;
      if(ImGui::DragFloat3(Localized(u8"旋转 XYZ (°)","Rot XYZ (°)"),r.rotation.data(),0.5f,-180.f,180.f,"%.1f"))changed=true;
      if(ImGui::Checkbox(Localized(u8"等比缩放","Uniform"),&r.uniformScale))changed=true;
      ImGui::SameLine();
      if(r.uniformScale){
        float sc=r.scale[0];
        ImGui::SetNextItemWidth(-1);
        if(ImGui::DragFloat("##usc",&sc,0.01f,0.05f,10.f,"%.2fx")){r.scale={sc,sc,sc};changed=true;}
      }else{
        ImGui::SetNextItemWidth(-1);
        if(ImGui::DragFloat3("##sc",r.scale.data(),0.01f,0.05f,10.f,"%.2f"))changed=true;
      }
      ImGui::Separator();
      ImGui::PopID();
    }
    if(removeIdx>=0){workProf.rules.erase(workProf.rules.begin()+removeIdx);changed=true;}
    if(profChanged){
      if(selectedAttachTarget.empty())attachCfg.global=std::move(workProf);
      else if(!workProf.rules.empty())attachCfg.perChar[selectedAttachTarget]=std::move(workProf);
      else attachCfg.perChar.erase(selectedAttachTarget);
    }
    if(topChanged||profChanged)CommitGlobalAttachments();
  }
  void CommitPhysicsStudio(bool immediateSave=false){
    store.physicsStudio.WriteConfig(physCfg);
    if(immediateSave){
      store.physicsStudio.SaveNow();
      savePhysicsAt=0;
    }else{
      savePhysicsAt=GetTickCount64()+500;
    }
  }
  void PhysicsStudioView(){
    if(!physCfgLoaded){
      physCfg=store.physicsStudio.ReadConfig();
      physCfgLoaded=true;
    }
    auto bonesCat=store.bodySculpt.ReadCatalog();
    if(!bonesCat)store.bodySculpt.RequestScan();
    if(!physTargetAutoPicked&&bonesCat&&!bonesCat->detectedCharacters.empty()){
      selectedPhysTarget=bonesCat->detectedCharacters.front();
      physTargetAutoPicked=true;
    }
    std::vector<std::string> charList;
    std::set<std::string> charSeen;
    if(bonesCat)for(const auto& id:bonesCat->detectedCharacters)if(!id.empty()&&charSeen.insert(id).second)charList.push_back(id);
    for(const auto& [cid,pr]:physCfg.perChar)if(!cid.empty()&&charSeen.insert(cid).second)charList.push_back(cid);
    if(!selectedPhysTarget.empty()&&charSeen.insert(selectedPhysTarget).second)charList.push_back(selectedPhysTarget);
    const bool hasLiveTargets=SortStudioTargets(charList,charSeen);

    bool topChanged=false,profChanged=false;
    if(ImGui::Checkbox(Localized(u8"启用附加物理总开关（胸摇 / 臀摇 / 走路摇）###phys-master",
                                 "Enable Physics Studio (Chest / Glute / Walk Bounce)###phys-master"),&physCfg.masterEnabled))topChanged=true;

    auto targetLabel=[&](const std::string& id)->std::string {
      if(id.empty()){
        std::string s=Localized(u8"全局默认 (所有角色)","Global Default (All Characters)");
        if(physCfg.global.HasAnyActive())s+=" [*]";
        return s;
      }
      std::string s=std::string(Localized(u8"角色: ","Character: "))+EiemGlobalMaterials::FormatCharacterLabel(id,!english);
      auto it=physCfg.perChar.find(id);
      if(it!=physCfg.perChar.end()&&it->second.HasAnyActive())s+=" [*]";
      return s;
    };
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Localized(u8"编辑目标","Target"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(265);
    if(ImGui::BeginCombo("##phys-target",StudioTargetText(selectedPhysTarget,targetLabel(selectedPhysTarget)).c_str())){
      for(const auto& cid:charList){
        if(!StudioTargetListed(cid,selectedPhysTarget,hasLiveTargets))continue;
        if(ImGui::Selectable(StudioTargetText(cid,targetLabel(cid)).c_str(),selectedPhysTarget==cid)){
          selectedPhysTarget=cid;
          physTargetAutoPicked=true;
        }
      }
      if(!charList.empty())ImGui::Separator();
      if(ImGui::Selectable(targetLabel("").c_str(),selectedPhysTarget.empty())){
        selectedPhysTarget.clear();
        physTargetAutoPicked=true;
      }
      ImGui::EndCombo();
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"套用至全局###phys-apply-global","Apply to Global###phys-apply-global"))){
      if(!selectedPhysTarget.empty()){
        auto it=physCfg.perChar.find(selectedPhysTarget);
        physCfg.global=(it!=physCfg.perChar.end())?it->second:physCfg.global;
        physCfg.perChar.clear();
        selectedPhysTarget.clear();
      }else{
        physCfg.perChar.clear();
      }
      if(physCfg.global.HasAnyActive())physCfg.masterEnabled=true;
      topChanged=true;
      physNotice=Localized(u8"已套用至全局（全角色立即生效）","Applied to Global (all characters updated)");
      physNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"重置当前###phys-reset-cur","Reset Current###phys-reset-cur"))){
      if(selectedPhysTarget.empty())physCfg.global=EiemPhysicsStudio::Profile{};
      else physCfg.perChar.erase(selectedPhysTarget);
      topChanged=true;
      physNotice=Localized(u8"已重置当前目标物理设置","Reset current target physics");
      physNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"全部重置###phys-reset-all","Reset All###phys-reset-all"))){
      physCfg=EiemPhysicsStudio::Config{};
      topChanged=true;
      physNotice=Localized(u8"已重置全部角色与全局物理","Reset all characters and global physics");
      physNoticeUntil=GetTickCount64()+2500;
    }
    DrawStudioLiveToggle(hasLiveTargets);

    EiemPhysicsStudio::Profile workProf;
    if(selectedPhysTarget.empty()){
      workProf=physCfg.global;
    }else{
      auto it=physCfg.perChar.find(selectedPhysTarget);
      workProf=(it!=physCfg.perChar.end())?it->second:physCfg.global;
    }

    const char* targetEnableLbl=selectedPhysTarget.empty()
        ?Localized(u8"全局默认启用物理（对未单独设置的角色生效）###phys-target-en","Enable for Global Default (All Characters)###phys-target-en")
        :Localized(u8"启用当前角色附加物理###phys-target-en","Enable Physics for Current Character###phys-target-en");
    if(ImGui::Checkbox(targetEnableLbl,&workProf.enabled)){
      if(workProf.enabled)physCfg.masterEnabled=true;
      profChanged=true;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"默认推荐###phys-def","Default###phys-def"))){
      workProf.ApplyPreset(EiemPhysicsStudio::PresetDefault());
      profChanged=true;
      physNotice=Localized(u8"已恢复默认物理参数","Restored default physics preset");
      physNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"果冻强摇###phys-jelly","Jelly Preset###phys-jelly"))){
      workProf.ApplyPreset(EiemPhysicsStudio::PresetJelly());
      profChanged=true;
      physNotice=Localized(u8"已套用果冻强摇预设","Applied jelly physics preset");
      physNoticeUntil=GetTickCount64()+2500;
    }
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"轻柔微幅###phys-subtle","Subtle###phys-subtle"))){
      workProf.ApplyPreset(EiemPhysicsStudio::PresetSubtle());
      profChanged=true;
      physNotice=Localized(u8"已套用轻柔微幅预设","Applied subtle physics preset");
      physNoticeUntil=GetTickCount64()+2500;
    }
    if(!physNotice.empty()&&GetTickCount64()<physNoticeUntil){
      ImGui::TextColored(StudioText({0.45f,0.92f,0.62f,1.f}),"%s",physNotice.c_str());
    }
    if(!physCfg.masterEnabled||!workProf.enabled){
      ImGui::TextColored(StudioText({1.0f,0.75f,0.30f,1.f}),"%s",Localized(
          u8"当前目标物理未启用（勾选上方「启用当前角色附加物理」或切至「全局默认」启用）。",
          "Physics is off for the current target (tick Enable above or switch to Global Default)."));
    }
    ImGui::Separator();

    ImGui::BeginDisabled(!physCfg.masterEnabled||!workProf.enabled);
    if(ImGui::BeginTabBar("##physics-studio-tabs")){
      // Tab 1: Chest Secondary Physics
      if(ImGui::BeginTabItem(Localized(u8"胸部物理###phys-chest","Chest Physics###phys-chest"))){
        auto& ch=workProf.chest;
        if(ImGui::Checkbox(Localized(u8"启用胸部附加物理###ch-en","Enable Chest Secondary Physics###ch-en"),&ch.enabled))profChanged=true;
        ImGui::SameLine();
        if(ImGui::SmallButton(Localized(u8"重置胸部###ch-rst","Reset Chest###ch-rst"))){
          ch=EiemPhysicsStudio::ChestPhysics{};profChanged=true;
        }
        ImGui::BeginDisabled(!ch.enabled);
        if(ImGui::SliderFloat(Localized(u8"物理混合权重###ch-blend","Physics Blend###ch-blend"),&ch.blend,0.f,1.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"场景整体惯性###ch-wi","World Inertia###ch-wi"),&ch.worldInertia,0.f,1.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"预览整体惯性###ch-pwi","Preview World Inertia###ch-pwi"),&ch.previewWorldInertia,0.f,1.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"局部惯性###ch-li","Local Inertia###ch-li"),&ch.localInertia,0.f,1.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"整体惯性平滑###ch-wis","World Inertia Smoothing###ch-wis"),&ch.worldInertiaSmoothing,0.f,1.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"阻尼（越低摆动越久）###ch-damp","Damping###ch-damp"),&ch.damping,0.f,1.f,"%.3f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"回弹强度###ch-rest","Restoration###ch-rest"),&ch.restoration,0.f,1.f,"%.3f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"最大摆角（°）###ch-ang","Max Angle (°)###ch-ang"),&ch.maxAngle,0.f,90.f,"%.1f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"重力###ch-grav","Gravity###ch-grav"),&ch.gravity,0.f,5.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"最大位移上限（m）###ch-md","Max Distance (m)###ch-md"),&ch.maxDistance,0.01f,5.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"预览最大位移（m）###ch-pmd","Preview Max Distance (m)###ch-pmd"),&ch.previewMaxDistance,0.01f,5.f,"%.2f"))profChanged=true;
        ImGui::EndDisabled();
        ImGui::EndTabItem();
      }
      // Tab 2: Glute Inertia Physics
      if(ImGui::BeginTabItem(Localized(u8"臀部惯性物理###phys-glute","Glute Inertia###phys-glute"))){
        auto& gl=workProf.glute;
        if(ImGui::Checkbox(Localized(u8"启用臀部惯性物理（臀摇）###gl-en","Enable Glute Inertia Physics###gl-en"),&gl.enabled))profChanged=true;
        ImGui::SameLine();
        if(ImGui::SmallButton(Localized(u8"重置臀摇###gl-rst","Reset Glute###gl-rst"))){
          gl=EiemPhysicsStudio::GlutePhysics{};profChanged=true;
        }
        ImGui::BeginDisabled(!gl.enabled);
        if(ImGui::SliderFloat(Localized(u8"臀摇最大摆角（°）###gl-ang","Glute Max Angle (°)###gl-ang"),&gl.maxAngle,0.f,150.f,"%.1f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"臀摇阻尼（越低越果冻）###gl-damp","Glute Damping###gl-damp"),&gl.damping,0.f,1.f,"%.3f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"臀摇回弹强度###gl-rest","Glute Restoration###gl-rest"),&gl.restoration,0.f,1.f,"%.3f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"臀摇场景惯性（跳跃/走跑滞后）###gl-wi","Glute World Inertia###gl-wi"),&gl.worldInertia,0.f,1.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"臀摇重力###gl-grav","Glute Gravity###gl-grav"),&gl.gravity,0.f,10.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"臀摇混合权重###gl-blend","Glute Blend###gl-blend"),&gl.blend,0.f,1.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"臀摇姿势混合比（越小越偏物理）###gl-pose","Glute Pose Ratio###gl-pose"),&gl.poseRatio,0.f,1.f,"%.3f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"臀摇预览惯性###gl-pwi","Glute Preview Inertia###gl-pwi"),&gl.previewWorldInertia,0.f,1.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"臀摇局部惯性###gl-li","Glute Local Inertia###gl-li"),&gl.localInertia,0.f,1.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"臀摇惯性平滑（越低顿挫越强）###gl-wis","Glute Inertia Smoothing###gl-wis"),&gl.worldInertiaSmoothing,0.f,1.f,"%.3f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"臀摇最大位移上限（m）###gl-md","Glute Max Distance (m)###gl-md"),&gl.maxDistance,0.01f,5.f,"%.2f"))profChanged=true;
        if(ImGui::SliderFloat(Localized(u8"臀摇预览最大位移（m）###gl-pmd","Glute Preview Max Dist (m)###gl-pmd"),&gl.previewMaxDistance,0.01f,5.f,"%.2f"))profChanged=true;
        ImGui::EndDisabled();
        ImGui::EndTabItem();
      }
      // Tab 3: Glute Walk/Run/Sprint Bounce Panel
      if(ImGui::BeginTabItem(Localized(u8"臀部走路摇###phys-bounce","Glute Walk Bounce###phys-bounce"))){
        auto& bn=workProf.bounce;
        if(!workProf.glute.enabled){
          ImGui::TextColored(StudioText({1.0f,0.75f,0.30f,1.f}),"%s",Localized(
              u8"提示：请先在「臀部惯性物理」页启用臀摇，走路摇才会驱动臀部骨骼。",
              "Note: Enable Glute Inertia Physics first for Walk Bounce to drive glute bones."));
        }
        if(ImGui::Checkbox(Localized(u8"启用走跑颤动###bn-en","Enable Walk/Run/Sprint Bounce###bn-en"),&bn.enabled))profChanged=true;
        ImGui::SameLine();
        if(ImGui::SmallButton(Localized(u8"重置走路摇###bn-rst","Reset Bounce###bn-rst"))){
          bn=EiemPhysicsStudio::GluteBounce{};profChanged=true;
        }
        ImGui::BeginDisabled(!bn.enabled||!workProf.glute.enabled);
        auto drawGait=[&](const char* idPfx,EiemPhysicsStudio::BounceGait& g){
          char l1[96],l2[96],l3[96],l4[96],l5[96];
          std::snprintf(l1,sizeof(l1),"%s###%s-freq",Localized(u8"颤动频率（Hz）","Frequency (Hz)"),idPfx);
          std::snprintf(l2,sizeof(l2),"%s###%s-damp",Localized(u8"阻尼","Damping"),idPfx);
          std::snprintf(l3,sizeof(l3),"%s###%s-imp",Localized(u8"冲击强度","Impulse"),idPfx);
          std::snprintf(l4,sizeof(l4),"%s###%s-max",Localized(u8"最大位移（cm）","Max Offset (cm)"),idPfx);
          std::snprintf(l5,sizeof(l5),"%s###%s-step",Localized(u8"基础步频（Hz）","Base Step Hz"),idPfx);
          if(ImGui::SliderFloat(l1,&g.freq,1.f,8.f,"%.2f"))profChanged=true;
          if(ImGui::SliderFloat(l2,&g.damping,0.f,20.f,"%.2f"))profChanged=true;
          if(ImGui::SliderFloat(l3,&g.impulse,0.1f,2.5f,"%.2f"))profChanged=true;
          if(ImGui::SliderFloat(l4,&g.maxOffsetCm,0.f,20.f,"%.1f"))profChanged=true;
          if(ImGui::SliderFloat(l5,&g.stepHz,0.6f,5.f,"%.2f"))profChanged=true;
        };
        if(ImGui::BeginTabBar("##bounce-gait-tabs")){
          if(ImGui::BeginTabItem(Localized(u8"行走###bn-walk","Walk###bn-walk"))){
            drawGait("walk",bn.walk);
            ImGui::EndTabItem();
          }
          if(ImGui::BeginTabItem(Localized(u8"跑步###bn-run","Run###bn-run"))){
            drawGait("run",bn.run);
            ImGui::EndTabItem();
          }
          if(ImGui::BeginTabItem(Localized(u8"冲刺###bn-sprint","Sprint###bn-sprint"))){
            drawGait("sprint",bn.sprint);
            ImGui::EndTabItem();
          }
          if(ImGui::BeginTabItem(Localized(u8"通用速度阈值###bn-common","Thresholds###bn-common"))){
            if(ImGui::SliderFloat(Localized(u8"跑步触发速度（m/s）###bn-run-th","Run Threshold (m/s)###bn-run-th"),&bn.runThreshold,1.f,5.f,"%.2f"))profChanged=true;
            if(ImGui::SliderFloat(Localized(u8"冲刺触发速度（m/s）###bn-spr-th","Sprint Threshold (m/s)###bn-spr-th"),&bn.sprintThreshold,2.f,8.f,"%.2f"))profChanged=true;
            if(ImGui::SliderFloat(Localized(u8"站立收敛速度###bn-idle","Idle Decay Speed###bn-idle"),&bn.idleDecay,1.f,30.f,"%.2f"))profChanged=true;
            ImGui::EndTabItem();
          }
          ImGui::EndTabBar();
        }
        ImGui::EndDisabled();
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
    ImGui::EndDisabled();
    ImGui::Separator();
    ImGui::TextDisabled("%s",Localized(
        u8"自动保存至 plugin/eff_physics_studio.ini；已内置接管 Secondary-Physics 与 GluteBouncePanel，无需外挂逻辑 Mod。",
        "Auto-saved to plugin/eff_physics_studio.ini; built-in replacement for Secondary-Physics & GluteBouncePanel."));

    if(profChanged){
      if(selectedPhysTarget.empty()){
        physCfg.global=std::move(workProf);
      }else if(workProf==physCfg.global){
        physCfg.perChar.erase(selectedPhysTarget);
      }else{
        physCfg.perChar[selectedPhysTarget]=std::move(workProf);
      }
    }

    static bool pendingPhysCommit=false;
    static ULONGLONG lastPhysCommitTick=0;
    if(topChanged||profChanged)pendingPhysCommit=true;
    if(pendingPhysCommit){
      const ULONGLONG nowTick=GetTickCount64();
      const bool dragging=ImGui::IsAnyItemActive()&&ImGui::IsMouseDown(0);
      if(!dragging||(nowTick-lastPhysCommitTick)>=60){
        CommitPhysicsStudio();
        pendingPhysCommit=false;
        lastPhysCommitTick=nowTick;
      }
    }
  }
  void DrawHeaderBar() {
    using namespace EiemPanelWidgets;
    const auto& style=ImGui::GetStyle();
    const float btnH=ImGui::GetFrameHeight();
    headerHeightPx=std::max(38.f,btnH+16.f);
    // Keep header telemetry fresh whenever sampling is active; clear when idle so stale FPS never freezes.
    perfView=(store.perfSampleLevel.load(std::memory_order_relaxed)!=0)?store.ReadPerf():nullptr;

    ImGui::SetNextWindowPos({0.f,0.f});
    ImGui::SetNextWindowSize({float(width),headerHeightPx});
    ImGui::SetNextWindowBgAlpha(1.f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg,palette.headerBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0.f,0.f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0.f);
    ImGui::Begin("##eff_header_bar",nullptr,
        ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|
        ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse|ImGuiWindowFlags_NoFocusOnAppearing);
    auto* dl=ImGui::GetWindowDrawList();
    dl->AddRectFilled({0.f,0.f},{float(width),headerHeightPx},U32(palette.headerBg));
    dl->AddLine({0.f,headerHeightPx-1.f},{float(width),headerHeightPx-1.f},U32(palette.border),1.f);
    // Subtle top accent hairline
    dl->AddRectFilled({0.f,0.f},{float(width),2.f},U32(WithAlpha(palette.accent,0.72f)));

    const float padX=style.WindowPadding.x;
    const float yCenter=(headerHeightPx-btnH)*0.5f;

    // Right compact glass toolbar — dynamically drop optional pills based on actual scaled widths
    const bool hiddenNow=store.modsHidden.load(std::memory_order_relaxed);
    const bool abActive=ComparisonLocked();
    const char* f10Lbl="F10";
    const char* f11Lbl=hiddenNow?Localized(u8"恢复##f11","Show##f11"):Localized(u8"隐藏##f11","Hide##f11");
    const char* layoutLbl=(width>=940)?Localized(u8"单栏##lay","1-Col##lay"):Localized(u8"双栏##lay","2-Col##lay");
    const char* langLbl=english?u8"简###lang":traditional?"EN###lang":u8"繁###lang"; // names the next one
    const char* themeLbl=(themeMode==EiemPanelTheme::Mode::Dark)?Localized(u8"浅","L"):Localized(u8"暗","D");
    const char* hudLbl="HUD";
    const char* uiLbl=showGameUi?Localized(u8"返回###game_ui","Back###game_ui"):Localized(u8"游戏 UI###game_ui","Game UI###game_ui");
    const char* perfLbl=showPerf?Localized(u8"返回###perf","Back###perf"):Localized(u8"性能###perf","Perf###perf");
    const char* settingsLbl=showSettings?Localized(u8"返回###settings","Back###settings")
                                        :Localized(u8"设置###settings","Settings###settings");
    const char* closeLbl="X##close_panel";

    const float sp=6.f;
    auto btnW=[&](const char* lbl){return ImGui::CalcTextSize(lbl,nullptr,true).x+2.f*style.FramePadding.x;};
    const float coreRightW=btnW(uiLbl)+sp+btnW(perfLbl)+sp+btnW(settingsLbl)+sp+btnW(closeLbl);
    const float extrasW=btnW(layoutLbl)+sp+btnW(langLbl)+sp+btnW(themeLbl)+sp+btnW(hudLbl)+sp;
    const float fkeysW=btnW(f10Lbl)+sp+btnW(f11Lbl)+sp;
    const float brandMinW=ImGui::CalcTextSize(u8"◆ EFF-EX").x+16.f;

    bool showExtras=(padX+brandMinW+extrasW+coreRightW+padX<=float(width));
    bool showQuickFKeys=showExtras&&(padX+brandMinW+fkeysW+extrasW+coreRightW+padX<=float(width));
    float totalRightW=coreRightW+(showExtras?extrasW:0.f)+(showQuickFKeys?fkeysW:0.f);

    const float startX=std::max(padX+brandMinW,float(width)-padX-totalRightW);
    headerControlsLeftX=startX-6.f;

    // Left brand + status pills (clipped strictly before toolbar startX)
    const float leftClipR=std::max(padX+40.f,headerControlsLeftX-4.f);
    ImGui::PushClipRect({0.f,0.f},{leftClipR,headerHeightPx},true);
    ImGui::SetCursorPos({padX,(headerHeightPx-ImGui::GetTextLineHeight())*0.5f});
    ImGui::TextColored(palette.accent,"%s",u8"◆ EFF-EX");
    const float afterBrandX=ImGui::GetItemRectMax().x;
    if(afterBrandX+48.f<leftClipR){
      ImGui::SameLine(0.f,6.f);
      ImGui::TextColored(palette.textMuted,"v%s",EFF_EX_VERSION);
    }
    if(hiddenNow&&ImGui::GetItemRectMax().x+90.f<leftClipR){
      ImGui::SameLine(0.f,8.f);
      ImGui::SetCursorPosY((headerHeightPx-(ImGui::GetTextLineHeight()+4.f))*0.5f);
      DrawPillBadge(Localized(u8"F11 已隐藏","Hidden (F11)"),palette.warnSoft,palette.warn);
    }else if(perfView&&perfView->currentFps>1.f&&ImGui::GetItemRectMax().x+135.f<leftClipR){
      char miniStat[48];
      std::snprintf(miniStat,sizeof(miniStat),"%.0f FPS · %.2fms",perfView->currentFps,perfView->effAvgMs);
      ImGui::SameLine(0.f,8.f);
      ImGui::SetCursorPosY((headerHeightPx-(ImGui::GetTextLineHeight()+4.f))*0.5f);
      const ImVec4 sc=EiemPanelPerfView::VerdictColor(perfView->verdict,palette);
      DrawPillBadge(miniStat,EiemPanelPerfView::VerdictSoftBg(perfView->verdict,palette),sc);
    }
    ImGui::PopClipRect();

    ImGui::SetCursorPos({startX,yCenter});

    if(showQuickFKeys){
      ImGui::BeginDisabled(abActive);
      if(DrawNavPill(f10Lbl,false,palette))SubmitGlobalAction(Action::TriggerReload);
      Item(Action::TriggerReload,"header");
      if(TooltipHovered())WrappedTooltip(Localized(u8"热重载全部 Mod 配置与资源 (等同 F10)","Hot-reload all Mod configs & assets (F10)"));
      ImGui::SameLine(0.f,sp);

      if(DrawNavPill(f11Lbl,hiddenNow,palette))SubmitGlobalAction(Action::TriggerToggleMods);
      Item(Action::TriggerToggleMods,"header");
      if(TooltipHovered())WrappedTooltip(Localized(u8"F11 隐藏 Mod 并恢复游戏原生 LOD，再按一次恢复 Mod 和 LOD 设置。","F11 hides Mods and restores native LOD. Press again to restore Mods and your LOD settings."));
      ImGui::EndDisabled();
      ImGui::SameLine(0.f,sp);
    }

    if(showExtras){
      if(DrawNavPill(layoutLbl,width>=940,palette))ToggleWideCompactLayout();
      if(TooltipHovered())WrappedTooltip(Localized(u8"一键切换宽屏双栏侧栏 (980×680) / 紧凑单栏 (640×640)",
                                                   "Toggle 2-column wide layout (980x680) / compact layout (640x640)"));
      ImGui::SameLine(0.f,sp);

      if(DrawNavPill(langLbl,false,palette)){
        SetLanguage(english?Language::Simplified:traditional?Language::English:Language::Traditional);
        saveLayoutAt=GetTickCount64()+300;
      }
      Item(Action::BrowseCharacter,"header","language");
      if(TooltipHovered())WrappedTooltip(Localized(u8"切换界面语言 (简 / 繁 / EN)","Switch language (Simplified / Traditional / EN)"));
      ImGui::SameLine(0.f,sp);

      if(DrawNavPill(themeLbl,false,palette)){
        themeMode=(themeMode==EiemPanelTheme::Mode::Dark)?EiemPanelTheme::Mode::Light:EiemPanelTheme::Mode::Dark;
        themeDirty=true;saveLayoutAt=GetTickCount64()+300;
      }
      if(TooltipHovered())WrappedTooltip(Localized(u8"切换曜石深色 / 磨砂浅色主题","Toggle Obsidian Dark / Frosted Light theme"));
      ImGui::SameLine(0.f,sp);

      if(DrawNavPill(hudLbl,miniHudEnabled,palette)){
        miniHudEnabled=!miniHudEnabled;
        store.miniHudEnabled.store(miniHudEnabled,std::memory_order_relaxed);
        saveLayoutAt=GetTickCount64()+300;
      }
      if(TooltipHovered())WrappedTooltip(Localized(u8"开关角落轻量性能浮窗 (Mini Perf HUD)","Toggle corner Mini Perf HUD overlay"));
      ImGui::SameLine(0.f,sp);
    }

    if(DrawNavPill(uiLbl,showGameUi,palette)){
      showGameUi=!showGameUi;
      if(showGameUi){showPerf=showSettings=false;store.gameUi.Refresh();}
    }
    Item(Action::BrowseCharacter,"game-ui");
    if(TooltipHovered())WrappedTooltip(Localized(u8"隐藏 UID、选择游戏 UI 图层或隐藏全部","Mask UID, individual layers or all game UI"));
    ImGui::SameLine(0.f,sp);

    if(DrawNavPill(perfLbl,showPerf,palette)){
      showPerf=!showPerf;
      if(showPerf)showSettings=showGameUi=false;
    }
    Item(Action::BrowseCharacter,"perf");
    if(TooltipHovered())WrappedTooltip(Localized(u8"性能诊断（帧时曲线 / F11 对照 / Mod 排行 / 泄漏检测）",
                                                 "Performance (frametime graph / F11 A/B test / Mod ledger)"));
    ImGui::SameLine(0.f,sp);

    if(DrawNavPill(settingsLbl,showSettings,palette)){
      showSettings=!showSettings;
      if(showSettings)showPerf=showGameUi=false;
      saveLayoutAt=GetTickCount64()+500;
    }
    Item(Action::BrowseCharacter,"settings");
    ImGui::SameLine(0.f,sp);

    if(DrawDangerButton(closeLbl,palette)){
      store.Close();StopHold();
    }
    if(TooltipHovered())WrappedTooltip(Localized(u8"关闭控制面板 (Ins / Esc)","Close panel (Ins / Esc)"));

    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
  }
  void ExportPerfReportOnUiThread(const EiemPerf::PerfSnapshot& snap) {
    try{
      std::filesystem::path dir=!store.logDirectory.empty()
          ?std::filesystem::u8path(store.logDirectory)
          :(!store.guiSettingsPath.empty()?store.guiSettingsPath.parent_path():std::filesystem::current_path());
      SYSTEMTIME lt{};
      GetLocalTime(&lt);
      char stamp[64];
      std::snprintf(stamp,sizeof(stamp),"eff_perf_report_%04u%02u%02u_%02u%02u%02u",
                    lt.wYear,lt.wMonth,lt.wDay,lt.wHour,lt.wMinute,lt.wSecond);
      const auto txtPath=dir/(std::string(stamp)+".txt");
      const auto jsonPath=dir/(std::string(stamp)+".json");
      EiemFileIo::WriteTextAtomic(txtPath,EiemPerf::FormatReportText(snap,EIEM_VERSION));
      EiemFileIo::WriteTextAtomic(jsonPath,EiemPerf::FormatReportJson(snap,EIEM_VERSION));
      perfUi.lastExportPath=txtPath.u8string();
      perfUi.lastExportError.clear();
      store.Report("stage=perf-export txt="+perfUi.lastExportPath);
    }catch(const std::exception& e){
      perfUi.lastExportPath.clear();
      perfUi.lastExportError=e.what();
    }
  }
  void DrawGameUi() {
    auto& channel=store.gameUi;
    auto options=channel.Read();
    auto report=channel.View();
    ImGui::TextColored(palette.accent,"%s",Localized(u8"游戏 UI  ·  图层管理","Game UI  /  Layers"));
    const char* refresh=Localized(u8"刷新图层","Refresh");
    FlowSameLine(CalcButtonWidth(refresh));
    if(ImGui::Button(refresh))channel.Refresh();
    Item(Action::BrowseCharacter,"game-ui","refresh");
    if(ImGui::Checkbox(Localized(u8"隐藏 UID","Hide UID"),&options.hideUid)){
      channel.Write(options);
      if(rememberUid)saveLayoutAt=GetTickCount64()+300;
    }
    Item(Action::BrowseCharacter,"game-ui","uid");
    if(report&&report->ready&&report->uidFound){
      ImGui::SameLine();
      ImGui::TextDisabled(Localized(u8"已遮挡 %zu / %zu","Masked %zu / %zu"),report->uidMasked,report->uidFound);
    }
    ImGui::Indent();
    if(ImGui::Checkbox(Localized(u8"记住我的选择（重启游戏后沿用）","Remember my choice (after restarting the game)"),&rememberUid))
      saveLayoutAt=GetTickCount64()+300;
    Item(Action::BrowseCharacter,"game-ui","uid-remember");
    ImGui::Unindent();
    if(report&&report->ready&&!report->uidFound&&options.hideUid)
      ImGui::TextWrapped("%s",Localized(u8"尚未识别 UID，请在截图前确认画面。","UID not detected. Check the screen before capture."));
    if(ImGui::Checkbox(Localized(u8"隐藏全部游戏 UI","Hide all game UI"),&options.hideAll))channel.Write(options);
    Item(Action::BrowseCharacter,"game-ui","all");
    const char* reset=Localized(u8"恢复各层","Restore layers");
    FlowSameLine(CalcButtonWidth(reset));
    if(ImGui::Button(reset)){options.RestoreLayers();channel.Write(options);}
    Item(Action::BrowseCharacter,"game-ui","restore");
    ImGui::TextWrapped("%s",Localized(
      u8"仅改变显示，不拦截游戏输入。恢复各层不会改变 UID 开关。关闭全部隐藏后，保留单层选择。",
      "Visual only. Game input stays active. Restore layers keeps the UID setting. Turning off Hide all preserves your selection."));
    ImGui::Separator();
    if(!report){ImGui::TextDisabled("%s",Localized(u8"正在读取游戏图层...","Reading game layers..."));return;}
    if(!report->ready){
      ImGui::TextWrapped("%s",Localized(u8"此版本未找到所需的游戏 UI 接口，未应用隐藏。","Game UI access unavailable. No masks applied."));
      return;
    }
    if(report->errors)
      ImGui::TextWrapped(Localized(u8"%zu 项读取或隐藏失败，请刷新后确认。","%zu items could not be read or masked. Refresh to check."),report->errors);
    ImGui::TextDisabled(Localized(u8"活动图层 %zu  /  单独隐藏 %zu","Active layers %zu  /  Selected %zu"),report->layers.size(),options.layers.size());
    ImGui::SetNextItemWidth(-1.f);
    ImGui::InputTextWithHint("##game_ui_filter",Localized(u8"搜索画布或层级路径...","Filter by canvas or path..."),gameUiFilter,sizeof(gameUiFilter));
    const auto filter=EiemGameUi::Lower(gameUiFilter);
    std::vector<const EiemGameUi::Layer*> visible;
    for(const auto& row:report->layers)
      if(filter.empty()||EiemGameUi::Lower(row.path).find(filter)!=std::string::npos)visible.push_back(&row);
    if(visible.empty()){
      ImGui::TextWrapped("%s",Localized(u8"没有匹配的活动图层。","No matching active layers."));
      return;
    }
    const float h=std::max(ImGui::GetFrameHeight()*3.f,ImGui::GetContentRegionAvail().y);
    if(ImGui::BeginTable("##game_ui_layers",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|
                         ImGuiTableFlags_ScrollY|ImGuiTableFlags_SizingStretchProp,{0.f,h})){
      ImGui::TableSetupScrollFreeze(0,1);
      ImGui::TableSetupColumn(Localized(u8"隐藏","Hide"),ImGuiTableColumnFlags_WidthFixed,ImGui::GetFontSize()*3.f);
      ImGui::TableSetupColumn(Localized(u8"层级","Hierarchy"),ImGuiTableColumnFlags_WidthStretch);
      ImGui::TableSetupColumn(Localized(u8"顺序","Order"),ImGuiTableColumnFlags_WidthFixed,ImGui::GetFontSize()*3.7f);
      ImGui::TableHeadersRow();
      ImGuiListClipper clip;
      clip.Begin(int(visible.size()));
      while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i){
        const auto& row=*visible[i];
        const auto id=std::to_string(row.key);
        ImGui::PushID(id.c_str());
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        bool checked=options.layers.count(row.key)!=0;
        if(ImGui::Checkbox("##hide_layer",&checked)){
          if(checked)options.layers.insert(row.key);else options.layers.erase(row.key);
          channel.Write(options);
        }
        Item(Action::BrowseCharacter,"game-ui-layer",id);
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        const auto leaf=row.path.rfind(" / ");
        auto name=leaf==std::string::npos?row.path:row.path.substr(leaf+3);
        if(leaf!=std::string::npos){
          const auto parent=row.path.substr(0,leaf);
          const auto start=parent.rfind(" / ");
          name+="  /  "+(start==std::string::npos?parent:parent.substr(start+3));
        }
        const char* type=row.uid?"UID":(row.canvas?Localized(u8"画布","Canvas"):Localized(u8"分组","Group"));
        ImGui::TextColored(row.masked?palette.accent:palette.textMuted,"[%s] %s",type,name.c_str());
        if(TooltipHovered())WrappedTooltip(row.path.c_str());
        ImGui::TableNextColumn();
        ImGui::Text("%d",row.order);
        ImGui::PopID();
      }
      ImGui::EndTable();
    }
  }
  void DrawPerfPage() {
    perfView=store.ReadPerf();
    EiemPanelPerfView::Callbacks cb;
    cb.sendPerfAction=[&](Action act){SubmitGlobalAction(act);};
#ifdef EIEM_PANEL_TEST
    cb.testAction=[&](Action act){Item(act,"perf");};
#endif
    cb.exportReport=[&](const EiemPerf::PerfSnapshot& snap){
      ExportPerfReportOnUiThread(snap);
    };
    cb.locateMod=[&](const std::string& charGroup,const std::string& modId){
      showPerf=false;showSettings=false;studioPage=StudioPage::Mods;
      parameterPackage=modId;
      if(!view||!view->characters)return;
      std::string target=charGroup;
      if(target.empty()||!view->characters->count(target)){
        for(const auto& [gid,grp]:*view->characters){
          for(const auto& m:grp.members){
            if(view->graph&&m.package<view->graph->size()&&view->graph->at(m.package).id==modId){
              target=gid;break;
            }
          }
          if(!target.empty()&&view->characters->count(target))break;
        }
      }
      if(!target.empty()&&view->characters->count(target)){
        StopHold();restoreCharacter=false;
        Send(Action::BrowseCharacter,{},target);
      }
    };
    cb.disableCharAppearance=[&](const std::string& charGroup){
      if(!charGroup.empty()&&store.requestAppearance&&!store.modsHidden.load()){
        Send(Action::Appearance,{},charGroup,0);
      }
    };
    cb.soloModAppearance=[&](const std::string& charGroup,const std::string& modId){
      if(!charGroup.empty()&&!modId.empty()&&store.requestAppearance&&!store.modsHidden.load()){
        Send(Action::Appearance,modId,charGroup,0);
      }
    };
    cb.restoreCharAppearance=[&](const std::string& charGroup){
      if(!charGroup.empty()&&store.requestAppearance&&!store.modsHidden.load()){
        Send(Action::Appearance,{},charGroup,1);
      }
    };
    cb.setMiniHud=[&](bool on){
      miniHudEnabled=on;
      store.miniHudEnabled.store(on,std::memory_order_relaxed);
      saveLayoutAt=GetTickCount64()+300;
    };
    EiemPanelPerfView::DrawPerfDashboard(perfView.get(),palette,perfUi,cb,english,
                                         miniHudEnabled,bool(store.requestAppearance));
  }
  void Draw() {
#ifdef EIEM_PANEL_TEST
    testItems.clear();
#endif
    DrawHeaderBar();
    const float bodyH=std::max(1.f,float(height)-headerHeightPx);
    ImGui::SetNextWindowPos({0.f,headerHeightPx});ImGui::SetNextWindowSize({float(width),bodyH});
    ImGui::SetNextWindowBgAlpha(1.f);
    ImGui::Begin("EFF controls",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
    DrawStudioNav();
    std::pair<std::string,std::string> nextHold;
    store.gameUi.inspecting.store(showGameUi,std::memory_order_relaxed);
    if(showGameUi)DrawGameUi();
    else if(showSettings)Settings();
    else if(showPerf)DrawPerfPage();
    else if(studioPage==StudioPage::Materials)GlobalMaterialsView();
    else if(studioPage==StudioPage::Tattoo)WombTattooView();
    else if(studioPage==StudioPage::Body)BodySculptView();
    else if(studioPage==StudioPage::Face)FaceStudioView();
    else if(studioPage==StudioPage::Attach)GlobalAttachmentsView();
    else if(studioPage==StudioPage::Physics)PhysicsStudioView();
    else if(view&&view->characters&&!view->characters->empty()){
      const auto& groups=*view->characters;
      const auto& character=view->character;
      if(restoreCharacter){
        if(!groups.count(savedCharacter)||character==savedCharacter)restoreCharacter=false;
        else if(GetTickCount64()>=nextCharacterRestoreAt){
          Send(Action::BrowseCharacter,{},savedCharacter);
          nextCharacterRestoreAt=GetTickCount64()+500;
        }
      }
      if(!restoreCharacter&&savedCharacter!=character){savedCharacter=character;saveLayoutAt=GetTickCount64()+500;}
      using Cat=EiemCharacterMods::Category;
      constexpr Cat kCatOrder[]={Cat::Characters,Cat::Weapons,Cat::Actions,Cat::Effects,Cat::Functions,Cat::Other};
      std::map<Cat,std::vector<std::string>> byCat;
      for(const auto& [id,g]:groups)byCat[EiemCharacterMods::CategoryOf(id)].push_back(id);
      const Cat currentCat=EiemCharacterMods::CategoryOf(character);
      lastGroupByCategory[currentCat]=character;

      // Top-level 6-category pill navigation bar (only non-empty categories shown).
      if(byCat.size()>1){
        bool firstCat=true;
        for(Cat cat:kCatOrder){
          auto cIt=byCat.find(cat);
          if(cIt==byCat.end()||cIt->second.empty())continue;
          size_t count=cIt->second.size();
          if(cat==Cat::Actions||cat==Cat::Effects||cat==Cat::Functions)
            count=groups.at(cIt->second.front()).members.size();
          char btnLbl[96];
          std::snprintf(btnLbl,sizeof(btnLbl),"%s (%zu)##cat_%d",
                        EiemCharacterMods::CategoryLabel(cat,english),count,int(cat));
          if(!firstCat)FlowSameLine(CalcButtonWidth(btnLbl));
          firstCat=false;
          const bool selected=(cat==currentCat);
          if(EiemPanelWidgets::DrawNavPill(btnLbl,selected,palette)&&!selected){
            std::string nextId;
            if(auto lastIt=lastGroupByCategory.find(cat);lastIt!=lastGroupByCategory.end()&&groups.count(lastIt->second))
              nextId=lastIt->second;
            if(nextId.empty()&&cat==Cat::Characters){
              for(const auto& cid:cIt->second)if(IsCharacterLive(cid)){nextId=cid;break;}
            }
            if(nextId.empty())nextId=cIt->second.front();
            scopeFilter[0]='\0';
            StopHold();restoreCharacter=false;Send(Action::BrowseCharacter,{},nextId);
          }
          Item(Action::BrowseCharacter,"cat",std::to_string(int(cat)));
        }
        ImGui::Separator();
      }

      const bool singleBucketCat=(currentCat==Cat::Actions||currentCat==Cat::Effects||currentCat==Cat::Functions);
      const bool useWideSplit=!singleBucketCat&&width>=940;
      const float sidebarW=236.f, splitGap=12.f;
      const float splitTopY=ImGui::GetCursorPosY();

      auto drawBatchCharButtons=[&](bool compactSidebar){
        if(currentCat!=Cat::Characters)return;
        const auto appChoices=store.Appearance();
        size_t totalCharApp=0,disabledCharApp=0;
        for(const auto& [cid,cg]:groups){
          if(!EiemCharacterMods::IsCharacterOrNpcGroup(cid))continue;
          const bool hasBase=std::any_of(cg.members.begin(),cg.members.end(),
              [](const EiemCharacterMods::Member& m){return m.appearance;});
          if(!hasBase)continue;
          ++totalCharApp;
          if(appChoices){
            if(auto it=appChoices->find(cid);it!=appChoices->end()&&it->second.empty())
              ++disabledCharApp;
          }
        }
        if(totalCharApp==0)return;
        const auto appStatus=store.appearanceStatus.load();
        const bool busy=(appStatus==AppearanceStatus::Pending||!store.requestAllCharactersAppearance||store.modsHidden.load());
        ImGui::BeginDisabled(busy);
        if(disabledCharApp<totalCharApp){
          const char* offLbl=Localized(u8"关闭所有角色 Mod","Disable All Character Mods");
          if(!compactSidebar)FlowSameLine(CalcButtonWidth(offLbl,true));
          ImGui::PushStyleColor(ImGuiCol_Button,palette.btnDangerBg);
          ImGui::PushStyleColor(ImGuiCol_ButtonHovered,palette.btnDangerHover);
          if(compactSidebar?ImGui::Button(offLbl,{-1,0}):ImGui::SmallButton(offLbl))
            Send(Action::AppearanceAllCharacters,{},{},0);
          ImGui::PopStyleColor(2);
          Item(Action::AppearanceAllCharacters,"","disable_all_characters");
          if(TooltipHovered())WrappedTooltip(Localized(
              u8"一键将所有角色（含 NPC）恢复原版外观（仅关闭角色与 NPC 外观 Mod，不影响动作、武器、特效与全局功能 Mod），并保存至 eff_appearance.ini。",
              "Switch every character and NPC to Original appearance in one click (character/NPC skin Mods only; keeps Actions, Weapons, Effects & Global Functions)."));
        }
        if(disabledCharApp>0){
          const char* onLbl=Localized(u8"恢复角色 Mod","Restore Character Mods");
          if(!compactSidebar)FlowSameLine(CalcButtonWidth(onLbl,true));
          ImGui::PushStyleColor(ImGuiCol_Button,EiemPanelTheme::WithAlpha(palette.good,0.82f));
          ImGui::PushStyleColor(ImGuiCol_ButtonHovered,palette.good);
          if(compactSidebar?ImGui::Button(onLbl,{-1,0}):ImGui::SmallButton(onLbl))
            Send(Action::AppearanceAllCharacters,{},{},1);
          ImGui::PopStyleColor(2);
          Item(Action::AppearanceAllCharacters,"","restore_all_characters");
          if(TooltipHovered())WrappedTooltip(Localized(
              u8"恢复已关闭的角色与 NPC 外观 Mod（优先恢复关闭前各角色所选的外观）。",
              "Restore disabled character and NPC appearance Mods (restores previous per-character selections when available)."));
        }
        ImGui::EndDisabled();
        if(disabledCharApp>0){
          char stBuf[96];
          std::snprintf(stBuf,sizeof(stBuf),
                        Localized(u8"已关闭 %zu/%zu 个角色外观 Mod","%zu/%zu character Mods disabled"),
                        disabledCharApp,totalCharApp);
          TextDisabledWrapped(stBuf);
        }
      };

      if(!singleBucketCat){
        const auto& catIds=byCat[currentCat];
        const bool hasLiveChars=(currentCat==Cat::Characters)&&std::any_of(catIds.begin(),catIds.end(),
            [&](const std::string& id){return IsCharacterLive(id);});
        std::vector<std::string> sortedIds=catIds;
        std::stable_sort(sortedIds.begin(),sortedIds.end(),[&](const std::string& a,const std::string& b){
          const bool la=IsCharacterLive(a),lb=IsCharacterLive(b);
          if(la!=lb)return la>lb;
          return GroupDisplayLabel(a)<GroupDisplayLabel(b);
        });
        const char* scopeTitle=currentCat==Cat::Characters?Localized(u8"角色列表","Characters")
            :currentCat==Cat::Weapons?Localized(u8"武器列表","Weapons")
            :Localized(u8"目标列表","Targets");

        if(useWideSplit){
          const float sideH=std::max(180.f,ImGui::GetContentRegionAvail().y);
          ImGui::PushStyleColor(ImGuiCol_ChildBg,palette.sidebarBg);
          ImGui::PushStyleColor(ImGuiCol_Border,palette.borderSubtle);
          ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,10.f);
          ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{10.f,10.f});
          if(ImGui::BeginChild("##eff_sidebar",{sidebarW,sideH},ImGuiChildFlags_Borders)){
            ImGui::TextColored(palette.accent,"%s (%zu)",scopeTitle,sortedIds.size());
            Item(Action::BrowseCharacter,"");
            const bool hasSearch=scopeFilter[0]!='\0';
            const float clearW=hasSearch?(CalcButtonWidth("X",true)+ImGui::GetStyle().ItemSpacing.x):0.f;
            ImGui::SetNextItemWidth(std::max(80.f,ImGui::GetContentRegionAvail().x-clearW));
            ImGui::InputTextWithHint("##scope_filter",
                Localized(u8"搜索角色 / 代号 / Mod...","Search name / ID / Mod..."),
                scopeFilter,sizeof(scopeFilter));
            if(hasSearch){ImGui::SameLine();if(ImGui::SmallButton("X##scope_clr"))scopeFilter[0]='\0';}
            if(hasLiveChars)CheckboxWrapped("only_live",Localized(u8"★ 仅看在场角色","★ In-Scene Only"),&onlyLiveCharacters);
            drawBatchCharButtons(true);
            ImGui::Separator();

            size_t shownItems=0;
            for(const auto& id:sortedIds){
              const bool isLive=IsCharacterLive(id);
              if(onlyLiveCharacters&&hasLiveChars&&!isLive&&id!=character)continue;
              const std::string disp=GroupDisplayLabel(id);
              if(scopeFilter[0]!='\0'){
                bool match=ContainsInsensitive(disp,scopeFilter)||ContainsInsensitive(id,scopeFilter);
                if(!match){
                  for(const auto& m:groups.at(id).members){
                    if(ContainsInsensitive(Label(view->graph->at(m.package)),scopeFilter)){match=true;break;}
                  }
                }
                if(!match)continue;
              }
              ++shownItems;
              ImGui::PushID(id.c_str());
              const bool sel=(id==character);
              const size_t cnt=groups.at(id).members.size();
              const float rowH=std::max(28.f,ImGui::GetTextLineHeight()+10.f);
              const float rowW=ImGui::GetContentRegionAvail().x;
              const ImVec2 pos=ImGui::GetCursorScreenPos();
              if(ImGui::InvisibleButton("##target_card",{rowW,rowH})&&!sel){
                StopHold();restoreCharacter=false;Send(Action::BrowseCharacter,{},id);
              }
              Item(Action::BrowseCharacter,id);
              const bool hov=ImGui::IsItemHovered();
              auto* dl=ImGui::GetWindowDrawList();
              const ImVec4 bg=sel?palette.accentSoft:(hov?palette.cardBgHover:ImVec4(0,0,0,0));
              if(bg.w>0.01f)dl->AddRectFilled(pos,{pos.x+rowW,pos.y+rowH},EiemPanelWidgets::U32(bg),7.f);
              if(sel){
                dl->AddRectFilled({pos.x,pos.y+4.f},{pos.x+3.5f,pos.y+rowH-4.f},EiemPanelWidgets::U32(palette.accent),2.f);
              }
              const float dotX=pos.x+12.f, dotY=pos.y+rowH*0.5f;
              dl->AddCircleFilled({dotX,dotY},isLive?3.6f:2.6f,
                                  EiemPanelWidgets::U32(isLive?palette.good:EiemPanelTheme::WithAlpha(palette.textMuted,0.45f)));
              char cntBuf[16];
              std::snprintf(cntBuf,sizeof(cntBuf),"%zu",cnt);
              const ImVec2 cntSz=ImGui::CalcTextSize(cntBuf);
              const float cntX=pos.x+rowW-cntSz.x-8.f;
              dl->AddText({cntX,pos.y+(rowH-cntSz.y)*0.5f},EiemPanelWidgets::U32(sel?palette.accent:palette.textMuted),cntBuf);
              dl->PushClipRect({pos.x+21.f,pos.y},{std::max(pos.x+24.f,cntX-6.f),pos.y+rowH},true);
              dl->AddText({pos.x+21.f,pos.y+(rowH-ImGui::GetTextLineHeight())*0.5f},
                          EiemPanelWidgets::U32(sel?palette.textPrimary:palette.textSecondary),disp.c_str());
              dl->PopClipRect();
              ImGui::PopID();
            }
            if(shownItems==0)TextDisabledWrapped(Localized(u8"无匹配项","No matching targets"));
          }
          ImGui::EndChild();
          ImGui::PopStyleVar(2);
          ImGui::PopStyleColor(2);

          // Position right workspace directly inside "EFF controls" (preserving ##character-tabs ID!).
          ImGui::SetCursorPos({ImGui::GetStyle().WindowPadding.x+sidebarW+splitGap,splitTopY});
          ImGui::Indent(sidebarW+splitGap);
          ImGui::TextColored(palette.textPrimary,"%s%s",
                             IsCharacterLive(character)?u8"★ ":"",GroupDisplayLabel(character).c_str());
          ImGui::SameLine();
          char modCntBuf[32];
          std::snprintf(modCntBuf,sizeof(modCntBuf),Localized(u8"%zu 个 Mod","%zu Mods"),groups.at(character).members.size());
          EiemPanelWidgets::DrawPillBadge(modCntBuf,palette.cyanSoft,palette.cyan);
        }else{
          if(catIds.size()>4||hasLiveChars){
            if(catIds.size()>4){
              const bool hasSearch=scopeFilter[0]!='\0';
              const float clearW=hasSearch?(CalcButtonWidth("X",true)+ImGui::GetStyle().ItemSpacing.x):0.f;
              const char* liveLbl=Localized(u8"★ 仅看在场","★ In-Scene");
              const float liveW=hasLiveChars?(CalcCheckboxWidth(liveLbl)+ImGui::GetStyle().ItemSpacing.x):0.f;
              const float avail=ImGui::GetContentRegionAvail().x;
              const bool sameLineLive=hasLiveChars&&(avail-clearW-liveW>=150.f);
              ImGui::SetNextItemWidth(std::max(100.f,avail-clearW-(sameLineLive?liveW:0.f)));
              ImGui::InputTextWithHint("##scope_filter",
                  Localized(u8"搜索中文名 / 代号 / Mod 名...","Search name / ID / Mod..."),
                  scopeFilter,sizeof(scopeFilter));
              if(hasSearch){ImGui::SameLine();if(ImGui::SmallButton("X##scope_clr"))scopeFilter[0]='\0';}
              if(hasLiveChars){
                if(sameLineLive)ImGui::SameLine();
                CheckboxWrapped("only_live",liveLbl,&onlyLiveCharacters);
              }
            }else if(hasLiveChars){
              CheckboxWrapped("only_live",Localized(u8"★ 仅看在场角色","★ In-Scene Only"),&onlyLiveCharacters);
            }
          }
          ImGui::TextUnformatted(currentCat==Cat::Characters?Localized(u8"角色","Character")
              :currentCat==Cat::Weapons?Localized(u8"武器","Weapon"):Localized(u8"目标","Target"));
          drawBatchCharButtons(false);
          ImGui::SetNextItemWidth(-1);
          std::string curPreview=(IsCharacterLive(character)?std::string(u8"★ "):std::string{})+GroupDisplayLabel(character);
          if(const auto& cg=groups.at(character);cg.members.size()>1)
            curPreview+="  ["+std::to_string(cg.members.size())+"]";
          const bool opened=ImGui::BeginCombo("##character",curPreview.c_str());
          Item(Action::BrowseCharacter,"");
          if(opened){
            size_t shownItems=0;
            for(const auto& id:sortedIds){
              const bool isLive=IsCharacterLive(id);
              if(onlyLiveCharacters&&hasLiveChars&&!isLive&&id!=character)continue;
              const std::string disp=GroupDisplayLabel(id);
              if(scopeFilter[0]!='\0'){
                bool match=ContainsInsensitive(disp,scopeFilter)||ContainsInsensitive(id,scopeFilter);
                if(!match){
                  for(const auto& m:groups.at(id).members){
                    if(ContainsInsensitive(Label(view->graph->at(m.package)),scopeFilter)){match=true;break;}
                  }
                }
                if(!match)continue;
              }
              ++shownItems;
              ImGui::PushID(id.c_str());
              std::string itemLabel=(isLive?std::string(u8"★ "):std::string{})+disp;
              if(const auto& mg=groups.at(id);mg.members.size()>1)
                itemLabel+="  ["+std::to_string(mg.members.size())+"]";
              if(ImGui::Selectable(itemLabel.c_str(),id==character)&&id!=character){
                StopHold();restoreCharacter=false;Send(Action::BrowseCharacter,{},id);
              }
              Item(Action::BrowseCharacter,id);
              if(id==character)ImGui::SetItemDefaultFocus();
              ImGui::PopID();
            }
            if(shownItems==0)TextDisabledWrapped(Localized(u8"无匹配项","No matching targets"));
            ImGui::EndCombo();
          }
        }
      }
      const auto& group=groups.at(character);
      if(shapeVisibilityGraph.lock()!=view->graph){
        shapeVisibility.clear();
        pickerFilters.clear();
        groupCollectionFilter.clear();
        groupCardOpen.clear();
        lastAutoFillDraftRev.clear();
        shapeVisibilityGraph=view->graph;
      }
      auto drawMembers=[&](auto include,auto draw,bool allowFold=true){
        std::vector<const EiemDirectory::Package*> matched;
        for(const auto& member:group.members){
          const auto& p=view->graph->at(member.package);
          if(include(p))matched.push_back(&p);
        }
        if(matched.empty()){
          TextDisabledWrapped(Localized(u8"当前分类下没有此类控件","No controls in this category"));
          return;
        }
        const bool showFilter=allowFold&&matched.size()>=5;
        if(showFilter){
          const bool hasFilter=modFilter[0]!='\0';
          const float clearW=hasFilter?(CalcButtonWidth("X",true)+ImGui::GetStyle().ItemSpacing.x):0.f;
          ImGui::SetNextItemWidth(std::max(100.f,ImGui::GetContentRegionAvail().x-clearW));
          ImGui::InputTextWithHint("##mod_filter",Localized(u8"筛选 Mod...","Filter Mods..."),modFilter,sizeof(modFilter));
          if(hasFilter){ImGui::SameLine();if(ImGui::SmallButton("X##mod_clr"))modFilter[0]='\0';}
        }
        const bool useFold=allowFold&&matched.size()>=3;
        size_t drawn=0;
        for(size_t idx=0;idx<matched.size();++idx){
          const auto& p=*matched[idx];
          if(showFilter&&modFilter[0]!='\0'&&!ContainsInsensitive(Label(p),modFilter))continue;
          ++drawn;
          ImGui::PushID(p.id.c_str());
          bool open=true;
          if(useFold){
            const ImGuiTreeNodeFlags flags=(idx==0&&matched.size()<=4)?ImGuiTreeNodeFlags_DefaultOpen:0;
            open=ImGui::CollapsingHeader(Label(p).c_str(),flags);
          }else{
            ImGui::SeparatorText(Label(p).c_str());
          }
          if(open){
            auto shapes=shapeVisibility.find(p.id);
            if(shapes==shapeVisibility.end())shapes=shapeVisibility.emplace(p.id,ShapesWithoutKeys(p)).first;
            hiddenShapes=&shapes->second;
            draw(p);hiddenShapes=nullptr;
          }
          ImGui::PopID();
        }
        if(drawn==0)TextDisabledWrapped(Localized(u8"无匹配的 Mod","No matching Mods"));
      };
      const auto hasParameters=[](const auto& p){
        if(!p.customGui.script.empty()||!p.controls.empty())return true;
        if(!p.program)return false;
        if(auto root=p.program->children.find("");root!=p.program->children.end()){
          for(const auto& id:root->second)
            if(p.program->ui.at(id).scope!="actions")return true;
        }
        return std::any_of(p.program->parameters.begin(),p.program->parameters.end(),
          [&](const auto& row){return row.second.exposed&&!p.program->placedParameters.count(row.first);});
      };
      const auto hasAnyShortcuts=[&](){
        return std::any_of(group.members.begin(),group.members.end(),[&](const auto& member){
          const auto& p=view->graph->at(member.package);
          return HasKeys(p)||(p.program&&p.program->ui.empty()&&std::any_of(p.program->actions.begin(),
            p.program->actions.end(),[](const auto& action){return action.second.exposed;}));
        });
      };
      const auto hasAnyAnimations=[&](){
        return std::any_of(group.members.begin(),group.members.end(),[&](const auto& member){
          const auto& p=view->graph->at(member.package);
          return !p.shapeAnimations.empty()||(p.program&&!p.program->timelines.empty());
        });
      };
      const auto hasAnyParams=[&](){
        return std::any_of(group.members.begin(),group.members.end(),[&](const auto& member){
          return hasParameters(view->graph->at(member.package));
        });
      };
      std::vector<const EiemDirectory::Package*> actionHosts;
      if(character==EiemCharacterMods::Actions&&view->graph){
        for(const auto& pkg:*view->graph){
          if(pkg.program&&pkg.program->hasActionsHostUi)actionHosts.push_back(&pkg);
        }
      }
      const bool applyRestoredTab=restoreTab&&!restoreCharacter;
      if(ImGui::BeginTabBar("##character-tabs",ImGuiTabBarFlags_FittingPolicyScroll)){
        auto tab=[&](const char* label,const char* id,auto draw){
          const auto title=std::string(label)+"###"+id;
          const auto flags=applyRestoredTab&&selectedTab==id?ImGuiTabItemFlags_SetSelected:ImGuiTabItemFlags_None;
          const auto show=ImGui::BeginTabItem(title.c_str(),nullptr,flags);
          Item(Action::BrowseCharacter,"tab",id);
          if(show){
            if(!restoreTab&&selectedTab!=id){selectedTab=id;saveLayoutAt=GetTickCount64()+500;}
            if(useWideSplit){
              if(ImGui::BeginChild("##eff_tab_body",{0.f,std::max(120.f,ImGui::GetContentRegionAvail().y)},ImGuiChildFlags_None)){
                draw();
              }
              ImGui::EndChild();
            }else{
              draw();
            }
            ImGui::EndTabItem();
          }
        };
        auto drawParametersTab=[&]{
          std::vector<const EiemDirectory::Package*> available;
          for(const auto& member:group.members)if(const auto& p=view->graph->at(member.package);hasParameters(p))
            available.push_back(&p);
          if(available.empty()){
            TextDisabledWrapped(Localized(u8"没有可调参数","No adjustable parameters"));
            return;
          }
          auto chosen=std::find_if(available.begin(),available.end(),[&](const auto* p){return p->id==parameterPackage;});
          auto current=chosen==available.end()?available.front():*chosen;
          if(available.size()>1){
            ImGui::SetNextItemWidth(-1);
            const bool choosing=ImGui::BeginCombo("##parameter-mod",Label(*current).c_str());
            Item(Action::BrowseCharacter,"parameter-mod");
            if(choosing){
              if(available.size()>8){
                ImGui::SetNextItemWidth(-1);
                ImGui::InputTextWithHint("##param_filter",Localized(u8"搜索 Mod...","Search Mod..."),
                                         parameterFilter,sizeof(parameterFilter));
              }else{
                parameterFilter[0]='\0';
              }
              std::vector<const EiemDirectory::Package*> filtered;
              for(const auto* p:available){
                if(parameterFilter[0]=='\0'||ContainsInsensitive(Label(*p),parameterFilter))filtered.push_back(p);
              }
              ImGuiListClipper clipper;clipper.Begin(int(filtered.size()));
              while(clipper.Step())for(int i=clipper.DisplayStart;i<clipper.DisplayEnd;++i){
                const auto* p=filtered[i];ImGui::PushID(p->id.c_str());
                if(ImGui::Selectable(Label(*p).c_str(),p==current)){parameterPackage=p->id;current=p;}
                Item(Action::BrowseCharacter,"parameter-mod",p->id);
                ImGui::PopID();
              }
              ImGui::EndCombo();
            }
          }
          drawMembers([&](const auto& p){return &p==current;},[&](const auto& p){Parameters(p);},false);
        };
        auto drawShortcutsTab=[&]{
          TextDisabledWrapped(Localized(u8"Ins 打开时暂停 Mod 切换键。","Mod shortcuts are paused while the Ins panel is open."));
          drawMembers([](const auto& p){return HasKeys(p)||(p.program&&p.program->ui.empty()&&std::any_of(p.program->actions.begin(),
            p.program->actions.end(),[](const auto& action){return action.second.exposed;}));},[&](const auto& p){Keys(p,nextHold);});
        };

        if(character==EiemCharacterMods::Effects){
          tab(Localized(u8"特效总览","Effects"),"appearance",[&]{EffectsView(group);});
          if(hasAnyShortcuts())tab(Localized(u8"按键切换","Shortcuts"),"keys",drawShortcutsTab);
          if(hasAnyParams())tab(Localized(u8"参数","Parameters"),"parameters",drawParametersTab);
        }else if(character==EiemCharacterMods::GlobalRules){
          tab(Localized(u8"参数","Parameters"),"parameters",drawParametersTab);
          if(hasAnyShortcuts())tab(Localized(u8"按键切换","Shortcuts"),"keys",drawShortcutsTab);
          if(hasAnyAnimations())
            tab(Localized(u8"动画","Animations"),"animation",[&]{drawMembers([](const auto& p){return !p.shapeAnimations.empty()||(p.program&&!p.program->timelines.empty());},[&](const auto& p){Animations(p);});});
        }else if(character==EiemCharacterMods::Actions){
          if(!actionHosts.empty()){
            tab(Localized(u8"动作","Actions"),"animation",[&]{
              activeActionsGroup=&group;
              for(const auto* host:actionHosts){
                ImGui::PushID(host->id.c_str());
                auto shapes=shapeVisibility.find(host->id);
                if(shapes==shapeVisibility.end())shapes=shapeVisibility.emplace(host->id,ShapesWithoutKeys(*host)).first;
                hiddenShapes=&shapes->second;
                try{
                  const auto& program=*host->program;
                  if(auto root=program.children.find("");root!=program.children.end()){
                    for(const auto& id:root->second){
                      if(program.ui.at(id).scope=="actions")ProgramNode(*host,id);
                    }
                  }
                }catch(const std::exception& e){
                  ImGui::TextWrapped(Localized(u8"动作面板 INI 错误: %s","Actions panel INI error: %s"),e.what());
                }
                hiddenShapes=nullptr;
                ImGui::PopID();
              }
              activeActionsGroup=nullptr;
            });
          }else{
            tab(Localized(u8"动画","Animations"),"animation",[&]{drawMembers([](const auto& p){return !p.shapeAnimations.empty()||(p.program&&!p.program->timelines.empty());},[&](const auto& p){Animations(p);});});
          }
          tab(Localized(u8"按键切换","Shortcuts"),"keys",drawShortcutsTab);
          tab(Localized(u8"参数","Parameters"),"parameters",drawParametersTab);
        }else{
          tab(Localized(u8"外观","Appearance"),"appearance",[&]{Appearance(group);});
          tab(Localized(u8"动画","Animations"),"animation",[&]{drawMembers([](const auto& p){return !p.shapeAnimations.empty()||(p.program&&!p.program->timelines.empty());},[&](const auto& p){Animations(p);});});
          tab(Localized(u8"按键切换","Shortcuts"),"keys",drawShortcutsTab);
          tab(Localized(u8"参数","Parameters"),"parameters",drawParametersTab);
        }
        ImGui::EndTabBar();
        if(applyRestoredTab)restoreTab=false;
      }
      if(useWideSplit)ImGui::Unindent(sidebarW+splitGap);
    }else if(!store.modsHidden.load())ImGui::TextWrapped("%s",Localized(u8"没有已启用的 Mod","No enabled Mods"));
    if(nextHold!=std::make_pair(holdPackage,holdName)){
      StopHold();
      if(!nextHold.second.empty()&&Send(Action::Hold,nextHold.first,nextHold.second,1)){
        holdPackage=std::move(nextHold.first);holdName=std::move(nextHold.second);
      }
    }
#ifdef EIEM_PANEL_TEST
    testScrollMax=ImGui::GetScrollMaxY();
#endif
    ImGui::End();
    if(!IsZoomed(hwnd)){
      auto draw=ImGui::GetForegroundDrawList();float size=float(GripSize());auto color=ImGui::GetColorU32(ImGuiCol_TextDisabled);
      for(float inset:{4.f,9.f,14.f})draw->AddLine({float(width)-size+inset,float(height)-3},{float(width)-3,float(height)-size+inset},color);
    }
  }
  void Visible(bool visible) {
    if(shown==visible)return;shown=visible;
    if(visible){
      if(authorOnly){
        // Author Lua HUDs must NEVER break game cursor lock or steal combat keyboard/mouse focus.
        ShowWindow(hwnd,SW_SHOWNOACTIVATE);
      }else{
        ClipCursor(nullptr);ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);
      }
    }else{
      const bool hadFocus=(GetForegroundWindow()==hwnd);
      StopHold();ShowWindow(hwnd,SW_HIDE);
      if(hadFocus){
        HWND game=store.gameWindow.load();
        if(game&&IsWindow(game)&&!IsIconic(game))SetForegroundWindow(game);
      }
    }
  }
public:
  explicit Window(Store& store):store(store){}
  ~Window(){
    store.perfSampleLevel.store(0,std::memory_order_relaxed);
    if(gui){
      ImGui::SetCurrentContext(gui);
      if(saveLayoutAt||(shown&&layoutsDrawn))SaveGuiSettings();
    }
    DestroyMiniHud();
    Visible(false);store.window=nullptr;store.editingText=false;ReleaseGraphics();
    if(gui){if(win32Ready)ImGui_ImplWin32_Shutdown();ImGui::DestroyContext(gui);gui=nullptr;}
    if(hwnd)DestroyWindow(hwnd);
  }
  HWND Handle()const{return hwnd;}
#ifdef EIEM_PANEL_TEST
  ID3D11Device* TestDevice()const{return device.Get();}
  bool TestHasItem(Action action,const std::string& package,const std::string& name={})const{
    return testItems.count({action,package,name})!=0;
  }
  void TestRegisterInsSettings(){RegisterInsSettings();}
  void TestDrawGpuProbe(){
    ImGui::SetNextWindowPos({0.f,0.f});
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    if(ImGui::Begin("##gpu_probe_test",nullptr,ImGuiWindowFlags_NoDecoration))DrawGpuProbe();
    ImGui::End();
  }
  void TestDraw() {
    width=UINT(ImGui::GetIO().DisplaySize.x);height=UINT(ImGui::GetIO().DisplaySize.y);
    Draw();
  }
  const char* TestText(const char* zh,const char* en) const {return Localized(zh,en);}
  void TestDrawGameUi(bool en) {
    english=en;
    width=UINT(ImGui::GetIO().DisplaySize.x);height=UINT(ImGui::GetIO().DisplaySize.y);
    Draw();
  }
  RECT TestRect(Action action,const std::string& package,const std::string& name={})const{
    auto item=testItems.find({action,package,name});
    if(item==testItems.end())throw std::runtime_error("panel fixture widget missing action="+std::to_string(int(action))+" package="+package+" name="+name);
    return item->second;
  }
  std::pair<UINT,UINT> TestBufferSize()const{return {surfaceWidth,surfaceHeight};}
  void TestCaptureBackgroundAlpha(UINT x,UINT y){testBackgroundX=x;testBackgroundY=y;testCaptureBackground=true;}
  UINT TestBackgroundAlpha()const{return testBackgroundAlpha;}
  float TestScrollMax()const{return testScrollMax;}
  void TestMouse(int x,int y,bool down){testMouse.emplace_back(x,y,down);}
#endif
  bool Create(D3D_DRIVER_TYPE preferred=D3D_DRIVER_TYPE_WARP) {
    store.Report("stage=window-create");
    WNDCLASSW wc{};wc.lpfnWndProc=Procedure;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"EFF_ResourceControls";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    const DWORD style=insStyle;
    // Cross-thread owned windows share activation/hide work with their owner.
    // Frameless WM_NCCALCSIZE=0 makes client size equal outer size.
    hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"EFF",style,CW_USEDEFAULT,CW_USEDEFAULT,int(width),int(height),nullptr,nullptr,wc.hInstance,this);
    if(!hwnd){store.Report("stage=window-create win32="+std::to_string(GetLastError()));return false;}
    BOOL dark=TRUE;
    DwmSetWindowAttribute(hwnd,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
    DWORD cornerPref=2; // DWMWCP_ROUND on Windows 11 (ignored harmlessly on Win10)
    DwmSetWindowAttribute(hwnd,33,&cornerPref,sizeof(cornerPref));
    store.Report("stage=imgui-context-create");
    IMGUI_CHECKVERSION();gui=ImGui::CreateContext();ImGui::SetCurrentContext(gui);
    auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;io.IniSavingRate=.5f;io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
#ifndef EIEM_PANEL_TEST
    io.ConfigDebugHighlightIdConflicts=false;
#endif
    RegisterInsSettings();
    LoadGuiSettings();
    ApplyPanelOpacity();
    UpdateWindowTitle();
    SetWindowPos(hwnd,nullptr,0,0,int(insWidth),int(insHeight),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    store.Report("stage=font-load");
    char windows[MAX_PATH]{};GetWindowsDirectoryA(windows,MAX_PATH);
    const char* fontCandidates[]={"/Fonts/msyh.ttc","/Fonts/msyh.ttf","/Fonts/simhei.ttf","/Fonts/segoeui.ttf"};
    for(const char* rel:fontCandidates){
      auto fontPath=std::string(windows)+rel;
      if(std::filesystem::is_regular_file(std::filesystem::u8path(fontPath))){
        io.Fonts->AddFontFromFileTTF(fontPath.c_str(),17.f);
        break;
      }
    }
    ApplyThemeAndFont(fontSize);
    store.Report("stage=imgui-win32-init");
    win32Ready=ImGui_ImplWin32_Init(hwnd);if(!win32Ready)throw std::runtime_error("stage=imgui-win32");
    for(auto driver:{preferred,OtherDriver(preferred)}){
      try{
        Graphics(driver);store.Report("stage=imgui-dx11-init");rendererReady=ImGui_ImplDX11_Init(device.Get(),context.Get());
        if(!rendererReady)throw std::runtime_error("stage=imgui-dx11");
        if(!ImGui_ImplDX11_CreateDeviceObjects())throw std::runtime_error("stage=imgui-device-objects");
        graphicsDriver=driver;store.failed=false;store.window=hwnd;
        store.Report(std::string("stage=ready backend=gdi driver=")+DriverName(driver));
        return true;
      }catch(const std::exception& error){store.Report(std::string("fallback=1 ")+error.what());ReleaseGraphics();}
    }return false;
  }
  void Tick(HWND foreground=GetForegroundWindow()) {
    if(pendingError){auto error=pendingError;pendingError=nullptr;std::rethrow_exception(error);}
    HWND game=store.gameWindow.load();
    (void)foreground;
    ImGui::SetCurrentContext(gui);
    auto [next,update]=store.ReadFrame();
    const bool reload=view&&next&&view->revision!=next->revision;
    if(view&&next&&(view->scope!=next->scope||view->revision!=next->revision))StopHold();
    if(reload&&!custom.empty())SaveGuiSettings();
    if(reload){custom.clear();customImages.Clear();customErrors.clear();insQueueNoticeUntil=0;}
    if(view!=next){
      cachedActionsSnap=nullptr;
      cachedAllStageActionsSnap=nullptr;
      cachedAllStageActions.clear();
    }
    view=std::move(next);
    playbackUpdate=std::move(update);
    auto open=store.OpenGuis();
    for(auto it=open.begin();it!=open.end();){
      if(!view||!view->customGuiEnabled.count(it->first)||!view->customGuiEnabled.at(it->first)){
        store.CloseGui(it->first);it=open.erase(it);
      }else ++it;
    }
    std::vector<uint64_t> retained;
    const auto previousCustomCount=custom.size();
    for(auto it=custom.begin();it!=custom.end();) {
      auto session=open.find(it->first);
      if(session==open.end()||session->second!=it->second.session){
        customImages.Release(it->second.session);
        it=custom.erase(it);
      }else {retained.push_back(it->second.session);++it;}
    }
    if(retained.size()!=previousCustomCount&&!reload)SaveGuiSettings();
    customState.Collect(retained);
    SetAuthorOnly(!store.open&&!open.empty());
    const bool cgBlocked=store.videoCgActive.load(std::memory_order_relaxed);
    const bool gameReady=IsWindow(game)&&!IsIconic(game);
    SyncPerfSampleLevel(gameReady,cgBlocked);
    bool wanted=!cgBlocked&&(store.open||!open.empty())&&gameReady;
    const bool visible=wanted&&bool(view);
    const bool firstFrame=visible&&!shown;
    if(firstFrame)store.Report("stage=window-show");
    if(!visible){
      store.editingText=false;
      if((shown&&layoutsDrawn)||saveLayoutAt)SaveGuiSettings();
      if(saveMatAt){store.globalMaterials.SaveNow();saveMatAt=0;}
      if(saveBodyAt){store.bodySculpt.SaveNow();saveBodyAt=0;}
      if(saveFaceAt){store.faceStudio.SaveNow();saveFaceAt=0;}
      if(saveAttachAt){store.globalAttachments.SaveNow();saveAttachAt=0;}
      if(savePhysicsAt){store.physicsStudio.SaveNow();savePhysicsAt=0;}
      Visible(false);
      pendingTooltip=false;
      if(!store.Visible()){
        cachedActionsSnap=nullptr;
        cachedAllStageActionsSnap=nullptr;
        cachedAllStageActions.clear();
        view.reset();playbackUpdate.reset();insQueueNoticeUntil=0;
      }
      TickMiniHud(game,cgBlocked);
      return;
    }
    if(firstFrame)store.Report("stage=first-frame-begin");
    if(!width||!height)return;
    RenderTarget();
    ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();
    if(themeDirty||std::fabs(fontSize-appliedFontSize)>0.01f)ApplyThemeAndFont(fontSize);
#ifdef EIEM_PANEL_TEST
    if(!testMouse.empty()){auto& io=ImGui::GetIO();io.ConfigInputTrickleEventQueue=false;io.AddFocusEvent(true);for(const auto& event:testMouse){io.AddMousePosEvent(float(std::get<0>(event)),float(std::get<1>(event)));io.AddMouseButtonEvent(0,std::get<2>(event));}testMouse.clear();}
#endif
    ImGui::NewFrame();
    pendingTooltip=false;
    if(firstFrame)store.Report("stage=first-frame-draw");
    const bool ins=store.open;
    if(ins)Draw();
    customImages.BeginFrame(open.size());
    DrawCustom(open);
    customImages.EndFrame();
    if(ins&&!drewIns&&!open.empty())ImGui::SetWindowFocus("EFF controls");
    drewIns=ins;
    DrawQueueNotice(ins);
    // Only allow header HTCAPTION dragging when no popup/combo or custom author overlay covers the header bar.
    allowHeaderCaptionDrag=ins&&!ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId);
    if(allowHeaderCaptionDrag&&!open.empty()){
      for(const auto& r:customState.ActiveCustomRects()){
        if(r.top<LONG(headerHeightPx)){allowHeaderCaptionDrag=false;break;}
      }
    }
    if(ImGui::IsKeyPressed(ImGuiKey_Escape)){store.Close();StopHold();}
    if(firstFrame)store.Report("stage=first-frame-render");
    ImGui::Render();
    layoutsDrawn=true;
    store.editingText=ImGui::GetIO().WantTextInput;
    if(ImGui::GetIO().WantSaveIniSettings||(saveLayoutAt&&GetTickCount64()>=saveLayoutAt))SaveGuiSettings();
    if(saveMatAt&&GetTickCount64()>=saveMatAt){store.globalMaterials.SaveNow();saveMatAt=0;}
    if(saveBodyAt&&GetTickCount64()>=saveBodyAt){store.bodySculpt.SaveNow();saveBodyAt=0;}
    if(saveFaceAt&&GetTickCount64()>=saveFaceAt){store.faceStudio.SaveNow();saveFaceAt=0;}
    if(saveAttachAt&&GetTickCount64()>=saveAttachAt){store.globalAttachments.SaveNow();saveAttachAt=0;}
    if(savePhysicsAt&&GetTickCount64()>=savePhysicsAt){store.physicsStudio.SaveNow();savePhysicsAt=0;}
    ApplyAuthorRegion();
    const float clear[4]={0,0,0,0};auto rt=target.Get();context->OMSetRenderTargets(1,&rt,nullptr);context->ClearRenderTargetView(rt,clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    if(firstFrame)store.Report("stage=first-frame-readback");
    ReadFrame();
#ifdef EIEM_PANEL_TEST
    if(testCaptureBackground){
      if(testBackgroundX>=surfaceWidth||testBackgroundY>=surfaceHeight)throw std::runtime_error("test pixel outside panel frame");
      testBackgroundAlpha=pixels[size_t(testBackgroundY)*surfaceWidth+testBackgroundX]>>24;
      testCaptureBackground=false;
    }
#endif
    Visible(!authorOnly||!appliedRegion.empty());
    if(shown){
      if(firstFrame)store.Report("stage=first-paint");
      if(!RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE)||paintFailed)
        throw std::runtime_error("stage=gdi-paint");
      if(firstFrame)store.Report("stage=first-paint-returned");
    }
    TickMiniHud(game,cgBlocked);
  }
  static bool PeekInsSetting(const std::filesystem::path& path,const char* wanted) noexcept {
    if(path.empty())return false;
    try{
      std::ifstream input(path);
      if(!input)return false;
      std::string line;
      bool inEffIns=false;
      while(std::getline(input,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(!line.empty()&&line.front()=='['){inEffIns=(line=="[EFF][Ins]");continue;}
        if(inEffIns&&line==wanted)return true;
      }
    }catch(...){}
    return false;
  }
  // The panel window, and with it the full settings load, may not exist until Ins is first opened.
  static void ApplySavedStartup(Store& store) {
    if(!store.miniHudEnabled.load(std::memory_order_relaxed)&&PeekInsSetting(store.guiSettingsPath,"MiniHud=1")){
      store.miniHudEnabled.store(true,std::memory_order_relaxed);
    }
    if(PeekInsSetting(store.guiSettingsPath,"HideUid=0")){
      auto options=store.gameUi.Read();
      options.hideUid=false;
      store.gameUi.Write(std::move(options));
    }
  }
  static DWORD WINAPI Run(void* arg) {
    auto& store=*static_cast<Store*>(arg);
    ApplySavedStartup(store);
    // Default to WARP (pure-CPU SIMD D3D11 -> GDI readback) so opening the panel never
    // creates a second hardware GPU device inside DX11/DX12/Vulkan games or deadlocks
    // with AMD Adrenalin / AFMF / RTSS / ReShade / hybrid-GPU / Proton drivers.
    std::unique_ptr<Window> panel;MSG message{};ULONGLONG retryAt=0;auto preferred=D3D_DRIVER_TYPE_WARP;
    uint64_t lastFullVer=0,lastPlaybackVer=0,lastPerfVer=0;
    ULONGLONG lastPlaybackRenderAt=0;
    ULONGLONG lastRenderTick=0;
    auto lastAppearanceStatus=AppearanceStatus::Ready;
    bool lastModsHidden=false;
    bool lastVideoCg=false;
    unsigned consecutiveFailures=0;
    int settleFrames=0;
    auto waitIdle=[&](DWORD ms){
      HANDLE h=store.WakeHandle();
      if(h)MsgWaitForMultipleObjectsEx(1,&h,ms,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
      else Sleep(ms);
    };
    while(!store.stopping){
      bool hadMsg=false;
      while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){hadMsg=true;TranslateMessage(&message);DispatchMessageW(&message);}
      try{
        const bool videoCg=store.videoCgActive.load(std::memory_order_relaxed);
        const bool wantVisible=!videoCg&&store.Visible();
        const bool wantHud=!videoCg&&(panel?panel->miniHudEnabled:store.miniHudEnabled.load(std::memory_order_relaxed));
        if(!panel){
          if((!wantVisible&&!wantHud)||GetTickCount64()<retryAt){waitIdle(80);continue;}
          panel=std::make_unique<Window>(store);
          if(!panel->Create(preferred))throw std::runtime_error("stage=graphics-unavailable");
          lastFullVer=0;lastPlaybackVer=0;lastPerfVer=0;
          lastRenderTick=0;
          settleFrames=4;
        }
        HWND curGame=store.gameWindow.load();
        const bool gameReady=IsWindow(curGame)&&!IsIconic(curGame);
        panel->SyncPerfSampleLevel(gameReady,videoCg);
        // A final hidden Tick releases closed Lua sessions and the rendered snapshot.
        if(!wantVisible&&!panel->shown&&!panel->saveLayoutAt&&!hadMsg&&panel->custom.empty()&&!panel->view&&!panel->playbackUpdate){
          if(wantHud&&gameReady){
            panel->TickMiniHud(curGame,videoCg);
            consecutiveFailures=0;
            lastPerfVer=store.PerfVersion();
            waitIdle(60);
          }else{
            panel->HideMiniHud();
            lastFullVer=0;lastPlaybackVer=0;lastVideoCg=videoCg;
            waitIdle(80);
          }
          continue;
        }
        const uint64_t curFullVer=store.FullVersion();
        const uint64_t curPlaybackVer=store.PlaybackVersion();
        const uint64_t curPerfVer=store.PerfVersion();
        const auto appearanceStatus=store.appearanceStatus.load();
        const bool modsHidden=store.modsHidden.load();
        const bool fullChanged=curFullVer!=lastFullVer||
          appearanceStatus!=lastAppearanceStatus||modsHidden!=lastModsHidden||videoCg!=lastVideoCg;
        const bool playbackChanged=curPlaybackVer!=lastPlaybackVer;
        const bool perfChanged=curPerfVer!=lastPerfVer&&(panel->showPerf||wantHud);
        const auto now=GetTickCount64();
        const bool noticeExpired=panel->insQueueNoticeUntil&&now>=panel->insQueueNoticeUntil;
        if(noticeExpired)panel->insQueueNoticeUntil=0;
        const bool restoreDue=store.open&&!videoCg&&gameReady&&!panel->showSettings&&!panel->showPerf&&!panel->showGameUi&&
          panel->studioPage==StudioPage::Mods&&panel->restoreCharacter&&
          panel->view&&panel->view->characters&&!panel->view->characters->empty()&&now>=panel->nextCharacterRestoreAt;
        const bool needsContinuous=(!videoCg&&store.HasOpenGuis())||store.editingText||panel->saveLayoutAt!=0||panel->pendingTooltip||
                                   (wantVisible&&gameReady)!=panel->shown||(!wantVisible&&(!panel->custom.empty()||bool(panel->view)));
        const bool activeDrive=hadMsg||fullChanged||needsContinuous||noticeExpired||restoreDue||perfChanged;
        if(activeDrive){
          settleFrames=perfChanged&&!hadMsg&&!fullChanged&&!needsContinuous?1:3;
        }else if(playbackChanged&&settleFrames<1&&(now-lastPlaybackRenderAt>=100)){
          settleFrames=1;
        }else if(settleFrames<1&&panel->StudioWantsFrame(now,lastRenderTick)){
          settleFrames=1;
        }
        if(settleFrames>0){
          // Cap offscreen D3D11 + GPU staging readback + GDI paint to <= 60 FPS so
          // high-polling (500-1000 Hz) mouse moves never spin the UI thread or stall the GPU.
          if(panel->shown&&!fullChanged&&lastRenderTick!=0&&(now-lastRenderTick)<16ULL){
            Sleep(DWORD(16ULL-(now-lastRenderTick)));
            continue;
          }
          panel->Tick(nullptr);
          lastRenderTick=GetTickCount64();
          consecutiveFailures=0;
          lastFullVer=curFullVer;
          lastPlaybackVer=curPlaybackVer;
          lastPerfVer=curPerfVer;
          if(playbackChanged)lastPlaybackRenderAt=lastRenderTick;
          lastAppearanceStatus=appearanceStatus;
          lastModsHidden=modsHidden;
          lastVideoCg=videoCg;
          if(ImGui::GetCurrentContext()&&(ImGui::IsAnyItemActive()||ImGui::IsMouseDown(0)||ImGui::IsMouseDown(1)))
            settleFrames=2;
          else
            --settleFrames;
          waitIdle(wantVisible?(activeDrive?16:33):60);
        }else{
          waitIdle(33);
        }
      }catch(const std::exception& error){
        const DWORD backoffMs=(consecutiveFailures==0)?500u:(consecutiveFailures==1?1500u:3000u);
        store.Report("retryMs="+std::to_string(backoffMs)+" "+error.what());store.failed=true;
        ++consecutiveFailures;
        // Switch hardware DX11 <-> software WARP after 2 consecutive failures
        // so persistent driver/overlay conflicts recover rapidly without permanent degradation on 1 transient hiccup.
        if(panel&&panel->rendererReady&&consecutiveFailures>=2){
          preferred=OtherDriver(panel->graphicsDriver);
          consecutiveFailures=0;
        }
        panel.reset();lastFullVer=0;lastPlaybackVer=0;lastPerfVer=0;lastRenderTick=0;
        retryAt=GetTickCount64()+backoffMs;
      }
    }
    store.perfSampleLevel.store(0,std::memory_order_relaxed);
    store.Close();return 0;
  }
};
} // namespace EiemControlPanel
