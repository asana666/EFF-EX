#pragma once
#include "eiem_control_panel.h"
#include "eiem_gui_images.h"
#include "../deps/imgui/imgui.h"
#include "../deps/imgui/imgui_impl_win32.h"
#include "../deps/imgui/imgui_impl_dx11.h"
#include <d3d11.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <wrl/client.h>
#include <limits>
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
  UINT width=604,height=640;
  std::exception_ptr pendingError;
  bool layoutsDrawn=false,regionApplied=false;
  bool english=false,showSettings=false;
  enum class StudioPage { Mods = 0, Materials = 1, Body = 2, Face = 3, Attach = 4, Settings = 5 };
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
  bool bodyCfgLoaded=false,bodyTargetAutoPicked=false;
  std::string selectedBodyTarget;
  ULONGLONG saveBodyAt=0,bodyNoticeUntil=0;
  std::string bodyNotice;
  int boneRigIdx=0;
  bool boneSkinnedOnly=true;
  char boneFilter[64]={};
  // T2 Face Studio state
  EiemFaceStudio::Config faceCfg;
  bool faceCfgLoaded=false,faceTargetAutoPicked=false;
  std::string selectedFaceTarget;
  ULONGLONG saveFaceAt=0,faceNoticeUntil=0;
  std::string faceNotice;
  char morphFilter[64]={},shapeFilter[64]={};
  bool morphActiveOnly=false,shapeActiveOnly=false;
  // T2 Global Attachments state
  EiemGlobalAttachments::Config attachCfg;
  bool attachCfgLoaded=false,attachTargetAutoPicked=false;
  std::string selectedAttachTarget;
  ULONGLONG saveAttachAt=0,attachNoticeUntil=0;
  std::string attachNotice;
  ULONGLONG globalScanNoticeUntil=0;
  std::string globalScanNotice;
  int quickAttachBoneIdx=0;
  char newGamePrefabPath[256]={};
  std::string savedCharacter,selectedTab="appearance";
  std::string parameterPackage;
  bool restoreCharacter=false,restoreTab=false;
  ULONGLONG nextCharacterRestoreAt=0;
  UINT insWidth=604,insHeight=640;
  ULONGLONG saveLayoutAt=0;
  std::vector<RECT> appliedRegion;
  const char* Localized(const char* chinese,const char* translated) const {
    return english?translated:chinese;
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
      if(strcmp(line,"Language=en")==0)panel.english=true;
      if(strcmp(line,"Language=zh-CN")==0)panel.english=false;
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
      if(strcmp(line,"Settings=1")==0){panel.showSettings=true;panel.studioPage=StudioPage::Settings;}
      if(strcmp(line,"Settings=0")==0){panel.showSettings=false;if(panel.studioPage==StudioPage::Settings)panel.studioPage=StudioPage::Mods;}
    };
    handler.WriteAllFn=[](ImGuiContext*,ImGuiSettingsHandler* settings,ImGuiTextBuffer* output){
      const auto& panel=*static_cast<Window*>(settings->UserData);
      std::string hex;
      constexpr char digits[]="0123456789abcdef";
      for(unsigned char c:panel.savedCharacter){hex.push_back(digits[c>>4]);hex.push_back(digits[c&15]);}
      output->appendf("[EFF][Ins]\nSize=%u,%u\nLanguage=%s\nCharacterHex=%s\nTab=%s\nSettings=%d\n\n",
                      panel.insWidth,panel.insHeight,panel.english?"en":"zh-CN",hex.c_str(),
                      panel.selectedTab.c_str(),int(panel.showSettings));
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
    store.Report("stage=gui-settings-loaded bytes="+std::to_string(data.size()));
  }
  void SaveGuiSettings(){
    if(!gui||store.guiSettingsPath.empty())return;
    ImGui::GetIO().WantSaveIniSettings=false;
    saveLayoutAt=0;
    std::filesystem::path temporary;
    try{
      temporary=store.guiSettingsPath;
      temporary+=L".tmp-"+std::to_wstring(GetCurrentProcessId());
      size_t size=0;const char* data=ImGui::SaveIniSettingsToMemory(&size);
      {
        std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
        output.write(data,static_cast<std::streamsize>(size));output.flush();
        if(!output)throw std::runtime_error("temporary settings write failed");
      }
      if(!MoveFileExW(temporary.c_str(),store.guiSettingsPath.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("settings replace failed win32="+std::to_string(GetLastError()));
    }catch(const std::exception& error){
      std::error_code ignored;
      if(!temporary.empty())std::filesystem::remove(temporary,ignored);
      store.Report(std::string("stage=gui-settings-save reason=")+error.what());
    }
  }
  void SetAuthorOnly(bool value){
    if(authorOnly==value)return;
    if(IsZoomed(hwnd))ShowWindow(hwnd,SW_RESTORE);
    authorOnly=value;
    const auto exStyle=DWORD(GetWindowLongPtrW(hwnd,GWL_EXSTYLE));
    const DWORD visible=DWORD(GetWindowLongPtrW(hwnd,GWL_STYLE))&WS_VISIBLE;
    const DWORD style=visible|(authorOnly?WS_POPUP:insStyle);
    SetWindowLongPtrW(hwnd,GWL_STYLE,style);
    RECT outer{0,0,LONG(insWidth),LONG(insHeight)};
    AdjustWindowRectExForDpi(&outer,style,FALSE,exStyle,GetDpiForWindow(hwnd));
    SetWindowPos(hwnd,HWND_TOPMOST,0,0,outer.right-outer.left,outer.bottom-outer.top,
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
    if(store.Submit({view->revision,view->scope,action,package,name,value}))return true;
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
      ImGui::TextUnformatted(QueueFullMessage());
    }
    ImGui::End();
  }
  int GripSize() const {return MulDiv(20,int(GetDpiForWindow(hwnd)),96);}
  static LRESULT CALLBACK Procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    auto* self=reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(msg==WM_NCCREATE){self=static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);self->hwnd=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
    if(!self)return DefWindowProcW(hwnd,msg,wp,lp);
    if(msg==WM_GETMINMAXINFO){
      RECT minimum{0,0,420,320};
      AdjustWindowRectExForDpi(&minimum,DWORD(GetWindowLongPtrW(hwnd,GWL_STYLE)),FALSE,DWORD(GetWindowLongPtrW(hwnd,GWL_EXSTYLE)),GetDpiForWindow(hwnd));
      auto info=reinterpret_cast<MINMAXINFO*>(lp);info->ptMinTrackSize={minimum.right-minimum.left,minimum.bottom-minimum.top};return 0;
    }
    if(msg==WM_NCHITTEST&&!self->authorOnly){
      auto hit=DefWindowProcW(hwnd,msg,wp,lp);if(hit!=HTCLIENT||IsZoomed(hwnd))return hit;
      POINT p{static_cast<short>(LOWORD(lp)),static_cast<short>(HIWORD(lp))};ScreenToClient(hwnd,&p);RECT client{};GetClientRect(hwnd,&client);
      if(p.x>=client.right-self->GripSize()&&p.y>=client.bottom-self->GripSize())return HTBOTTOMRIGHT;
      return hit;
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
  void Graphics(D3D_DRIVER_TYPE driver) {
    store.Report(std::string("stage=device-create backend=gdi driver=")+DriverName(driver));
    Check(D3D11CreateDevice(nullptr,driver,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context),"device-create");
  }
  void ReleaseGraphics() {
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
    const auto result=context->Map(readback.Get(),0,D3D11_MAP_READ,0,&mapped);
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
    return typed||changed;
  }
  void Parameter(const EiemDirectory::Package& p,const EiemControlProgram::Parameter& d,const std::string& type,const std::string& label){
    double actual=view->effective.at(p.id).at(d.variable);
    double value=d.computed?actual:view->values.at(p.id).at(d.variable);
    ImGui::BeginDisabled(bool(d.computed));bool changed=false;
    if(type=="checkbox"||(type.empty()&&d.type==EiemControlProgram::Type::Boolean)){bool b=value!=0;changed=ImGui::Checkbox(label.c_str(),&b);value=b?1:0;}
    else if(type=="number"){ImGui::TextUnformatted(label.c_str());ImGui::SetNextItemWidth(-1);changed=ImGui::InputDouble("##value",&value,0,0,"%.6g");}
    else changed=SliderWithNumber(label.c_str(),value,d.softMin,d.softMax,"%.4g",Action::Value,p.id,d.variable);
    if(d.type==EiemControlProgram::Type::Integer)value=std::round(value);
    if(changed)Send(Action::Value,p.id,d.variable,value);
    if(type=="number"||type=="checkbox"||(type.empty()&&d.type==EiemControlProgram::Type::Boolean))Item(Action::Value,p.id,d.variable);
    ImGui::EndDisabled();
    if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)){
      ImGui::BeginTooltip();
      ImGui::TextUnformatted(d.variable.c_str());
      ImGui::Text(Localized(u8"设定值: %.6g","Set value: %.6g"),view->values.at(p.id).at(d.variable));
      ImGui::Text(Localized(u8"生效值: %.6g","Effective value: %.6g"),actual);
      if(d.computed)ImGui::TextUnformatted(Localized(u8"由表达式计算（只读）","Computed from an expression (read-only)"));
      else {
        auto animation=view->animations.find(p.id);
        if(animation!=view->animations.end())for(const auto& clip:p.shapeAnimations)
          if(clip.second.tracks.count(d.variable)&&animation->second.at(clip.first).playing)
            ImGui::Text(Localized(u8"动画驱动: %s","Animated by: %s"),clip.first.c_str());
      }
      if(!d.description.empty())ImGui::TextWrapped("%s",d.description.c_str());
      ImGui::EndTooltip();
    }
    if(d.computed||actual!=view->values.at(p.id).at(d.variable))
      ImGui::TextDisabled(Localized(u8"生效值: %.6g%s","Effective value: %.6g%s"),actual,
        d.computed?Localized(u8"（表达式）"," (expression)"):Localized(u8"（动画）"," (animation)"));
  }
  bool ProgramNode(const EiemDirectory::Package& p,const std::string& id){
    const auto& program=*p.program;const auto& u=program.ui.at(id);const auto& values=view->effective.at(p.id);
    if(hiddenShapes->count(u.variable))return false;
    bool disabled=false;try{if(u.visible&&!u.visible->Evaluate(values))return false;disabled=u.enabled&&!u.enabled->Evaluate(values);}catch(const std::exception& e){ImGui::TextWrapped("%s: %s",id.c_str(),e.what());return false;}
    ImGui::PushID(id.c_str());ImGui::BeginDisabled(disabled);
    auto children=[&](){auto f=program.children.find(id);if(f==program.children.end()||f->second.empty())return;
      if(u.type=="row"){if(ImGui::BeginTable("##row",int(f->second.size()),ImGuiTableFlags_SizingStretchSame)){for(const auto& child:f->second){ImGui::TableNextColumn();ProgramNode(p,child);}ImGui::EndTable();}}
      else for(const auto& child:f->second)ProgramNode(p,child);};
    if(u.type=="group"){if(ImGui::CollapsingHeader(u.label.c_str(),u.expanded?ImGuiTreeNodeFlags_DefaultOpen:0))children();}
    else if(u.type=="row")children();
    else if(u.type=="tabs"){if(ImGui::BeginTabBar("##tabs")){children();ImGui::EndTabBar();}}
    else if(u.type=="tab"){if(ImGui::BeginTabItem(u.label.c_str())){children();ImGui::EndTabItem();}}
    else if(u.type=="button"){if(ImGui::Button(u.label.c_str()))Send(Action::InvokeAction,p.id,u.action);Item(Action::InvokeAction,p.id,u.action);}
    else if(u.type=="text"){if(u.variable.empty())ImGui::TextWrapped("%s",u.label.c_str());else ImGui::Text("%s: %.6g",u.label.c_str(),values.at(u.variable));}
    else Parameter(p,program.parameters.at(u.variable),u.type,u.label);
    ImGui::EndDisabled();ImGui::PopID();return true;
  }
  void ProgramParameters(const EiemDirectory::Package& p){
    auto error=view->errors.find(p.id);if(error!=view->errors.end())ImGui::TextWrapped("%s",error->second.c_str());
    try{const auto& program=*p.program;
      auto root=program.children.find("");
      if(root!=program.children.end())for(const auto& id:root->second)ProgramNode(p,id);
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
    if(ImGui::Checkbox(Localized(u8"允许作者窗口","Allow author window"),&enabled))Send(Action::GuiEnabled,p.id,{},enabled?1:0);
    Item(Action::GuiEnabled,p.id);
    ImGui::SameLine();
    bool opened=store.GuiSession(p.id)!=0;
    ImGui::BeginDisabled(!enabled||!p.customGui.error.empty()||!p.loadError.empty());
    if(ImGui::Button(opened?Localized(u8"关闭作者窗口","Close author window"):Localized(u8"打开作者窗口","Open author window"))&&
       !store.ToggleGui(*view,p.id))customErrors[p.id].clear();
    Item(Action::BrowseCharacter,p.id,"toggle-author-window");
    ImGui::EndDisabled();
    if(p.customGui.key.vk)ImGui::TextDisabled("%s",EiemFormatKeyChord(p.customGui.key).c_str());
    if(!p.customGui.error.empty())ImGui::TextWrapped("%s",p.customGui.error.c_str());
    if(auto failure=customErrors.find(p.id);failure!=customErrors.end())
      ImGui::TextWrapped("%s",failure->second.empty()?Localized(u8"作者面板打开数量已达上限","Too many author panels are open."):failure->second.c_str());
    if(auto editor=custom.find(p.id);editor!=custom.end()&&GetTickCount64()<editor->second.queueNoticeUntil)
      ImGui::TextWrapped("%s",QueueFullMessage());
    if(!p.program)if(auto failure=view->errors.find(p.id);failure!=view->errors.end())
      ImGui::TextWrapped("%s",failure->second.c_str());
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
      if(editor.script.Draw(view->effective.at(p.id),writes,p.defaults,&images,view->animations.at(p.id),p.program.get())) {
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
      if(ImGui::Checkbox(Localized(u8"响应此 Mod 的快捷键","Enable shortcuts for this Mod"),&active))Send(Action::Keyboard,p.id,{},active?1:0);
      Item(Action::Keyboard,p.id);
    }
    if(p.program){
      if(auto error=view->errors.find(p.id);error!=view->errors.end())ImGui::TextWrapped("%s",error->second.c_str());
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
        bool clicked=ImGui::Button(label.str().c_str(),{-1,32});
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
        if(c.minimum==c.maximum)ImGui::Text("%s = %.3f",c.label.c_str(),value);
        else if(SliderWithNumber(c.label.c_str(),value,c.minimum,c.maximum,"%.3f",Action::Value,p.id,row.first))
          Send(Action::Value,p.id,row.first,value);
        ImGui::PopID();
      }
  }
  void Animations(const EiemDirectory::Package& p) {
    auto current=p.shapeAnimations.find(view->animationSelection.at(p.id));
    if(current==p.shapeAnimations.end()&&p.shapeAnimations.size()==1)current=p.shapeAnimations.begin();
    const auto preview=current==p.shapeAnimations.end()?Localized(u8"选择动画组","Select an animation group"):current->second.label.c_str();
    ImGui::SetNextItemWidth(-1);
    const bool pickGroup=ImGui::BeginCombo("##AnimationGroup",preview);
    Item(Action::AnimationSelect,p.id);
    if(pickGroup){
      for(auto option=p.shapeAnimations.begin();option!=p.shapeAnimations.end();++option){
        const auto& clip=option->second;
        ImGui::PushID(clip.id.c_str());
        auto label=clip.key.vk?clip.label+"  ["+EiemFormatKeyChord(clip.key)+"]":clip.label;
        if(view->boundAnimations.count({p.id,clip.id}))label+=Localized(u8"（已接管）"," (active)");
        if(ImGui::Selectable(label.c_str(),option==current))Send(Action::AnimationSelect,p.id,clip.id);
        Item(Action::AnimationSelect,p.id,clip.id);
        if(option==current)ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }
    if(current!=p.shapeAnimations.end()){
      const auto& clip=current->second;
      const auto& playback=view->animations.at(p.id).at(clip.id);
      ImGui::PushID(clip.id.c_str());
      if(clip.DrivesGameRig()||!clip.faceTracks.empty()){
        if(view->boundAnimations.count({p.id,clip.id}))ImGui::TextUnformatted(Localized(u8"已接管游戏动作","Driving the game animation"));
        else if(playback.playing)ImGui::TextDisabled("%s",Localized(u8"已启用，等待目标或由另一动作接管","Enabled. Waiting for a target or another animation is active."));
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
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"停止","Stop")))Send(Action::AnimationStop,p.id,clip.id);
        Item(Action::AnimationStop,p.id,clip.id);
        double time=playback.time;
        char timelineLabel[96];
        std::snprintf(timelineLabel,sizeof(timelineLabel),Localized(u8"时间轴（总长 %.6g 秒）","Timeline (%.6g s total)"),clip.duration);
        ImGui::PushID("timeline");
        if(SliderWithNumber(timelineLabel,time,0,clip.duration,"%.2f s",Action::AnimationSeek,p.id,clip.id))
          Send(Action::AnimationSeek,p.id,clip.id,time);
        ImGui::PopID();
        double speed=view->values.at(p.id).at(clip.speedVariable),low=.1,high=4;
        if(SliderWithNumber(Localized(u8"速度倍率","Playback speed"),speed,low,high,"%.2fx",Action::AnimationSpeed,p.id,clip.id)&&std::isfinite(speed)&&speed>0)
          Send(Action::AnimationSpeed,p.id,clip.id,speed);
        if(ImGui::Button(Localized(u8"恢复作者默认","Restore author defaults")))Send(Action::AnimationReset,p.id,clip.id);
        Item(Action::AnimationReset,p.id,clip.id);
      }
      ImGui::PopID();
    }
  }
  void Appearance(const EiemCharacterMods::Group& group) {
    const auto choices=store.Appearance();
    const auto status=store.appearanceStatus.load();
    const std::string* active=nullptr;
    if(choices){auto entry=choices->find(group.id);if(entry!=choices->end())active=&entry->second;}
    const bool hasBase=std::any_of(group.members.begin(),group.members.end(),[](const auto& member){return member.appearance;});
    if(!group.id.empty()&&hasBase){
      ImGui::BeginDisabled(status==AppearanceStatus::Pending||!store.requestAppearance);
      auto option=[&](const char* label,const std::string& mod,bool selected,bool automatic){
        ImGui::PushID(automatic?"automatic":mod.c_str());
        if(ImGui::RadioButton(label,selected))Send(Action::Appearance,mod,group.id,automatic?1:0);
        Item(Action::Appearance,mod,automatic?"automatic":group.id);
        ImGui::PopID();
      };
      option(Localized(u8"按 Mod 现有规则组合","Use existing Mod rules"),{},!active,true);
      option(Localized(u8"原版外观","Original appearance"),{},active&&active->empty(),false);
      for(const auto& member:group.members)if(member.appearance){
        const auto& p=view->graph->at(member.package);
        option(Label(p).c_str(),p.id,active&&p.id==*active,false);
      }
      ImGui::EndDisabled();
      if(status==AppearanceStatus::Pending)ImGui::TextDisabled("%s",Localized(u8"正在刷新模型…","Refreshing the model..."));
      if(status==AppearanceStatus::Failed)ImGui::TextWrapped("%s",Localized(
        u8"外观选择、模型刷新或设置保存遇到错误。可重试或查看 EFF 日志。",
        "Could not apply or save the appearance. Try again or check the EFF log."));
    }
    for(const auto& member:group.members){
      const auto& p=view->graph->at(member.package);
      ImGui::PushID(p.id.c_str());
      if(group.id.empty()||member.additive)ImGui::TextWrapped("%s",Label(p).c_str());
      if(member.additive)for(const auto& [id,effect]:p.effects){
        auto control=p.controls.find(effect.variable);
        auto values=view->values.find(p.id);
        if(control==p.controls.end()||values==view->values.end()||!values->second.count(effect.variable))continue;
        bool enabled=values->second.at(effect.variable)>=.5;
        ImGui::PushID(id.c_str());
        if(ImGui::Checkbox(effect.label.c_str(),&enabled))Send(Action::Value,p.id,effect.variable,enabled?1:0);
        Item(Action::Value,p.id,effect.variable);
        ImGui::PopID();
      }
      if(!p.loadError.empty())ImGui::TextWrapped(Localized(u8"保留上次有效配置: %s","Keeping the last valid configuration: %s"),p.loadError.c_str());
      ImGui::PopID();
    }
  }
  void Settings(){
    ImGui::TextUnformatted(Localized(u8"界面语言","Interface language"));
    bool nextEnglish=english;
    if(ImGui::RadioButton(u8"中文 (Chinese)",!english))nextEnglish=false;
    Item(Action::BrowseCharacter,"settings","zh-CN");
    ImGui::SameLine();
    if(ImGui::RadioButton("English",english))nextEnglish=true;
    Item(Action::BrowseCharacter,"settings","en");
    if(english!=nextEnglish){
      english=nextEnglish;
      UpdateWindowTitle();
      saveLayoutAt=GetTickCount64();
    }
    ImGui::Spacing();
    if(!store.logDirectory.empty())
      ImGui::TextLinkOpenURL(Localized(u8"打开日志目录","Open log folder"),store.logDirectory.c_str());
    ImGui::TextLinkOpenURL(Localized(u8"报告问题","Report an issue"),
      "https://github.com/ssice-a/EFF/issues/new?template=runtime-bug.yml");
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
    ImGui::SetNextItemWidth(245);
    if(ImGui::BeginCombo("##mat-target",targetLabel(selectedMatTarget).c_str())){
      for(const auto& cid:charList){
        if(ImGui::Selectable(targetLabel(cid).c_str(),selectedMatTarget==cid)){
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

    if(catalog){
      ImGui::TextDisabled(Localized(u8"已发现 %zu 个角色 · %zu 个着色器 · %zu 个渲染器 · 反射=%s",
        "Detected %zu chars · %zu shaders · %zu renderers · reflection=%s"),
        catalog->detectedCharacters.size(),catalog->shaders.size(),catalog->totalRenderers,
        catalog->reflectionAvailable?Localized(u8"可用","OK"):Localized(u8"受限","limited"));
    }else{
      ImGui::TextDisabled("%s",Localized(u8"正在等待游戏主线程扫描角色材质…","Waiting for game thread to scan live shaders..."));
    }
    if(!matNotice.empty()&&GetTickCount64()<matNoticeUntil){
      ImGui::TextColored({0.45f,0.92f,0.62f,1.f},"%s",matNotice.c_str());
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
        ImGui::TextColored({0.55f,0.92f,0.85f,1.f},"%s",Localized(u8"支持一键 3D 网格自动对准小腹，亦可手动微调（仅支持纯 EFF Mod）","Supports 3D Mesh Auto-Align Belly + manual tuning (Pure EFF Mod only)"));
        auto drawBodyLayerControls=[&](const char* idTag,EiemGlobalMaterials::QuickStudio::BodyOverlayLayer& ly,int alignSlot){
          ImGui::PushID(idTag);
          ImGui::PushStyleColor(ImGuiCol_Button,{0.16f,0.52f,0.68f,1.f});
          const char* btnLabel=(alignSlot==1||alignSlot==2)
              ?Localized(u8"一键自动对齐全身 (以小腹为基准)","Auto-Align Full Body (Belly Anchor)")
              :Localized(u8"一键自动对准小腹 (3D 网格)","Auto-Align Belly (3D Mesh)");
          if(ImGui::Button(btnLabel)){
            store.globalMaterials.RequestAutoAlignBelly(selectedMatTarget,alignSlot);
          }
          ImGui::PopStyleColor();
          {
            auto [aseq,amsg]=store.globalMaterials.ReadAutoAlignStatus();
            if(aseq>0&&!amsg.empty()&&store.globalMaterials.ReadAutoAlignStatusSlot()==alignSlot){
              ImGui::SameLine();
              ImGui::TextColored({0.55f,0.95f,0.75f,1.f},"%s",amsg.c_str());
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
            ly.rotate=0.f;ly.flipY=false;ly.tile=false;
            changed=true;
          }
          ImGui::PopID();
        };
        if(ImGui::Checkbox(Localized(u8"启用身体牛奶叠图###body-milk-en","Enable Body Milk Overlay###body-milk-en"),&q.bodyMilk.enabled)){changed=true;if(q.bodyMilk.enabled&&!q.bodyMilk.autoAligned&&std::fabs(q.bodyMilk.offsetX)<1e-4f&&std::fabs(q.bodyMilk.offsetY)<1e-4f)firstEnableAlignSlot=1;}
        if(q.bodyMilk.enabled){
          ImGui::Indent(12.f);
          drawBodyLayerControls("body-milk",q.bodyMilk,1);
          ImGui::Unindent(12.f);
        }
        if(ImGui::Checkbox(Localized(u8"启用身体涂鸦叠图###body-graf-en","Enable Body Graffiti Overlay###body-graf-en"),&q.bodyGraffiti.enabled)){changed=true;if(q.bodyGraffiti.enabled&&!q.bodyGraffiti.autoAligned&&std::fabs(q.bodyGraffiti.offsetX)<1e-4f&&std::fabs(q.bodyGraffiti.offsetY)<1e-4f)firstEnableAlignSlot=2;}
        if(q.bodyGraffiti.enabled){
          ImGui::Indent(12.f);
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
            q.bodyCustomTex=btexBuf;changed=true;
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
                q.bodyCustomTex=std::move(u8);changed=true;
              }
            }
          }
          ImGui::SameLine();
          if(ImGui::SmallButton(Localized(u8"清空###body-cust-clr","Clear###body-cust-clr"))){
            q.bodyCustomTex.clear();changed=true;
          }
          drawBodyLayerControls("body-cust",q.bodyCustom,3);
          ImGui::Unindent(12.f);
        }
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextColored({0.98f,0.58f,0.92f,1.f},"%s",Localized(u8"身体纹身（仅支持纯 EFF Mod，不支持 EFMI 桥接）","Body Tattoo (Pure EFF Mod Only, No EFMI Bridge)"));
        if(ImGui::Checkbox(Localized(u8"启用身体纹身###glow-tat-en","Enable Body Tattoo###glow-tat-en"),&q.glowEnabled)){changed=true;if(q.glowEnabled&&!q.glowAutoAligned&&std::fabs(q.glowOffsetX)<1e-4f&&std::fabs(q.glowOffsetY)<1e-4f)firstEnableAlignSlot=0;}
        if(q.glowEnabled){
          ImGui::Indent(12.f);
          if(ImGui::Checkbox(Localized(u8"启用发光特效（HDR Bloom）###glow-emit-en","Enable Glow Effect (HDR Bloom)###glow-emit-en"),&q.glowEmit))changed=true;
          if(!q.glowEmit){
            ImGui::TextDisabled("%s",Localized(u8"当前：普通纹身模式（直接合成到 _BaseMap；仅支持纯 EFF Mod，不支持 EFMI 桥接）","Mode: Normal Tattoo (_BaseMap; pure EFF Mod only, no EFMI bridge)"));
          }else{
            ImGui::TextDisabled("%s",Localized(u8"当前：发光纹身模式（原生 _EmissionMap + HDR Bloom；仅支持纯 EFF Mod，不支持 EFMI 桥接）","Mode: Glow Tattoo (_EmissionMap + HDR Bloom; pure EFF Mod only, no EFMI bridge)"));
          }
          ImGui::TextDisabled("%s",Localized(u8"纹样选择（每张独立记忆位置/大小/配色）","Pattern (per-pattern transform & color memory)"));
          for(int pid=1;pid<=11;++pid){
            if(pid>1&&pid!=7)ImGui::SameLine();
            const bool sel=(q.glowPattern==pid);
            if(sel)ImGui::PushStyleColor(ImGuiCol_Button,{0.78f,0.22f,0.62f,1.f});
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
            if(sel)ImGui::PushStyleColor(ImGuiCol_Button,{0.78f,0.22f,0.62f,1.f});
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
            if(ImGui::InputTextWithHint("##glow-cust-tex",Localized(u8"选择本地透明 .png 发光纹样","Select local transparent .png tattoo"),gtexBuf,sizeof(gtexBuf))){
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
          if(q.glowEmit){
            const char* animLabels[3]={
              Localized(u8"平滑呼吸光 (Smoothstep)","Smoothstep Breath"),
              Localized(u8"极光流光变色 (Aurora)","Aurora Rainbow"),
              Localized(u8"恒亮 (Steady)","Steady Glow")
            };
            if(ImGui::Combo(Localized(u8"动态光效模式###gt-anim","Animation Mode###gt-anim"),&q.glowAnimMode,animLabels,3))changed=true;
            if(q.glowAnimMode!=2){
              if(ImGui::SliderFloat(Localized(u8"呼吸/流光速度###gt-spd","Anim Speed (Hz)###gt-spd"),&q.glowSpeed,0.10f,2.50f,"%.2f"))changed=true;
              if(ImGui::SliderFloat(Localized(u8"呼吸低谷亮度比###gt-min","Valley Ratio###gt-min"),&q.glowMinRatio,0.15f,1.00f,"%.2f"))changed=true;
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

          ImGui::PushStyleColor(ImGuiCol_Button,{0.16f,0.52f,0.68f,1.f});
          if(ImGui::Button(Localized(u8"一键自动对准小腹 (3D 网格)###gt-auto-align","Auto-Align Belly (3D Mesh)###gt-auto-align"))){
            store.globalMaterials.RequestAutoAlignBelly(selectedMatTarget,0);
          }
          ImGui::PopStyleColor();
          {
            auto [aseq,amsg]=store.globalMaterials.ReadAutoAlignStatus();
            if(aseq>0&&!amsg.empty()&&store.globalMaterials.ReadAutoAlignStatusSlot()==0){
              ImGui::SameLine();
              ImGui::TextColored({0.55f,0.95f,0.75f,1.f},"%s",amsg.c_str());
            }
          }
          if(ImGui::SliderFloat(Localized(u8"水平偏移 (OX)###gt-ox","Offset X###gt-ox"),&q.glowOffsetX,-0.50f,0.50f,"%.3f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"垂直偏移 (OY)###gt-oy","Offset Y###gt-oy"),&q.glowOffsetY,-0.50f,0.50f,"%.3f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"纹样缩放 (Scale)###gt-sc","Scale###gt-sc"),&q.glowScale,0.03f,1.20f,"%.3f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"纵横比去畸变 (Aspect)###gt-asp","Aspect Ratio###gt-asp"),&q.glowAspect,0.35f,2.50f,"%.2f"))changed=true;
          if(ImGui::SliderFloat(Localized(u8"旋转角度###gt-rot","Rotate (°)###gt-rot"),&q.glowRotate,-180.f,180.f,"%.1f"))changed=true;
          if(ImGui::Checkbox(Localized(u8"垂直翻转###gt-flip","Flip Y###gt-flip"),&q.glowFlipY))changed=true;
          ImGui::SameLine();
          if(ImGui::SmallButton(Localized(u8"重置发光纹身###gt-rst","Reset Glow Tattoo###gt-rst"))){
            q.glowScale=0.22f;q.glowAspect=1.0f;q.glowOffsetX=0.f;q.glowOffsetY=0.f;
            q.glowRotate=0.f;q.glowFlipY=false;q.glowBrightness=3.2f;q.glowMinRatio=0.45f;
            q.glowSpeed=0.65f;q.glowAnimMode=0;q.glowUseTint=false;q.glowNeonCore=true;
            changed=true;
          }
          if(changed)q.SaveCurrentGlowToSlot();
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
            ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.18f,0.52f,0.88f,1.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0.24f,0.60f,0.96f,1.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(0.14f,0.44f,0.78f,1.f));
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
    ImGui::SetNextItemWidth(245);
    if(ImGui::BeginCombo("##body-target",targetLabel(selectedBodyTarget).c_str())){
      for(const auto& cid:charList){
        if(ImGui::Selectable(targetLabel(cid).c_str(),selectedBodyTarget==cid)){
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
          ImGui::TextColored({1.f,0.78f,0.35f,1.f},"%s",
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
      ImGui::TextColored({0.45f,0.92f,0.62f,1.f},"%s",bodyNotice.c_str());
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
              if(!b.semanticTag.empty())ImGui::TextColored({0.45f,0.90f,1.f,1.f},"[%s] %s",b.semanticTag.c_str(),b.name.c_str());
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
    ImGui::SetNextItemWidth(245);
    if(ImGui::BeginCombo("##face-target",targetLabel(selectedFaceTarget).c_str())){
      for(const auto& cid:charList){
        if(ImGui::Selectable(targetLabel(cid).c_str(),selectedFaceTarget==cid)){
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
      ImGui::TextColored({0.45f,0.92f,0.62f,1.f},"%s",faceNotice.c_str());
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
            auto toggleBtn=[&](const char* labelOn,const char* labelOff,bool& flag,const ImVec4& activeCol){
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
              const char** patNames=english?patNamesEn:patNamesZh;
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
    if(immediateSave){store.globalAttachments.SaveNow();saveAttachAt=0;}
    else saveAttachAt=GetTickCount64()+500;
  }
  void GlobalAttachmentsView(){
    if(!attachCfgLoaded){attachCfg=store.globalAttachments.ReadConfig();attachCfgLoaded=true;}
    auto catalog=store.globalAttachments.ReadCatalog();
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
    ImGui::SetNextItemWidth(245);
    if(ImGui::BeginCombo("##attach-target",targetLabel(selectedAttachTarget).c_str())){
      for(const auto& cid:charList){
        if(ImGui::Selectable(targetLabel(cid).c_str(),selectedAttachTarget==cid)){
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
    if(catalog){
      ImGui::TextDisabled(Localized(u8"已生效挂载=%zu · 加载中=%zu · 仅支持手动汇入",
        "Live Mounted=%zu · Pending=%zu · Manual Import Only"),
        catalog->activeMounted,catalog->pendingCount);
      if(catalog->failedCount>0&&!catalog->lastError.empty()){
        ImGui::TextColored({1.f,0.58f,0.38f,1.f},Localized(u8"加载失败(%zu): %s","Failed(%zu): %s"),
          catalog->failedCount,catalog->lastError.c_str());
      }
    }
    if(!attachNotice.empty()&&GetTickCount64()<attachNoticeUntil){
      ImGui::TextColored({0.45f,0.92f,0.62f,1.f},"%s",attachNotice.c_str());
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
      Localized(u8"手动汇入: mod:<pkg>/<eff> 或 game:assets/.../*.prefab","Manual import: mod:<pkg>/<eff> or game:assets/.../*.prefab"),
      newGamePrefabPath,sizeof(newGamePrefabPath));
    ImGui::SameLine();
    if(ImGui::Button(Localized(u8"+ 手动汇入","+ Import"))){
      std::string src=EiemGlobalMaterials::TrimLine(newGamePrefabPath);
      if(!EiemGlobalAttachments::IsValidGamePrefabSource(src)&&!EiemGlobalAttachments::IsValidModEffectSource(src)){
        attachNotice=Localized(u8"路径无效：需为 mod:<pkg>/<eff> 或 game:assets/.../*.prefab","Invalid path: use mod:<pkg>/<eff> or game:assets/.../*.prefab");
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

    ImGui::SeparatorText(Localized(u8"已汇入的骨骼挂饰","Imported Bone Attachments"));
    int removeIdx=-1;
    for(int i=0;i<int(workProf.rules.size());++i){
      auto& r=workProf.rules[size_t(i)];
      ImGui::PushID(i);
      if(ImGui::Checkbox("##en",&r.enabled))changed=true;
      ImGui::SameLine();
      const bool validSrc=EiemGlobalAttachments::IsValidGamePrefabSource(r.source)||EiemGlobalAttachments::IsValidModEffectSource(r.source);
      if(!validSrc){
        ImGui::TextColored({1.f,0.45f,0.45f,1.f},Localized(u8"[无效路径] %s","[Invalid] %s"),r.label.empty()?r.source.c_str():r.label.c_str());
      }else{
        ImGui::Text("%s",r.label.empty()?r.source.c_str():r.label.c_str());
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
      if(ImGui::DragFloat3(Localized(u8"位置 XYZ","Pos XYZ"),r.position.data(),0.005f,-5.f,5.f,"%.3f"))changed=true;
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
  void Draw() {
#ifdef EIEM_PANEL_TEST
    testItems.clear();
#endif
    ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize({float(width),float(height)});
    ImGui::SetNextWindowBgAlpha(1.f);
    ImGui::Begin("EFF controls",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
    // Top studio mode bar (Mods / Materials / Body / Face / Attach / Settings)
    auto navBtn=[&](const char* label,StudioPage target,bool requestScanOnEnter){
      const bool activePage=(studioPage==target);
      if(activePage){
        ImGui::PushStyleColor(ImGuiCol_Button,{0.25f,0.52f,0.82f,1.f});
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,{0.30f,0.60f,0.92f,1.f});
      }
      if(ImGui::Button(label)){
        studioPage=(activePage&&target!=StudioPage::Mods)?StudioPage::Mods:target;
        showSettings=(studioPage==StudioPage::Settings);
        if(requestScanOnEnter){
          if(studioPage==StudioPage::Materials)store.globalMaterials.RequestScan();
          else if(studioPage==StudioPage::Body)store.bodySculpt.RequestScan();
          else if(studioPage==StudioPage::Face)store.faceStudio.RequestScan();
          else if(studioPage==StudioPage::Attach)store.globalAttachments.RequestScan();
        }
        saveLayoutAt=GetTickCount64()+500;
      }
      if(activePage)ImGui::PopStyleColor(2);
    };
    navBtn(Localized(u8"Mod###nav-mods","Mods###nav-mods"),StudioPage::Mods,false);
    ImGui::SameLine();
    navBtn(Localized(u8"材质###nav-mat","Mat###nav-mat"),StudioPage::Materials,true);
    ImGui::SameLine();
    navBtn(Localized(u8"身材###nav-body","Body###nav-body"),StudioPage::Body,true);
    ImGui::SameLine();
    navBtn(Localized(u8"表情###nav-face","Face###nav-face"),StudioPage::Face,true);
    ImGui::SameLine();
    navBtn(Localized(u8"挂饰###nav-att","Attach###nav-att"),StudioPage::Attach,true);
    ImGui::SameLine();
    navBtn(Localized(u8"设置###settings","Settings###settings"),StudioPage::Settings,false);
    Item(Action::BrowseCharacter,"settings");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button,{0.18f,0.52f,0.44f,1.f});
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,{0.24f,0.64f,0.54f,1.f});
    if(ImGui::Button(Localized(u8"扫描角色###scan-all-chars","Scan Chars###scan-all-chars"))){
      store.globalMaterials.RequestScan();
      store.bodySculpt.RequestScan();
      store.faceStudio.RequestScan();
      store.globalAttachments.RequestScan();
      globalScanNotice=Localized(u8"已全场景扫描角色（同步刷新 材质 / 身材 / 表情 / 挂饰）",
                                 "Global scene character scan triggered (Materials / Body / Face / Attach)");
      globalScanNoticeUntil=GetTickCount64()+3000;
    }
    ImGui::PopStyleColor(2);
    if(!globalScanNotice.empty()&&GetTickCount64()<globalScanNoticeUntil){
      auto bcat=store.bodySculpt.ReadCatalog();
      if(bcat&&!bcat->detectedCharacters.empty()){
        ImGui::TextColored({0.42f,0.92f,0.68f,1.f},Localized(u8"%s · 已发现 %zu 名角色","%s · Found %zu chars"),
                           globalScanNotice.c_str(),bcat->detectedCharacters.size());
      }else{
        ImGui::TextColored({0.42f,0.92f,0.68f,1.f},"%s",globalScanNotice.c_str());
      }
    }
    if(store.modsHidden.load())ImGui::TextUnformatted(Localized(u8"所有 Mod 已临时隐藏","All Mods are temporarily hidden"));
    std::pair<std::string,std::string> nextHold;
    if(studioPage==StudioPage::Settings)Settings();
    else if(studioPage==StudioPage::Materials)GlobalMaterialsView();
    else if(studioPage==StudioPage::Body)BodySculptView();
    else if(studioPage==StudioPage::Face)FaceStudioView();
    else if(studioPage==StudioPage::Attach)GlobalAttachmentsView();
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
      const auto groupLabel=[&](const std::string& id){
        if(id==EiemCharacterMods::GlobalRules)return std::string(Localized(u8"全局规则","Global Rules"));
        return id.empty()?std::string(Localized(u8"武器与其它 Mod","Weapons and other Mods")):id;
      };
      ImGui::TextUnformatted(Localized(u8"适用范围","Scope"));ImGui::SetNextItemWidth(-1);
      const bool opened=ImGui::BeginCombo("##character",groupLabel(character).c_str());
      Item(Action::BrowseCharacter,"");
      if(opened){
        for(const auto& [id,group]:groups){
          ImGui::PushID(id.c_str());
          if(ImGui::Selectable(groupLabel(id).c_str(),id==character)&&id!=character){
            StopHold();restoreCharacter=false;Send(Action::BrowseCharacter,{},id);
          }
          Item(Action::BrowseCharacter,id);
          ImGui::PopID();
        }
        ImGui::EndCombo();
      }
      const auto& group=groups.at(character);
      if(shapeVisibilityGraph.lock()!=view->graph){
        shapeVisibility.clear();
        shapeVisibilityGraph=view->graph;
      }
      auto drawMembers=[&](auto include,auto draw){
        bool any=false;
        for(const auto& member:group.members){
          const auto& p=view->graph->at(member.package);
          if(!include(p))continue;
          any=true;ImGui::PushID(p.id.c_str());
          ImGui::SeparatorText(Label(p).c_str());
          auto shapes=shapeVisibility.find(p.id);
          if(shapes==shapeVisibility.end())shapes=shapeVisibility.emplace(p.id,ShapesWithoutKeys(p)).first;
          hiddenShapes=&shapes->second;
          draw(p);hiddenShapes=nullptr;ImGui::PopID();
        }
        if(!any)ImGui::TextDisabled("%s",Localized(u8"这个角色没有此类控件","No controls in this category for this character"));
      };
      const auto hasParameters=[](const auto& p){
        return !p.customGui.script.empty()||!p.controls.empty()||(p.program&&
          (!p.program->ui.empty()||std::any_of(p.program->parameters.begin(),p.program->parameters.end(),
             [](const auto& row){return row.second.exposed;})));
      };
      const bool applyRestoredTab=restoreTab&&!restoreCharacter;
      if(ImGui::BeginTabBar("##character-tabs")){
        auto tab=[&](const char* label,const char* id,auto draw){
          const auto title=std::string(label)+"###"+id;
          const auto flags=applyRestoredTab&&selectedTab==id?ImGuiTabItemFlags_SetSelected:ImGuiTabItemFlags_None;
          const auto show=ImGui::BeginTabItem(title.c_str(),nullptr,flags);
          Item(Action::BrowseCharacter,"tab",id);
          if(show){
            if(!restoreTab&&selectedTab!=id){selectedTab=id;saveLayoutAt=GetTickCount64()+500;}
            draw();ImGui::EndTabItem();
          }
        };
        tab(Localized(u8"外观","Appearance"),"appearance",[&]{Appearance(group);});
        tab(Localized(u8"动画","Animations"),"animation",[&]{drawMembers([](const auto& p){return !p.shapeAnimations.empty();},[&](const auto& p){Animations(p);});});
        tab(Localized(u8"按键切换","Shortcuts"),"keys",[&]{
          ImGui::TextDisabled("%s",Localized(u8"Ins 打开时暂停 Mod 切换键。","Mod shortcuts are paused while the Ins panel is open."));
          drawMembers([](const auto& p){return HasKeys(p)||(p.program&&p.program->ui.empty()&&std::any_of(p.program->actions.begin(),
            p.program->actions.end(),[](const auto& action){return action.second.exposed;}));},[&](const auto& p){Keys(p,nextHold);});
        });
        tab(Localized(u8"参数","Parameters"),"parameters",[&]{
          std::vector<const EiemDirectory::Package*> available;
          for(const auto& member:group.members)if(const auto& p=view->graph->at(member.package);hasParameters(p))
            available.push_back(&p);
          if(available.empty()){
            ImGui::TextDisabled("%s",Localized(u8"没有可调参数","No adjustable parameters"));
            return;
          }
          auto chosen=std::find_if(available.begin(),available.end(),[&](const auto* p){return p->id==parameterPackage;});
          auto current=chosen==available.end()?available.front():*chosen;
          if(available.size()>1){
            ImGui::SetNextItemWidth(-1);
            const bool choosing=ImGui::BeginCombo("##parameter-mod",Label(*current).c_str());
            Item(Action::BrowseCharacter,"parameter-mod");
            if(choosing){
              ImGuiListClipper clipper;clipper.Begin(int(available.size()));
              while(clipper.Step())for(int i=clipper.DisplayStart;i<clipper.DisplayEnd;++i){
                const auto* p=available[i];ImGui::PushID(p->id.c_str());
                if(ImGui::Selectable(Label(*p).c_str(),p==current)){parameterPackage=p->id;current=p;}
                Item(Action::BrowseCharacter,"parameter-mod",p->id);
                ImGui::PopID();
              }
              ImGui::EndCombo();
            }
          }
          drawMembers([&](const auto& p){return &p==current;},[&](const auto& p){Parameters(p);});
        });
        ImGui::EndTabBar();
        if(applyRestoredTab)restoreTab=false;
      }
    }else if(!store.modsHidden.load())ImGui::TextUnformatted(Localized(u8"没有已启用的 Mod","No enabled Mods"));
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
    if(visible){ClipCursor(nullptr);ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);}
    else{StopHold();ShowWindow(hwnd,SW_HIDE);}
  }
public:
  explicit Window(Store& store):store(store){}
  ~Window(){
    if(gui){
      ImGui::SetCurrentContext(gui);
      if(saveLayoutAt||(shown&&layoutsDrawn))SaveGuiSettings();
    }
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
    RECT r{0,0,LONG(width),LONG(height)};
    AdjustWindowRectEx(&r,style,FALSE,WS_EX_TOOLWINDOW|WS_EX_TOPMOST);
    // Cross-thread owned windows share activation/hide work with their owner.
    // Keep the panel independent so closing it never waits for Unity's HWND.
    hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"EFF",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,wc.hInstance,this);
    if(!hwnd){store.Report("stage=window-create win32="+std::to_string(GetLastError()));return false;}
    BOOL dark=TRUE;
    DwmSetWindowAttribute(hwnd,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
    store.Report("stage=imgui-context-create");
    IMGUI_CHECKVERSION();gui=ImGui::CreateContext();ImGui::SetCurrentContext(gui);
    auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;io.IniSavingRate=.5f;io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
    RegisterInsSettings();
    LoadGuiSettings();
    UpdateWindowTitle();
    RECT restored{0,0,LONG(insWidth),LONG(insHeight)};
    AdjustWindowRectExForDpi(&restored,style,FALSE,WS_EX_TOOLWINDOW|WS_EX_TOPMOST,GetDpiForWindow(hwnd));
    SetWindowPos(hwnd,nullptr,0,0,restored.right-restored.left,restored.bottom-restored.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    store.Report("stage=font-load");
    char windows[MAX_PATH]{};GetWindowsDirectoryA(windows,MAX_PATH);auto font=std::string(windows)+"/Fonts/msyh.ttc";
    if(std::filesystem::is_regular_file(std::filesystem::u8path(font)))io.Fonts->AddFontFromFileTTF(font.c_str(),17.f,nullptr,io.Fonts->GetGlyphRangesChineseFull());
    ImGui::StyleColorsDark();auto& styleSettings=ImGui::GetStyle();styleSettings.WindowPadding={18,18};styleSettings.ItemSpacing={10,10};styleSettings.FramePadding={9,6};styleSettings.FrameRounding=5;styleSettings.PopupRounding=8;styleSettings.GrabRounding=4;styleSettings.WindowBorderSize=0;
    styleSettings.Colors[ImGuiCol_WindowBg]={.045f,.055f,.075f,1.f};styleSettings.Colors[ImGuiCol_CheckMark]={.40f,.72f,1.f,1.f};
    styleSettings.Colors[ImGuiCol_Button]={.16f,.26f,.38f,.9f};styleSettings.Colors[ImGuiCol_ButtonHovered]={.22f,.37f,.54f,1.f};styleSettings.Colors[ImGuiCol_FrameBg]={.12f,.16f,.23f,.85f};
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
    auto next=store.Read();
    const bool reload=view&&next&&view->revision!=next->revision;
    if(view&&next&&(view->scope!=next->scope||view->revision!=next->revision))StopHold();
    if(reload&&!custom.empty())SaveGuiSettings();
    if(reload){custom.clear();customImages.Clear();customErrors.clear();insQueueNoticeUntil=0;}
    view=std::move(next);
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
    bool wanted=(store.open||!open.empty())&&IsWindow(game)&&!IsIconic(game);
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
      Visible(false);return;
    }
    if(firstFrame)store.Report("stage=first-frame-begin");
    if(!width||!height)return;
    RenderTarget();
    ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();
#ifdef EIEM_PANEL_TEST
    if(!testMouse.empty()){auto& io=ImGui::GetIO();io.ConfigInputTrickleEventQueue=false;io.AddFocusEvent(true);for(const auto& event:testMouse){io.AddMousePosEvent(float(std::get<0>(event)),float(std::get<1>(event)));io.AddMouseButtonEvent(0,std::get<2>(event));}testMouse.clear();}
#endif
    ImGui::NewFrame();
    if(firstFrame)store.Report("stage=first-frame-draw");
    const bool ins=store.open;
    if(ins)Draw();
    customImages.BeginFrame(open.size());
    DrawCustom(open);
    customImages.EndFrame();
    if(ins&&!drewIns&&!open.empty())ImGui::SetWindowFocus("EFF controls");
    drewIns=ins;
    DrawQueueNotice(ins);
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
  }
  static DWORD WINAPI Run(void* arg) {
    auto& store=*static_cast<Store*>(arg);
    std::unique_ptr<Window> panel;MSG message{};ULONGLONG retryAt=0;auto preferred=D3D_DRIVER_TYPE_WARP;
    while(!store.stopping){
      while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}
      try{
        if(!panel){if(!store.Visible()||GetTickCount64()<retryAt){Sleep(60);continue;}panel=std::make_unique<Window>(store);if(!panel->Create(preferred))throw std::runtime_error("stage=graphics-unavailable");}
        panel->Tick();Sleep(store.Visible()?16:60);
      }catch(const std::exception& error){
        store.Report(std::string("retryMs=3000 ")+error.what());store.failed=true;
        if(panel&&panel->rendererReady)preferred=OtherDriver(panel->graphicsDriver);
        panel.reset();retryAt=GetTickCount64()+3000;
      }
    }
    store.Close();return 0;
  }
};
} // namespace EiemControlPanel
