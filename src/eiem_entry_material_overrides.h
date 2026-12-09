#pragma once

namespace RuntimeCharacterScanner {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;

struct SceneOwner {
  Ref root;
  std::string character;
  bool isPreview = false;
};

struct ScannerApi {
  Ref animatorType;
  void* findObjects2 = nullptr; // UnityEngine.Object.FindObjectsOfType(Type, bool)
  void* findObjects1 = nullptr; // UnityEngine.Object.FindObjectsOfType(Type)
  bool initialized = false;
} scannerApi;

std::unordered_map<void*, SceneOwner> sceneOwners;
std::set<void*> knownNpcRoots;
std::set<std::string> knownNpcCodes;
int lastSceneScanFrame = -9999;
uint64_t sceneOwnerRevision = 0;

inline bool IsNpcPath(const std::string& path) {
  if (path.empty()) return false;
  const auto low = EiemGlobalMaterials::LowerAscii(path);
  return low.find("/npc/") != std::string::npos ||
         low.find("/npcs/") != std::string::npos ||
         low.find("/enemy/") != std::string::npos ||
         low.find("/enemies/") != std::string::npos ||
         low.find("/monster/") != std::string::npos ||
         low.find("/boss/") != std::string::npos ||
         low.find("/doodad/") != std::string::npos ||
         low.find("/interactive/") != std::string::npos;
}

inline bool IsNpcOrPropName(const std::string& name) {
  if (name.empty()) return false;
  const auto low = EiemGlobalMaterials::LowerAscii(name);
  return low.find("npc_") != std::string::npos ||
         low.find("_npc") != std::string::npos ||
         low.rfind("eny_", 0) == 0 ||
         low.rfind("int_", 0) == 0 ||
         low.rfind("dyn_", 0) == 0 ||
         low.rfind("att_widget_", 0) == 0 ||
         low.rfind("abilityentity_", 0) == 0 ||
         low.rfind("wpn_", 0) == 0 ||
         low.rfind("p_", 0) == 0;
}

inline bool IsKnownPlayableCode(const std::string& code) {
  return code != "minghe" && EiemGlobalMaterials::KnownCharacterZhName(code) != nullptr;
}

void RefreshNpcBlacklist() noexcept {
  namespace R = FullResourceReload;
  // Prune dead root pointers, keep knownNpcCodes for the session
  for (auto it = knownNpcRoots.begin(); it != knownNpcRoots.end();) {
    if (!Alive(*it)) it = knownNpcRoots.erase(it);
    else ++it;
  }
  auto inspect = [&](const Ref& ref, const std::string& path) {
    if (!IsNpcPath(path)) return;
    void* root = ref.Get();
    if (Alive(root)) knownNpcRoots.insert(root);
    const auto norm = R::NormalizeAssetPath(path);
    auto ch = EiemCharacterMods::Character(norm);
    if (ch.empty()) ch = EiemGlobalMaterials::ExtractCharacterCode(norm);
    if (!ch.empty() && !IsKnownPlayableCode(ch)) knownNpcCodes.insert(std::move(ch));
  };
  for (const auto& [k, part] : R::liveParts) if (part.part.Get()) inspect(part.root, part.path);
  for (const auto& [k, clone] : R::liveControlledClones) inspect(clone.root, clone.path);
  for (const auto& [k, clone] : R::liveMaterialClones) inspect(clone.root, clone.path);
}

inline bool IsExcludedNpc(void* root, const std::string& path, const std::string& ch) noexcept {
  if (IsNpcPath(path)) return true;
  if (root && knownNpcRoots.count(root)) return true;
  if (!ch.empty() && (ch == "minghe" || knownNpcCodes.count(ch))) return true;
  if (Alive(root)) {
    try {
      const auto n = String(Call(RuntimeShapes::api.name, root));
      if (IsNpcOrPropName(n)) return true;
    } catch (...) {}
  }
  return false;
}

void EnsureScannerApi() noexcept {
  if (scannerApi.initialized) return;
  scannerApi.initialized = true;
  try {
    size_t count = 0;
    auto domain = il2cpp_domain_get();
    auto assemblies = domain ? il2cpp_domain_get_assemblies(domain, &count) : nullptr;
    if (!assemblies || !count) return;
    if (auto animClass = FindClass("UnityEngine", "Animator", assemblies, count)) {
      scannerApi.animatorType = FullResourceReload::Type(animClass);
    }
    if (auto objClass = FindClass("UnityEngine", "Object", assemblies, count)) {
      scannerApi.findObjects2 = Exact(objClass, "FindObjectsOfType", {"System.Type", "System.Boolean"}, "UnityEngine.Object[]", true);
      if (!scannerApi.findObjects2) {
        scannerApi.findObjects1 = Exact(objClass, "FindObjectsOfType", {"System.Type"}, "UnityEngine.Object[]", true);
      }
    }
  } catch (...) {}
}

inline bool LooksLikePreviewName(const std::string& text) {
  const auto low = EiemGlobalMaterials::LowerAscii(text);
  return low.find("uimodel") != std::string::npos || low.find("/uimodels/") != std::string::npos;
}

std::string ResolveCharacterCodeDeep(void* root, const std::string& path, bool allowChildScan = false) noexcept {
  namespace R = FullResourceReload;
  try {
    if (IsNpcPath(path)) return {};
    if (!path.empty()) {
      const auto norm = R::NormalizeAssetPath(path);
      if (auto ch = EiemCharacterMods::Character(norm); !ch.empty()) {
        return IsExcludedNpc(root, norm, ch) ? std::string() : ch;
      }
      if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(norm); !ch.empty()) {
        return IsExcludedNpc(root, norm, ch) ? std::string() : ch;
      }
    }
    if (!Alive(root)) return {};
    const auto rootName = String(Call(RuntimeShapes::api.name, root));
    if (IsNpcOrPropName(rootName)) return {};
    if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(rootName); !ch.empty()) {
      return IsExcludedNpc(root, path, ch) ? std::string() : ch;
    }

    // Climb up to 2 parent GameObjects in case Animator sits on a child node under chr_XXXX_...
    if (R::api.goTransform && R::api.parent && R::api.componentGo) {
      void* t = Call(R::api.goTransform, root);
      for (int d = 0; d < 2 && Alive(t); ++d) {
        t = Call(R::api.parent, t);
        if (!Alive(t)) break;
        void* pgo = Call(R::api.componentGo, t);
        if (!Alive(pgo)) break;
        const auto pn = String(Call(RuntimeShapes::api.name, pgo));
        if (IsNpcOrPropName(pn)) return {};
        if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(pn); !ch.empty()) {
          return IsExcludedNpc(pgo, path, ch) ? std::string() : ch;
        }
      }
    }

    // Only scan child Renderers when explicitly allowed (known character owner, never arbitrary scene props/platforms!)
    if (allowChildScan) {
      size_t inspected = 0;
      for (const auto& comp : R::Components(root)) {
        void* rObj = comp.Get();
        if (!Alive(rObj) || !RuntimeShapes::RendererKind(rObj)) continue;
        if (++inspected > 12) break;
        if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, rObj))); !ch.empty())
          return IsExcludedNpc(root, path, ch) ? std::string() : ch;
        if (void* mesh = RuntimeShapes::SourceMesh(rObj); Alive(mesh)) {
          if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, mesh))); !ch.empty())
            return IsExcludedNpc(root, path, ch) ? std::string() : ch;
        }
        if (RuntimeMaterials::api.materials) {
          auto mats = Ref::Make(Call(RuntimeMaterials::api.materials, rObj), false);
          if (mats.Get()) {
            for (auto mat : R::ReferenceArray(mats.Get())) {
              if (!Alive(mat)) continue;
              if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, mat))); !ch.empty())
                return IsExcludedNpc(root, path, ch) ? std::string() : ch;
            }
          }
        }
      }
    }
  } catch (...) {}
  return {};
}

void PruneSceneOwners() noexcept {
  RefreshNpcBlacklist();
  for (auto it = sceneOwners.begin(); it != sceneOwners.end();) {
    if (it->second.root.Get() != it->first || !Alive(it->first) ||
        IsExcludedNpc(it->first, {}, it->second.character)) {
      it = sceneOwners.erase(it);
      ++sceneOwnerRevision;
    } else {
      ++it;
    }
  }
}

void ScanSceneAnimators(bool force = false, std::vector<std::string>* unresolvedOut = nullptr) noexcept {
  namespace R = FullResourceReload;
  if (!RuntimeShapes::enabled || !RuntimeShapes::Main()) return;
  PruneSceneOwners();
  const int frame = RuntimeShapes::lastFrame;
  if (!force && frame == lastSceneScanFrame) return;
  lastSceneScanFrame = frame;
  EnsureScannerApi();
  if (!scannerApi.animatorType.Get() || !R::api.componentGo) return;

  try {
    void* arrObj = nullptr;
    bool usedAllResources = false;
    if (scannerApi.findObjects2) {
      unsigned char includeInactive = 1;
      void* args[] = {scannerApi.animatorType.Get(), &includeInactive};
      arrObj = Call(scannerApi.findObjects2, nullptr, args);
    } else if (scannerApi.findObjects1) {
      void* args[] = {scannerApi.animatorType.Get()};
      arrObj = Call(scannerApi.findObjects1, nullptr, args);
    } else if (EffectDebug::api.allBundles) {
      void* args[] = {scannerApi.animatorType.Get()};
      arrObj = Call(EffectDebug::api.allBundles, nullptr, args);
      usedAllResources = true;
    }
    if (!arrObj) return;

    auto animArr = Ref::Make(arrObj, false);
    const auto animators = R::ReferenceArray(animArr.Get());
    size_t addedOrUpdated = 0;
    size_t unresolvedLogged = 0;

    for (void* anim : animators) {
      if (!Alive(anim)) continue;
      void* go = Call(R::api.componentGo, anim);
      if (!Alive(go)) continue;

      if (usedAllResources) {
        bool isSceneObj = false;
        if (RuntimeShapes::api.activeInHierarchy && Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy, go))
          isSceneObj = true;
        if (!isSceneObj && R::api.goTransform && R::api.parent) {
          void* t = Call(R::api.goTransform, go);
          if (Alive(t) && Alive(Call(R::api.parent, t))) isSceneObj = true;
        }
        if (!isSceneObj) {
          const auto n = String(Call(RuntimeShapes::api.name, go));
          if (n.find("(Clone)") != std::string::npos) isSceneObj = true;
        }
        if (!isSceneObj) continue;
      }

      // Climb up to 2 parents to anchor strictly on a chr_<digits>_<code> root (never platforms/props/NPCs!)
      void* anchor = go;
      std::string anchorName = String(Call(RuntimeShapes::api.name, anchor));
      if (R::api.goTransform && R::api.parent) {
        void* t = Call(R::api.goTransform, anchor);
        for (int d = 0; d < 2 && Alive(t); ++d) {
          void* pt = Call(R::api.parent, t);
          if (!Alive(pt)) break;
          void* pgo = Call(R::api.componentGo, pt);
          if (!Alive(pgo)) break;
          const auto pn = String(Call(RuntimeShapes::api.name, pgo));
          if (!IsNpcOrPropName(pn) && !EiemGlobalMaterials::ExtractCharacterCode(pn).empty()) {
            anchor = pgo;
            anchorName = pn;
          }
          t = pt;
        }
      }

      if (IsNpcOrPropName(anchorName)) continue;
      const auto ch = ResolveCharacterCodeDeep(anchor, {}, false);
      if (!ch.empty()) {
        const bool preview = LooksLikePreviewName(anchorName) || (R::liveUIModels.count(anchor) != 0);
        // Exclude static baked scene NPCs (world chr_* models without "(Clone)" that aren't UI models or tracked playable parts)
        bool isTrackedPlayable = preview;
        if (!isTrackedPlayable) {
          for (const auto& [k, part] : R::liveParts) {
            if (part.part.Get() && part.root.Get() == anchor && !IsNpcPath(part.path)) { isTrackedPlayable = true; break; }
          }
        }
        if (!isTrackedPlayable && anchorName.find("(Clone)") == std::string::npos) continue;

        auto it = sceneOwners.find(anchor);
        if (it == sceneOwners.end() || it->second.character != ch || it->second.isPreview != preview) {
          sceneOwners.insert_or_assign(anchor, SceneOwner{Ref::Make(anchor, true), ch, preview});
          ++sceneOwnerRevision;
          ++addedOrUpdated;
        }
      } else if (unresolvedOut && unresolvedLogged < 16) {
        // Only log unrecognized roots that look like humanoid characters (not VFX/props/weapons!)
        const auto lowAnchor = EiemGlobalMaterials::LowerAscii(anchorName);
        if (lowAnchor.find("postmodel") == std::string::npos && lowAnchor.find("uimodel") == std::string::npos) continue;
        bool hasBip = false;
        if (R::api.goTransform && R::api.childCount && R::api.getChild) {
          void* t = Call(R::api.goTransform, anchor);
          const int cc = Alive(t) ? Scalar<int>(R::api.childCount, t) : 0;
          for (int i = 0; i < cc && i < 16; ++i) {
            int idx = i;
            void* a[] = {&idx};
            void* c = Call(R::api.getChild, t, a);
            if (!Alive(c)) continue;
            const auto cn = EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name, c)));
            if (cn == "bip001") { hasBip = true; break; }
          }
        }
        if (hasBip) {
          unresolvedOut->push_back(anchorName);
          ++unresolvedLogged;
        }
      }
    }

    if (force) {
      std::set<std::string> chSet;
      for (const auto& [ptr, so] : sceneOwners) if (!so.character.empty()) chSet.insert(so.character);
      std::string joined;
      for (const auto& c : chSet) { if (!joined.empty()) joined += ','; joined += c; }
      Log("[CHAR-SCAN] animators=%zu sceneOwners=%zu updated=%zu chars=[%s]",
          animators.size(), sceneOwners.size(), addedOrUpdated, joined.c_str());
      if (unresolvedOut && !unresolvedOut->empty()) {
        std::string u;
        for (const auto& name : *unresolvedOut) { if (!u.empty()) u += ','; u += name; }
        Log("[CHAR-SCAN-UNRESOLVED] count=%zu roots=[%s]", unresolvedOut->size(), u.c_str());
      }
    }
  } catch (const std::exception& e) {
    static unsigned failures = 0;
    if (failures++ < 5) Log("[CHAR-SCAN-GAP] reason=%s", e.what());
  }
}
} // namespace RuntimeCharacterScanner

namespace RuntimeMaterialOverrides {
using RuntimeMaterials::Call;
using RuntimeMaterials::Ref;
using RuntimeMaterials::Scalar;
using RuntimeMaterials::api;
using Rule=EiemControlRenderRules::MaterialOverride;

// Lossless in-place Material override engine:
// - Never clones Material, never calls SetMaterialArray, never calls Object.Destroy.
// - Compatible with Unity SRP Batcher (UnityPerMaterial CBuffer) and Endfield EntityRenderHelper.
// - Snapshots each (Material*, propId) original value before first mutation and restores it
//   automatically the instant a rule is disabled, reset, or hidden via F11.

struct SavedProp {
  Rule::Kind kind=Rule::Float;
  std::array<float,4> origValues{0.f,0.f,0.f,1.f};
  Ref origTexture; // weak ref
  bool hadOrigTexture=false;
  bool activeThisPass=false;
};
struct TrackedMaterial {
  Ref material; // weak ref - never pins Unity AssetBundles
  std::string shaderName;
  std::map<int,SavedProp> saved;
};
struct Root {
  Ref object;
  std::vector<Ref> renderers;
};

std::unordered_map<void*,Root> roots;
std::unordered_map<void*,TrackedMaterial> tracked;
// Canonical pristine baseline keyed by (strippedMaterialName, shaderName, propId)
// so Unity clones ("xxx (Instance)") created AFTER an in-place mutation still know
// the true native original value and restore 100% cleanly!
std::map<std::tuple<std::string,std::string,int>,SavedProp> canonicalOriginals;
// Keep dummy symbol `renderers` so eiem_entry_reload.h memory log continues compiling cleanly.
std::unordered_map<void*,TrackedMaterial>& renderers=tracked;
std::atomic<DWORD> gameThread{0};
uint64_t ruleRevision=0,ownerRevision=0,cloneRevision=0,controlRevision=0,sceneRev=0;
uint64_t catalogGeneration=0;
ULONGLONG nextTextureKeepAlive=0,nextDirtyScan=0;
bool dirty=false;
std::vector<Rule> appliedRules;
std::tuple<size_t,size_t,size_t> lastApplyLog{size_t(-1),size_t(-1),size_t(-1)};

std::string StripInstanceSuffix(std::string name){
  constexpr const char suffix[]=" (Instance)";
  constexpr size_t suffixLen=sizeof(suffix)-1;
  while(name.size()>=suffixLen&&name.compare(name.size()-suffixLen,suffixLen,suffix)==0){
    name.resize(name.size()-suffixLen);
  }
  return name;
}

bool MatchesShader(const std::string& pattern,const std::string& shaderName){
  return EiemGlobalMaterials::ShaderMatchesPattern(pattern,shaderName);
}

std::array<float,4> ApplyHsvShift(std::array<float,4> c,const std::array<float,4>& params){
  const float peak=std::max({1.f,c[0],c[1],c[2]});
  const float r=std::max(0.f,c[0]/peak),g=std::max(0.f,c[1]/peak),b=std::max(0.f,c[2]/peak);
  const float mx=std::max({r,g,b}),mn=std::min({r,g,b}),d=mx-mn;
  float h=0.f;
  if(d>1e-6f){
    if(mx==r)h=(g-b)/d+(g<b?6.f:0.f);
    else if(mx==g)h=(b-r)/d+2.f;
    else h=(r-g)/d+4.f;
    h/=6.f;
  }
  float s=mx>1e-6f?d/mx:0.f;
  float v=mx;
  h=std::fmod(h+params[0]+10.f,1.f);
  s=std::clamp(s*params[1],0.f,1.f);
  v=std::max(0.f,v*params[2]);
  const float f=h*6.f;
  const int sector=int(std::floor(f))%6;
  const float frac=f-std::floor(f);
  const float p=v*(1.f-s),q=v*(1.f-frac*s),t=v*(1.f-(1.f-frac)*s);
  float nr=v,ng=t,nb=p;
  switch(sector){
    case 0:nr=v;ng=t;nb=p;break;
    case 1:nr=q;ng=v;nb=p;break;
    case 2:nr=p;ng=v;nb=t;break;
    case 3:nr=p;ng=q;nb=v;break;
    case 4:nr=t;ng=p;nb=v;break;
    default:nr=v;ng=p;nb=q;break;
  }
  return {nr*peak,ng*peak,nb*peak,std::max(0.f,c[3]*params[3])};
}

std::array<float,4> ReadMaterialBase(void* material,int id,Rule::Kind kind,bool& hasBase){
  std::array<float,4> base{0.f,0.f,0.f,1.f};
  hasBase=false;
  try{
    void* a[]={&id};
    if(kind==Rule::Float){
      if(api.getMaterialFloat){base[0]=Scalar<float>(api.getMaterialFloat,material,a);hasBase=true;}
      else if(api.getMaterialFloatIcall){base[0]=api.getMaterialFloatIcall(material,id);hasBase=true;}
    }else if(kind==Rule::Color){
      if(api.getMaterialColor){base=Scalar<std::array<float,4>>(api.getMaterialColor,material,a);hasBase=true;}
      else if(api.getMaterialColorIcall){api.getMaterialColorIcall(material,id,&base);hasBase=true;}
      else if(api.getMaterialVector){base=Scalar<std::array<float,4>>(api.getMaterialVector,material,a);hasBase=true;}
      else if(api.getMaterialVectorIcall){api.getMaterialVectorIcall(material,id,&base);hasBase=true;}
    }else if(kind==Rule::Vector){
      if(api.getMaterialVector){base=Scalar<std::array<float,4>>(api.getMaterialVector,material,a);hasBase=true;}
      else if(api.getMaterialVectorIcall){api.getMaterialVectorIcall(material,id,&base);hasBase=true;}
    }
  }catch(...){}
  return base;
}

void WriteMaterialValue(void* material,int id,Rule::Kind kind,std::array<float,4> val){
  int propId=id;
  void* args[]={&propId,val.data()};
  const auto setter=kind==Rule::Float?api.materialFloat:kind==Rule::Color?api.materialColor:api.materialVector;
  if(setter)Call(setter,material,args);
}

void RestoreProp(void* material,int id,const SavedProp& sp){
  try{
    if(sp.kind==Rule::Texture){
      if(api.texture){
        void* tex=RuntimeMaterials::UnwrapOriginalBaseMap(sp.origTexture.Get());
        if(tex&&!RuntimeShapes::Alive(tex))tex=nullptr;
        if(!tex&&api.getMaterialTexture){
          int gid=id;
          void* ga[]={&gid};
          void* curTex=Call(api.getMaterialTexture,material,ga);
          if(curTex&&RuntimeMaterials::IsCompositedBaseMap(curTex)){
            void* unwrapped=RuntimeMaterials::UnwrapOriginalBaseMap(curTex);
            if(unwrapped&&RuntimeShapes::Alive(unwrapped))tex=unwrapped;
          }
        }
        if(!tex&&sp.hadOrigTexture){
          Log("[MATERIAL-OVERRIDE-SKIP-NULL-RESTORE] propId=%d (avoiding solid-white null texture)",id);
          return;
        }
        int propId=id;
        void* args[]={&propId,tex};
        Call(api.texture,material,args);
      }
    }else{
      WriteMaterialValue(material,id,sp.kind,sp.origValues);
    }
  }catch(const std::exception& error){
    Log("[MATERIAL-OVERRIDE-GAP] restoreProp=%s",error.what());
  }
}

__declspec(noinline) void RestoreAll() noexcept {
  for(auto& [matPtr,entry]:tracked){
    void* mat=entry.material.Get();
    if(mat==matPtr&&RuntimeShapes::Alive(mat)){
      for(const auto& [propId,sp]:entry.saved)RestoreProp(mat,propId,sp);
    }
  }
  // Also sweep any Unity-cloned materials in cached roots that may still hold a composited _BaseMap
  if(api.getMaterialTexture&&api.texture&&api.propertyId&&!RuntimeMaterials::compositeToTrueOrig.empty()){
    try{
      auto bmKey=Ref::Make(il2cpp_string_new("_BaseMap"),false);
      void* ka[]={bmKey.Get()};
      int bmId=Scalar<int>(api.propertyId,nullptr,ka);
      for(auto& [rootPtr,root]:roots){
        for(const auto& comp:root.renderers){
          void* rObj=comp.Get();
          if(!RuntimeShapes::Alive(rObj))continue;
          auto matsArr=Ref::Make(Call(api.materials,rObj),false);
          if(!matsArr.Get())continue;
          for(auto mat:FullResourceReload::ReferenceArray(matsArr.Get())){
            if(!RuntimeShapes::Alive(mat))continue;
            void* ga[]={&bmId};
            void* curTex=Call(api.getMaterialTexture,mat,ga);
            if(RuntimeMaterials::IsCompositedBaseMap(curTex)){
              void* trueOrig=RuntimeMaterials::UnwrapOriginalBaseMap(curTex);
              if(trueOrig&&RuntimeShapes::Alive(trueOrig)){
                void* sa[]={&bmId,trueOrig};
                Call(api.texture,mat,sa);
              }
            }
          }
        }
      }
    }catch(...){}
  }
  tracked.clear();
  roots.clear();
  appliedRules.clear();
}

// Pass-through hooks kept compatible with RuntimeMaterials (no MPB fighting or cloning needed)
void Write(void* renderer,void* block,int index){
  RuntimeMaterials::originalSlot(renderer,block,index);
}
bool Read(void*,void*,int){return false;}
void GlobalChanged(void*){}
void BeforeMaterials(void*){}
void MaterialsChanged(void*){
  if(gameThread.load(std::memory_order_relaxed)==GetCurrentThreadId()&&!appliedRules.empty()){
    dirty=true;
  }
}

void ProbeFallbackProperties(void* material,std::vector<EiemGlobalMaterials::ShaderProp>& out){
  static const char* const kCandidates[]={
    "_BaseColor","_MainColor","_Color","_TintColor","_AlbedoColor","_SkinColor","_HairColor","_EyeColor","_IrisColor",
    "_ShadowColor","_FirstShadowColor","_SecondShadowColor","_ShadowTint","_DarkColor","_SSSColor","_SubsurfaceColor",
    "_Smoothness","_SmoothnessScale","_Roughness","_RoughnessScale","_Glossiness","_Metallic","_SpecColor","_SpecularColor",
    "_SpecularIntensity","_SpecIntensity","_OutlineWidth","_OutLineWidth","_OutlineScale","_LineWidth","_OutlineColor",
    "_RimColor","_RimIntensity","_EmissionColor","_EmissiveColor","_BumpScale","_Cutoff","_Alpha"
  };
  for(const char* cname:kCandidates){
    auto key=Ref::Make(il2cpp_string_new(cname),false);
    void* args[]={key.Get()};
    if(!Scalar<unsigned char>(api.has,material,args))continue;
    int id=Scalar<int>(api.propertyId,nullptr,args);
    void* idArgs[]={&id};
    EiemGlobalMaterials::ShaderProp sp;
    sp.name=cname;
    bool matched=false;
    if(api.hasColor&&Scalar<unsigned char>(api.hasColor,material,idArgs)){
      sp.type=EiemGlobalMaterials::ShaderProp::Color;
      sp.sample=ReadMaterialBase(material,id,Rule::Color,sp.hasSample);
      matched=true;
    }else if(api.hasFloat&&Scalar<unsigned char>(api.hasFloat,material,idArgs)){
      sp.type=EiemGlobalMaterials::ShaderProp::Float;
      sp.sample=ReadMaterialBase(material,id,Rule::Float,sp.hasSample);
      matched=true;
    }else if(api.hasVector&&Scalar<unsigned char>(api.hasVector,material,idArgs)){
      sp.type=EiemGlobalMaterials::ShaderProp::Vector;
      sp.sample=ReadMaterialBase(material,id,Rule::Vector,sp.hasSample);
      matched=true;
    }
    if(matched)out.push_back(std::move(sp));
  }
}

void ScanLiveShaders() noexcept {
  namespace R=FullResourceReload;
  if(!RuntimeMaterials::enabled||!R::api.shader)return;
  try{
    auto catalog=std::make_shared<EiemGlobalMaterials::ShaderCatalog>();
    catalog->generation=++catalogGeneration;
    const bool managedRefl=(api.shaderPropCount&&api.shaderPropName&&api.shaderPropType);
    const bool icallRefl=(api.shaderPropCountIcall&&api.shaderPropNameIcall&&api.shaderPropTypeIcall);
    const bool matNamesRefl=(api.materialPropNamesIcall!=nullptr);
    catalog->reflectionAvailable=(managedRefl||icallRefl||matNamesRefl);
    RuntimeCharacterScanner::ScanSceneAnimators(true);
    std::set<void*> seenRoots;
    std::vector<std::pair<Ref,std::string>> liveRoots;
    std::set<std::string> detectedChars;
    const auto collectRoot=[&](const Ref& ref,const std::string& path){
      auto root=ref.Get();
      if(!root||!RuntimeShapes::Alive(root)||!seenRoots.insert(root).second)return;
      if(RuntimeCharacterScanner::IsNpcPath(path))return;
      std::string ch=RuntimeCharacterScanner::ResolveCharacterCodeDeep(root,path,false);
      if(ch.empty()||RuntimeCharacterScanner::IsExcludedNpc(root,path,ch))return;
      detectedChars.insert(ch);
      liveRoots.emplace_back(ref,std::move(ch));
    };
    for(const auto& [key,part]:R::liveParts)if(part.part.Get())collectRoot(part.root,part.path);
    for(const auto& [key,model]:R::liveUIModels)if(model.loader.Get())collectRoot(model.root,model.path);
    for(const auto& [key,clone]:R::liveControlledClones)collectRoot(clone.root,clone.path);
    for(const auto& [key,clone]:R::liveMaterialClones)collectRoot(clone.root,clone.path);
    for(const auto& [key,so]:RuntimeCharacterScanner::sceneOwners)collectRoot(so.root,{});
    std::set<void*> seenRenderers;
    std::map<std::string,EiemGlobalMaterials::ShaderInfo> byName;
    for(const auto& [rootRef,rootChar]:liveRoots){
      auto root=rootRef.Get();
      if(!RuntimeShapes::Alive(root))continue;
      for(const auto& comp:R::Components(root)){
        auto rObj=comp.Get();
        if(!RuntimeShapes::Alive(rObj)||!RuntimeShapes::RendererKind(rObj)||!seenRenderers.insert(rObj).second)continue;
        if(api.shadowMode&&Scalar<int>(api.shadowMode,rObj)==3)continue;
        ++catalog->totalRenderers;
        auto materials=Ref::Make(Call(api.materials,rObj),false);
        if(!materials.Get())continue;
        for(auto material:R::ReferenceArray(materials.Get())){
          if(!RuntimeShapes::Alive(material))continue;
          if(rootChar.empty()){
            try{
              auto mc=EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name,material)));
              if(!mc.empty())detectedChars.insert(std::move(mc));
            }catch(...){}
          }
          auto shader=Ref::Make(Call(R::api.shader,material),false);
          if(!RuntimeShapes::Alive(shader.Get()))continue;
          const auto shaderName=String(Call(RuntimeShapes::api.name,shader.Get()));
          if(shaderName.empty())continue;
          auto [it,inserted]=byName.try_emplace(shaderName,EiemGlobalMaterials::ShaderInfo{shaderName,0,{}});
          ++it->second.rendererCount;
          if(!inserted)continue;
          if(managedRefl||icallRefl){
            const int propCount=managedRefl?Scalar<int>(api.shaderPropCount,shader.Get()):api.shaderPropCountIcall(shader.Get());
            for(int pi=0;pi<propCount&&pi<512;++pi){
              try{
                int idx=pi;
                void* idxArgs[]={&idx};
                void* nameObj=managedRefl?Call(api.shaderPropName,shader.Get(),idxArgs):api.shaderPropNameIcall(shader.Get(),idx);
                const auto propName=String(nameObj);
                if(propName.empty())continue;
                const int propType=managedRefl?Scalar<int>(api.shaderPropType,shader.Get(),idxArgs):api.shaderPropTypeIcall(shader.Get(),idx);
                EiemGlobalMaterials::ShaderProp sp;
                sp.name=propName;
                sp.type=propType;
                if(propType==EiemGlobalMaterials::ShaderProp::Range){
                  if(api.shaderPropRange){
                    auto lim=Scalar<std::array<float,2>>(api.shaderPropRange,shader.Get(),idxArgs);
                    sp.rangeMin=lim[0];sp.rangeMax=lim[1];
                  }else if(api.shaderPropRangeIcall){
                    std::array<float,2> lim{0.f,1.f};
                    api.shaderPropRangeIcall(shader.Get(),idx,&lim);
                    sp.rangeMin=lim[0];sp.rangeMax=lim[1];
                  }
                }
                auto keyStr=Ref::Make(il2cpp_string_new(propName.c_str()),false);
                void* idArgs[]={keyStr.Get()};
                int propId=Scalar<int>(api.propertyId,nullptr,idArgs);
                if(propType==EiemGlobalMaterials::ShaderProp::Float||propType==EiemGlobalMaterials::ShaderProp::Range){
                  sp.sample=ReadMaterialBase(material,propId,Rule::Float,sp.hasSample);
                }else if(propType==EiemGlobalMaterials::ShaderProp::Color){
                  sp.sample=ReadMaterialBase(material,propId,Rule::Color,sp.hasSample);
                }else if(propType==EiemGlobalMaterials::ShaderProp::Vector){
                  sp.sample=ReadMaterialBase(material,propId,Rule::Vector,sp.hasSample);
                }
                it->second.properties.push_back(std::move(sp));
              }catch(...){}
            }
          }else if(matNamesRefl){
            for(int mpt:{0,2,3}){
              try{
                auto arr=Ref::Make(api.materialPropNamesIcall(material,mpt),false);
                if(!arr.Get())continue;
                for(auto strObj:R::ReferenceArray(arr.Get())){
                  const auto propName=String(strObj);
                  if(propName.empty())continue;
                  auto keyStr=Ref::Make(il2cpp_string_new(propName.c_str()),false);
                  void* idArgs[]={keyStr.Get()};
                  int propId=Scalar<int>(api.propertyId,nullptr,idArgs);
                  void* typedArgs[]={&propId};
                  EiemGlobalMaterials::ShaderProp sp;
                  sp.name=propName;
                  if(mpt==0){
                    sp.type=EiemGlobalMaterials::ShaderProp::Float;
                    sp.sample=ReadMaterialBase(material,propId,Rule::Float,sp.hasSample);
                  }else if(mpt==2){
                    const bool isCol=api.hasColor&&Scalar<unsigned char>(api.hasColor,material,typedArgs);
                    sp.type=isCol?EiemGlobalMaterials::ShaderProp::Color:EiemGlobalMaterials::ShaderProp::Vector;
                    sp.sample=ReadMaterialBase(material,propId,isCol?Rule::Color:Rule::Vector,sp.hasSample);
                  }else{
                    sp.type=EiemGlobalMaterials::ShaderProp::Texture;
                  }
                  it->second.properties.push_back(std::move(sp));
                }
              }catch(...){}
            }
          }
          if(it->second.properties.empty()){
            ProbeFallbackProperties(material,it->second.properties);
          }
        }
      }
    }
    catalog->shaders.reserve(byName.size());
    for(auto& [name,info]:byName)catalog->shaders.push_back(std::move(info));
    std::stable_sort(catalog->shaders.begin(),catalog->shaders.end(),[](const auto& a,const auto& b){
      const bool ac=a.name.rfind("HGRP/Character",0)==0;
      const bool bc=b.name.rfind("HGRP/Character",0)==0;
      if(ac!=bc)return ac;
      return a.name<b.name;
    });
    // Dump discovered HGRP/Character* shader properties for easy inspection/preset tuning
    const auto cfgPath=RuntimeControls::panel.globalMaterials.configPath;
    if(!cfgPath.empty()){
      try{
        std::ofstream dump(cfgPath.parent_path()/"eff_shader_dump.txt",std::ios::binary|std::ios::trunc);
        if(dump){
          for(const auto& s:catalog->shaders){
            if(s.name.rfind("HGRP/Character",0)!=0&&s.name.find("Character")==std::string::npos)continue;
            dump<<"=== "<<s.name<<" (slots="<<s.rendererCount<<", props="<<s.properties.size()<<") ===\n";
            for(const auto& p:s.properties){
              const char* tn=p.type==0?"Color":p.type==1?"Vec4":p.type==2?"Float":p.type==3?"Range":p.type==4?"Texture":"Int";
              dump<<"  ["<<tn<<"] "<<p.name;
              if(p.hasSample){
                if(p.type==2||p.type==3)dump<<" = "<<p.sample[0];
                else dump<<" = ("<<p.sample[0]<<", "<<p.sample[1]<<", "<<p.sample[2]<<", "<<p.sample[3]<<")";
              }
              dump<<"\n";
            }
          }
        }
      }catch(...){}
    }
    catalog->detectedCharacters.assign(detectedChars.begin(),detectedChars.end());
    Log("[GLOBAL-MATERIAL-SCAN] shaders=%zu renderers=%zu chars=%zu mode=%s",
        catalog->shaders.size(),catalog->totalRenderers,catalog->detectedCharacters.size(),
        managedRefl?"managed":icallRefl?"icall":matNamesRefl?"matNames":"probe");
    for(const auto& s:catalog->shaders){
      if(s.name.rfind("HGRP/Character",0)==0){
        Log("[GLOBAL-MATERIAL-SHADER] name=%s slots=%zu props=%zu",s.name.c_str(),s.rendererCount,s.properties.size());
      }
    }
    RuntimeControls::panel.globalMaterials.PublishCatalog(std::move(catalog));
  }catch(const std::exception& error){
    Log("[GLOBAL-MATERIAL-SCAN-GAP] reason=%s",error.what());
  }
}

void Frame() noexcept {
  using namespace RuntimeControls;
  namespace R=FullResourceReload;
  if(!RuntimeMaterials::enabled||!R::api.shader)return;
  if(panel.globalMaterials.scanRequested.exchange(false,std::memory_order_acq_rel)){
    ScanLiveShaders();
  }else if(panel.open.load(std::memory_order_relaxed)){
    static uint64_t autoScanOwnerRev=~uint64_t(0);
    static ULONGLONG autoScanAt=0;
    const uint64_t curRev=R::ownerRevision+RuntimeCharacterScanner::sceneOwnerRevision;
    if(autoScanOwnerRev!=curRev){autoScanOwnerRev=curRev;autoScanAt=GetTickCount64()+450;}
    if(autoScanAt&&GetTickCount64()>=autoScanAt){autoScanAt=0;ScanLiveShaders();}
  }
  const auto now=GetTickCount64();
  if(!materialOverrides.empty()&&now>=nextTextureKeepAlive){
    nextTextureKeepAlive=now+10000;
    for(const auto& rule:materialOverrides){
      if(rule.kind==Rule::Texture&&!rule.texturePath.empty()&&
         rule.texturePath.rfind("procedural:heart_basemap",0)!=0&&
         rule.texturePath.rfind("procedural:face_basemap",0)!=0&&
         rule.texturePath.rfind("procedural:hair_basemap",0)!=0&&
         rule.texturePath.rfind("procedural:body_basemap",0)!=0){
        RuntimeMaterials::RequestDissolveTexture(rule.texturePath);
      }
    }
  }
  if(materialOverrides.empty()&&tracked.empty()){
    if(!appliedRules.empty()){appliedRules.clear();roots.clear();dirty=false;}
    return;
  }
  const bool ownersChanged=ownerRevision!=R::ownerRevision||cloneRevision!=R::materialCloneRevision||
                           sceneRev!=RuntimeCharacterScanner::sceneOwnerRevision;
  const bool controlsChanged=controlRevision!=revision;
  const bool dirtyReady=dirty&&now>=nextDirtyScan;
  if(ruleRevision==materialOverrideRevision&&!ownersChanged&&!controlsChanged&&!dirtyReady)return;
  gameThread.store(GetCurrentThreadId(),std::memory_order_relaxed);
  try{
    ruleRevision=materialOverrideRevision;
    ownerRevision=R::ownerRevision;
    cloneRevision=R::materialCloneRevision;
    sceneRev=RuntimeCharacterScanner::sceneOwnerRevision;
    controlRevision=revision;
    if(dirtyReady){dirty=false;nextDirtyScan=now+250;}
    appliedRules=materialOverrides;
    for(const auto& rule:appliedRules){
      if(rule.kind==Rule::Texture&&(
         rule.texturePath.rfind("procedural:face_basemap",0)==0||
         rule.texturePath.rfind("procedural:hair_basemap",0)==0||
         rule.texturePath.rfind("procedural:body_basemap",0)==0)){
        RuntimeMaterials::ExportOverlayBridgeStandalone(rule.texturePath);
      }
    }

    if(appliedRules.empty()){
      RestoreAll();
      lastApplyLog={0,0,0};
      Log("[MATERIAL-OVERRIDE-RESTORE] all=1");
      return;
    }

    // Mark all currently tracked properties inactive; anything still inactive at end of pass gets restored!
    for(auto& [matPtr,entry]:tracked){
      for(auto& [propId,sp]:entry.saved)sp.activeThisPass=false;
    }

    // Collect live roots and their renderers (cached per root, weak refs)
    struct OwnerInfo {Ref root;std::set<std::string> paths;std::string character;bool isCharacter=false;};
    std::unordered_map<void*,OwnerInfo> owners;
    const auto add=[&](const Ref& ref,const std::string& path){
      auto root=ref.Get();
      if(!RuntimeShapes::Alive(root)||RuntimeCharacterScanner::IsNpcPath(path))return;
      const auto resolvedCh=RuntimeCharacterScanner::ResolveCharacterCodeDeep(root,path,false);
      if(RuntimeCharacterScanner::IsExcludedNpc(root,path,resolvedCh))return;
      auto& info=owners.try_emplace(root,OwnerInfo{ref,{},{},false}).first->second;
      if(!path.empty()){
        const auto norm=R::NormalizeAssetPath(path);
        info.paths.insert(norm);
        const auto ch=EiemCharacterMods::Character(norm);
        if(!ch.empty()){info.isCharacter=true;if(info.character.empty())info.character=ch;}
      }
      if(info.character.empty()&&!resolvedCh.empty()){
        info.character=resolvedCh;
        info.isCharacter=true;
      }
    };
    for(const auto& [key,part]:R::liveParts)if(part.part.Get())add(part.root,part.path);
    for(const auto& [key,model]:R::liveUIModels)if(model.loader.Get())add(model.root,model.path);
    for(const auto& [key,clone]:R::liveControlledClones)add(clone.root,clone.path);
    for(const auto& [key,clone]:R::liveMaterialClones)add(clone.root,clone.path);
    for(const auto& [key,so]:RuntimeCharacterScanner::sceneOwners)add(so.root,{});
    for(auto it=roots.begin();it!=roots.end();)
      if(!owners.count(it->first))it=roots.erase(it);else ++it;

    // Collect unique live Material* instances from all matching renderers
    struct MatVisit {
      std::string shaderName;
      std::string character;
      bool isCharacter=false;
      std::set<std::string> meshes;
      std::set<std::string> paths;
    };
    std::unordered_map<void*,MatVisit> uniqueMats;
    std::set<void*> seenRenderers;
    const bool anyMeshFilter=std::any_of(appliedRules.begin(),appliedRules.end(),[](const Rule& r){return !r.mesh.empty();});

    for(const auto& [rootPtr,owner]:owners){
      auto found=roots.find(rootPtr);
      if(found==roots.end()||found->second.object.Get()!=rootPtr){
        Root candidate{owner.root,{}};
        for(const auto& comp:R::Components(rootPtr)){
          auto obj=comp.Get();
          if(RuntimeShapes::Alive(obj)&&RuntimeShapes::RendererKind(obj))
            candidate.renderers.push_back(Ref::Make(obj,true));
        }
        found=roots.insert_or_assign(rootPtr,std::move(candidate)).first;
      }
      for(const auto& comp:found->second.renderers){
        auto rObj=comp.Get();
        if(!RuntimeShapes::Alive(rObj)||!seenRenderers.insert(rObj).second)continue;
        if(api.shadowMode&&Scalar<int>(api.shadowMode,rObj)==3)continue;
        std::string meshName,sourceMeshName;
        if(anyMeshFilter){
          const auto m=RuntimeShapes::SourceMesh(rObj);
          meshName=RuntimeShapes::Alive(m)?String(Call(RuntimeShapes::api.name,m)):std::string();
          auto src=RuntimeControls::specs.find(meshName);
          if(src!=RuntimeControls::specs.end())sourceMeshName=src->second.target.asset;
        }
        auto matsArr=Ref::Make(Call(api.materials,rObj),false);
        if(!matsArr.Get())continue;
        for(auto mat:R::ReferenceArray(matsArr.Get())){
          if(!RuntimeShapes::Alive(mat))continue;
          auto [it,inserted]=uniqueMats.try_emplace(mat);
          if(inserted){
            auto shader=Ref::Make(Call(R::api.shader,mat),false);
            if(RuntimeShapes::Alive(shader.Get())){
              it->second.shaderName=String(Call(RuntimeShapes::api.name,shader.Get()));
            }
          }
          it->second.isCharacter=it->second.isCharacter||owner.isCharacter;
          if(it->second.character.empty()&&!owner.character.empty())it->second.character=owner.character;
          if(it->second.character.empty()){
            try{
              auto mc=EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name,mat)));
              if(!mc.empty()){it->second.character=std::move(mc);it->second.isCharacter=true;}
            }catch(...){}
          }
          if(!meshName.empty())it->second.meshes.insert(meshName);
          if(!sourceMeshName.empty())it->second.meshes.insert(sourceMeshName);
          if(!owner.paths.empty())it->second.paths.insert(owner.paths.begin(),owner.paths.end());
        }
      }
    }

    // Resolve property IDs once per frame
    std::vector<int> rulePropIds(appliedRules.size(),0);
    for(size_t ri=0;ri<appliedRules.size();++ri){
      auto key=Ref::Make(il2cpp_string_new(appliedRules[ri].property.c_str()),false);
      void* a[]={key.Get()};
      rulePropIds[ri]=Scalar<int>(api.propertyId,nullptr,a);
    }

    size_t appliedMaterials=0,appliedProps=0;
    for(const auto& [matPtr,visit]:uniqueMats){
      if(visit.shaderName.empty()||!RuntimeShapes::Alive(matPtr))continue;
      const bool shaderIsChar=visit.shaderName.rfind("HGRP/Character",0)==0||visit.shaderName.find("Character")!=std::string::npos;

      // Group matching rules by propId; per-character rules override global rules cleanly
      struct PropGroup {std::vector<size_t> charRules,globalRules;};
      std::map<int,PropGroup> byPropRaw;
      for(size_t ri=0;ri<appliedRules.size();++ri){
        const auto& rule=appliedRules[ri];
        if(!MatchesShader(rule.shader,visit.shaderName))continue;
        if(!rule.character.empty()&&rule.character!=visit.character)continue;
        if(rule.characterOnly&&!visit.isCharacter&&!shaderIsChar)continue;
        if(!rule.mesh.empty()&&!visit.meshes.count(rule.mesh))continue;
        if(!rule.path.empty()&&!visit.paths.count(rule.path))continue;
        if(rule.kind==Rule::Texture&&rule.texturePath.rfind("procedural:face_basemap",0)==0){
          std::string mn;
          try{mn=EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name,matPtr)));}catch(...){}
          bool isFace=(mn.find("face")!=std::string::npos);
          if(!isFace&&api.getMaterialTexture){
            try{
              int bid=rulePropIds[ri];void* ba[]={&bid};
              void* bt=RuntimeMaterials::UnwrapOriginalBaseMap(Call(api.getMaterialTexture,matPtr,ba));
              if(RuntimeShapes::Alive(bt)){
                auto tn=EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name,bt)));
                if(tn.find("face")!=std::string::npos)isFace=true;
              }
            }catch(...){}
          }
          if(!isFace)continue;
        }
        else if(rule.kind==Rule::Texture&&rule.texturePath.rfind("procedural:body_basemap",0)==0){
          std::string mn;
          try{mn=EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name,matPtr)));}catch(...){}
          bool isFace=(mn.find("face")!=std::string::npos);
          if(!isFace&&api.getMaterialTexture){
            try{
              int bid=rulePropIds[ri];void* ba[]={&bid};
              void* bt=RuntimeMaterials::UnwrapOriginalBaseMap(Call(api.getMaterialTexture,matPtr,ba));
              if(RuntimeShapes::Alive(bt)){
                auto tn=EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name,bt)));
                if(tn.find("face")!=std::string::npos)isFace=true;
              }
            }catch(...){}
          }
          if(isFace)continue;
        }
        auto key=Ref::Make(il2cpp_string_new(rule.property.c_str()),false);
        void* a[]={key.Get()};
        if(!Scalar<unsigned char>(api.has,matPtr,a))continue;
        int id=rulePropIds[ri];
        if(rule.kind!=Rule::Texture){
          const auto has=rule.kind==Rule::Float?api.hasFloat:rule.kind==Rule::Color?api.hasColor:api.hasVector;
          void* ta[]={&id};
          if(has&&!Scalar<unsigned char>(has,matPtr,ta)){
            if(!(rule.kind==Rule::Color&&api.hasVector&&Scalar<unsigned char>(api.hasVector,matPtr,ta)))continue;
          }
        }else if(!api.texture){
          continue;
        }
        auto& grp=byPropRaw[id];
        if(!rule.character.empty())grp.charRules.push_back(ri);
        else grp.globalRules.push_back(ri);
      }
      if(byPropRaw.empty())continue;
      std::map<int,std::vector<size_t>> byProp;
      for(auto& [pid,grp]:byPropRaw){
        byProp.emplace(pid,!grp.charRules.empty()?std::move(grp.charRules):std::move(grp.globalRules));
      }

      auto& entry=tracked.try_emplace(matPtr,TrackedMaterial{Ref::Make(matPtr,true),visit.shaderName,{}}).first->second;
      if(entry.material.Get()!=matPtr){
        entry.material=Ref::Make(matPtr,true);
        entry.shaderName=visit.shaderName;
        entry.saved.clear();
      }
      std::string baseMatName;
      try{baseMatName=StripInstanceSuffix(String(Call(RuntimeShapes::api.name,matPtr)));}catch(...){}
      ++appliedMaterials;

      for(const auto& [propId,ruleIndices]:byProp){
        const auto& firstRule=appliedRules[ruleIndices.front()];
        auto spIt=entry.saved.find(propId);
        if(spIt==entry.saved.end()){
          SavedProp sp;
          const auto canonKey=std::make_tuple(baseMatName,visit.shaderName,propId);
          auto canonIt=!baseMatName.empty()?canonicalOriginals.find(canonKey):canonicalOriginals.end();
          if(canonIt!=canonicalOriginals.end()&&canonIt->second.kind==firstRule.kind){
            sp=canonIt->second;
          }else{
            sp.kind=firstRule.kind;
            if(firstRule.kind==Rule::Texture){
              if(api.getMaterialTexture){
                int pid=propId;
                void* a[]={&pid};
                void* origTex=RuntimeMaterials::UnwrapOriginalBaseMap(Call(api.getMaterialTexture,matPtr,a));
                if(RuntimeShapes::Alive(origTex)){sp.origTexture=Ref::Make(origTex,true);sp.hadOrigTexture=true;}
              }
            }else{
              bool hb=false;
              sp.origValues=ReadMaterialBase(matPtr,propId,firstRule.kind,hb);
            }
            if(!baseMatName.empty()&&canonicalOriginals.size()<4096){
              canonicalOriginals.emplace(canonKey,sp);
            }
          }
          spIt=entry.saved.emplace(propId,std::move(sp)).first;
        }
        auto& sp=spIt->second;
        sp.activeThisPass=true;
        ++appliedProps;

        if(firstRule.kind==Rule::Texture){
          const auto& texRule=appliedRules[ruleIndices.back()];
          if(!texRule.texturePath.empty()){
            if(texRule.texturePath.rfind("procedural:heart_basemap",0)==0){
              void* compTex=RuntimeMaterials::CompositeHeartOnBaseMap(sp.origTexture.Get(),texRule.texturePath);
              if(compTex&&RuntimeShapes::Alive(compTex)){
                int pid=propId;
                void* ta[]={&pid,compTex};
                Call(api.texture,matPtr,ta);
              }
            }else if(texRule.texturePath.rfind("procedural:face_basemap",0)==0||
                     texRule.texturePath.rfind("procedural:hair_basemap",0)==0||
                     texRule.texturePath.rfind("procedural:body_basemap",0)==0){
              void* compTex=RuntimeMaterials::CompositeFaceOverlayOnBaseMap(sp.origTexture.Get(),texRule.texturePath);
              if(compTex&&RuntimeShapes::Alive(compTex)){
                int pid=propId;
                void* ta[]={&pid,compTex};
                Call(api.texture,matPtr,ta);
              }
            }else if(const auto* lease=RuntimeMaterials::RequestDissolveTexture(texRule.texturePath)){
              if(lease->source.Get()&&RuntimeShapes::Alive(lease->source.Get())){
                int pid=propId;
                void* ta[]={&pid,lease->source.Get()};
                Call(api.texture,matPtr,ta);
              }
            }
          }
          continue;
        }

        std::array<float,4> cur=sp.origValues;
        Rule::Kind finalKind=sp.kind;
        for(size_t ri:ruleIndices){
          const auto& rule=appliedRules[ri];
          finalKind=rule.kind;
          if(rule.kind==Rule::Float){
            if(rule.op==Rule::Set)cur[0]=rule.values[0];
            else if(rule.op==Rule::Multiply)cur[0]=cur[0]*rule.values[0];
            else if(rule.op==Rule::Add)cur[0]=cur[0]+rule.values[0];
          }else if(rule.op==Rule::HsvShift){
            cur=ApplyHsvShift(cur,rule.values);
          }else{
            for(unsigned c=0;c<4;++c){
              if(rule.componentMask&&!(rule.componentMask&(1u<<c)))continue;
              if(rule.op==Rule::Set)cur[c]=rule.values[c];
              else if(rule.op==Rule::Multiply)cur[c]=cur[c]*rule.values[c];
              else if(rule.op==Rule::Add)cur[c]=cur[c]+rule.values[c];
            }
          }
        }
        WriteMaterialValue(matPtr,propId,finalKind,cur);
      }
    }

    // Granularly restore any previously modified property that is no longer targeted
    for(auto it=tracked.begin();it!=tracked.end();){
      void* mat=it->second.material.Get();
      if(mat!=it->first||!RuntimeShapes::Alive(mat)){
        it=tracked.erase(it);
        continue;
      }
      for(auto pit=it->second.saved.begin();pit!=it->second.saved.end();){
        if(!pit->second.activeThisPass){
          RestoreProp(mat,pit->first,pit->second);
          pit=it->second.saved.erase(pit);
        }else{
          ++pit;
        }
      }
      if(it->second.saved.empty())it=tracked.erase(it);
      else ++it;
    }

    const auto summary=std::make_tuple(appliedRules.size(),appliedMaterials,appliedProps);
    if(summary!=lastApplyLog){
      lastApplyLog=summary;
      Log("[MATERIAL-OVERRIDE-APPLY] rules=%zu materials=%zu props=%zu tracked=%zu",
          appliedRules.size(),appliedMaterials,appliedProps,tracked.size());
    }
  }catch(const std::exception& error){
    RestoreAll();
    Log("[MATERIAL-OVERRIDE-GAP] frame=%s",error.what());
  }
}
}
