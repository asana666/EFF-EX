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
std::unordered_map<void*, Ref> knownNpcRoots;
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

inline bool IsRootActive(void* root) noexcept {
  if (!Alive(root)) return false;
  if (!RuntimeShapes::api.activeInHierarchy) return true;
  try {
    return Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy, root) != 0;
  } catch (...) {
    return true;
  }
}

inline bool IsKnownPlayableCode(const std::string& code) {
  return code != "minghe" && EiemGlobalMaterials::KnownCharacterZhName(code) != nullptr;
}

void RefreshNpcBlacklist() noexcept {
  namespace R = FullResourceReload;
  // Prune dead root pointers, keep knownNpcCodes for the session
  for (auto it = knownNpcRoots.begin(); it != knownNpcRoots.end();) {
    if (it->second.Get() != it->first || !Alive(it->first)) it = knownNpcRoots.erase(it);
    else ++it;
  }
  auto inspect = [&](const Ref& ref, const std::string& path) {
    if (!IsNpcPath(path)) return;
    void* root = ref.Get();
    if (Alive(root) && !knownNpcRoots.count(root)) knownNpcRoots.emplace(root, Ref::Make(root, true));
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
  if (root) { auto it = knownNpcRoots.find(root); if (it != knownNpcRoots.end() && it->second.Get() == root) return true; }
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
    if (it->second.root.Get() != it->first || !IsRootActive(it->first) ||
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

      if (IsNpcOrPropName(anchorName) || !IsRootActive(anchor)) continue;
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
  std::string keywordName;
  bool origKeywordEnabled=false;
  bool activeThisPass=false;
};
struct TrackedMaterial {
  Ref material; // weak ref - never pins Unity AssetBundles
  std::string shaderName;
  std::string character;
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
    }else if(sp.kind==Rule::Keyword){
      if(!sp.keywordName.empty()&&(sp.origKeywordEnabled?api.keywordOn:api.keywordOff)){
        auto kw=Ref::Make(il2cpp_string_new(sp.keywordName.c_str()),false);
        void* ka[]={kw.Get()};
        Call(sp.origKeywordEnabled?api.keywordOn:api.keywordOff,material,ka);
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
      if(!root||!RuntimeCharacterScanner::IsRootActive(root)||!seenRoots.insert(root).second)return;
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
    std::map<std::string,std::set<std::string>> keywordsByShader;
    std::map<std::string,std::set<std::string>> probedKeywordsByShader;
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
          if(R::api.materialKeywords){
            try{
              auto kwArr=Ref::Make(Call(R::api.materialKeywords,material),false);
              if(kwArr.Get()){
                auto& kwSet=keywordsByShader[shaderName];
                for(auto strObj:R::ReferenceArray(kwArr.Get())){
                  auto kw=String(strObj);
                  if(!kw.empty())kwSet.insert(std::move(kw));
                }
              }
            }catch(...){}
          }
          if(!inserted)continue;
          if(api.keywordIndex&&api.keywordCount&&(shaderName.rfind("HGRP/Character",0)==0||shaderName.find("Character")!=std::string::npos)){
            try{
              void* ca[]={shader.Get()};
              const unsigned kwCount=Scalar<unsigned>(api.keywordCount,nullptr,ca);
              static const char* kProbeKws[]={
                "_USE_EMISSION","_EMISSION","_EMISSION_ON","_USEEMISSION_ON","USE_EMISSION",
                "_EMISSION_MAP","_USE_EMISSION_MAP","_EMISSIONMAP","_EMISSION_ALPHA_BRIGHT_BREATH",
                "_EMISSION_BREATH","_USE_EMISSION_BREATH","_EMISSION_MAP_ON","EMISSION_ON","EMISSION"
              };
              auto& pSet=probedKeywordsByShader[shaderName];
              for(const char* cand:kProbeKws){
                auto ks=Ref::Make(il2cpp_string_new(cand),false);
                void* ia[]={shader.Get(),ks.Get()};
                const unsigned idx=Scalar<unsigned>(api.keywordIndex,nullptr,ia);
                if(idx<kwCount)pSet.insert(cand);
              }
            }catch(...){}
          }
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
            if(auto kit=keywordsByShader.find(s.name);kit!=keywordsByShader.end()&&!kit->second.empty()){
              dump<<"  [ActiveKeywords]";
              for(const auto& kw:kit->second)dump<<" "<<kw;
              dump<<"\n";
            }
            if(auto pit=probedKeywordsByShader.find(s.name);pit!=probedKeywordsByShader.end()&&!pit->second.empty()){
              dump<<"  [ProbedEmissionKeywords]";
              for(const auto& kw:pit->second)dump<<" "<<kw;
              dump<<"\n";
            }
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
        if(s.name=="HGRP/CharacterNPR"||s.name=="HGRP/CharacterNPR_Skin"){
          std::string akw,pkw;
          if(auto kit=keywordsByShader.find(s.name);kit!=keywordsByShader.end())
            for(const auto& kw:kit->second){if(!akw.empty())akw+=",";akw+=kw;}
          if(auto pit=probedKeywordsByShader.find(s.name);pit!=probedKeywordsByShader.end())
            for(const auto& kw:pit->second){if(!pkw.empty())pkw+=",";pkw+=kw;}
          Log("[SHADER-KEYWORDS] shader=%s active=[%s] probedEmission=[%s]",s.name.c_str(),akw.c_str(),pkw.c_str());
        }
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
  }
  if(panel.globalMaterials.autoAlignRequested.exchange(false,std::memory_order_acq_rel)){
    const auto [targetChar, targetSlot]=panel.globalMaterials.TakeAutoAlignRequest();
    try{
      struct MeshReadApi {
        bool init=false;
        void *getUv=nullptr,*getTriangles=nullptr,*getVertCount=nullptr,*getSubMeshCount=nullptr;
        void *getNativeVb=nullptr,*getNativeIb=nullptr;
        void* (*icNativeVb)(void*,int)=nullptr;
        void* (*icNativeIb)(void*)=nullptr;
        int (*icVbStride)(void*,int)=nullptr;
        int (*icAttrStream)(void*,int)=nullptr;
        int (*icAttrOffset)(void*,int)=nullptr;
        int (*icAttrFormat)(void*,int)=nullptr;
        uint32_t (*icIdxStart)(void*,int)=nullptr;
        uint32_t (*icIdxCount)(void*,int)=nullptr;
        uint32_t (*icBaseVert)(void*,int)=nullptr;
        int (*icIdxFmt)(void*)=nullptr;
      };
      static MeshReadApi ma;
      if(!ma.init){
        ma.init=true;
        size_t ac=0;
        auto dom=il2cpp_domain_get();
        auto asms=dom?il2cpp_domain_get_assemblies(dom,&ac):nullptr;
        if(asms&&ac){
          if(auto mc=FindClass("UnityEngine","Mesh",asms,ac)){
            ma.getUv=Exact(mc,"get_uv",{},"UnityEngine.Vector2[]",false);
            ma.getTriangles=Exact(mc,"GetTriangles",{"System.Int32"},"System.Int32[]",false);
            ma.getVertCount=Exact(mc,"get_vertexCount",{},"System.Int32",false);
            ma.getSubMeshCount=Exact(mc,"get_subMeshCount",{},"System.Int32",false);
            ma.getNativeVb=Exact(mc,"GetNativeVertexBufferPtr",{"System.Int32"},"System.IntPtr",false);
            ma.getNativeIb=Exact(mc,"GetNativeIndexBufferPtr",{},"System.IntPtr",false);
          }
        }
        auto res=[](const char* sig){return il2cpp_resolve_icall?il2cpp_resolve_icall(sig):nullptr;};
        ma.icNativeVb=reinterpret_cast<void*(*)(void*,int)>(res("UnityEngine.Mesh::GetNativeVertexBufferPtr(System.Int32)"));
        if(!ma.icNativeVb)ma.icNativeVb=reinterpret_cast<void*(*)(void*,int)>(res("UnityEngine.Mesh::GetNativeVertexBufferPtr"));
        if(!ma.icNativeVb)ma.icNativeVb=reinterpret_cast<void*(*)(void*,int)>(res("UnityEngine.Mesh::Internal_GetNativeVertexBufferPtr"));
        ma.icNativeIb=reinterpret_cast<void*(*)(void*)>(res("UnityEngine.Mesh::GetNativeIndexBufferPtr()"));
        if(!ma.icNativeIb)ma.icNativeIb=reinterpret_cast<void*(*)(void*)>(res("UnityEngine.Mesh::GetNativeIndexBufferPtr"));
        if(!ma.icNativeIb)ma.icNativeIb=reinterpret_cast<void*(*)(void*)>(res("UnityEngine.Mesh::Internal_GetNativeIndexBufferPtr"));
        ma.icVbStride=reinterpret_cast<int(*)(void*,int)>(res("UnityEngine.Mesh::GetVertexBufferStride(System.Int32)"));
        if(!ma.icVbStride)ma.icVbStride=reinterpret_cast<int(*)(void*,int)>(res("UnityEngine.Mesh::GetVertexBufferStride"));
        ma.icAttrStream=reinterpret_cast<int(*)(void*,int)>(res("UnityEngine.Mesh::GetVertexAttributeStream(UnityEngine.Rendering.VertexAttribute)"));
        if(!ma.icAttrStream)ma.icAttrStream=reinterpret_cast<int(*)(void*,int)>(res("UnityEngine.Mesh::GetVertexAttributeStream"));
        ma.icAttrOffset=reinterpret_cast<int(*)(void*,int)>(res("UnityEngine.Mesh::GetVertexAttributeOffset(UnityEngine.Rendering.VertexAttribute)"));
        if(!ma.icAttrOffset)ma.icAttrOffset=reinterpret_cast<int(*)(void*,int)>(res("UnityEngine.Mesh::GetVertexAttributeOffset"));
        ma.icAttrFormat=reinterpret_cast<int(*)(void*,int)>(res("UnityEngine.Mesh::GetVertexAttributeFormat(UnityEngine.Rendering.VertexAttribute)"));
        if(!ma.icAttrFormat)ma.icAttrFormat=reinterpret_cast<int(*)(void*,int)>(res("UnityEngine.Mesh::GetVertexAttributeFormat"));
        ma.icIdxStart=reinterpret_cast<uint32_t(*)(void*,int)>(res("UnityEngine.Mesh::GetIndexStartImpl(System.Int32)"));
        if(!ma.icIdxStart)ma.icIdxStart=reinterpret_cast<uint32_t(*)(void*,int)>(res("UnityEngine.Mesh::GetIndexStart(System.Int32)"));
        ma.icIdxCount=reinterpret_cast<uint32_t(*)(void*,int)>(res("UnityEngine.Mesh::GetIndexCountImpl(System.Int32)"));
        if(!ma.icIdxCount)ma.icIdxCount=reinterpret_cast<uint32_t(*)(void*,int)>(res("UnityEngine.Mesh::GetIndexCount(System.Int32)"));
        ma.icBaseVert=reinterpret_cast<uint32_t(*)(void*,int)>(res("UnityEngine.Mesh::GetBaseVertexImpl(System.Int32)"));
        if(!ma.icBaseVert)ma.icBaseVert=reinterpret_cast<uint32_t(*)(void*,int)>(res("UnityEngine.Mesh::GetBaseVertex(System.Int32)"));
        ma.icIdxFmt=reinterpret_cast<int(*)(void*)>(res("UnityEngine.Mesh::get_indexFormat()"));
        if(!ma.icIdxFmt)ma.icIdxFmt=reinterpret_cast<int(*)(void*)>(res("UnityEngine.Mesh::get_indexFormat"));
      }

      auto fp16ToF32=[](uint16_t h)->float{
        const uint32_t s=(uint32_t(h&0x8000u))<<16;
        uint32_t e=(h>>10)&0x1Fu;
        uint32_t m=h&0x03FFu;
        uint32_t out=0;
        if(e==0){
          if(m==0){out=s;}
          else{
            e=127-14;
            while((m&0x0400u)==0){m<<=1;--e;}
            m&=0x03FFu;
            out=s|(e<<23)|(m<<13);
          }
        }else if(e==31){
          out=s|0x7F800000u|(m<<13);
        }else{
          out=s|((e+112u)<<23)|(m<<13);
        }
        float f=0.f;
        std::memcpy(&f,&out,sizeof(f));
        return f;
      };

      auto readD3D11Buffer=[](void* nativePtr,std::vector<unsigned char>& outBytes)->bool{
        outBytes.clear();
        if(!nativePtr)return false;
        auto* srcBuf=static_cast<ID3D11Buffer*>(nativePtr);
        D3D11_BUFFER_DESC desc{};
        srcBuf->GetDesc(&desc);
        if(desc.ByteWidth==0||desc.ByteWidth>64u*1024u*1024u)return false;
        ID3D11Device* dev=nullptr;
        srcBuf->GetDevice(&dev);
        if(!dev)return false;
        ID3D11DeviceContext* ctx=nullptr;
        dev->GetImmediateContext(&ctx);
        if(!ctx){dev->Release();return false;}
        D3D11_BUFFER_DESC sdesc=desc;
        sdesc.Usage=D3D11_USAGE_STAGING;
        sdesc.BindFlags=0;
        sdesc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        sdesc.MiscFlags=0;
        ID3D11Buffer* staging=nullptr;
        bool ok=false;
        if(SUCCEEDED(dev->CreateBuffer(&sdesc,nullptr,&staging))&&staging){
          ctx->CopyResource(staging,srcBuf);
          D3D11_MAPPED_SUBRESOURCE mapped{};
          if(SUCCEEDED(ctx->Map(staging,0,D3D11_MAP_READ,0,&mapped))&&mapped.pData){
            outBytes.resize(desc.ByteWidth);
            std::memcpy(outBytes.data(),mapped.pData,desc.ByteWidth);
            ctx->Unmap(staging,0);
            ok=true;
          }
          staging->Release();
        }
        ctx->Release();
        dev->Release();
        return ok;
      };

      if(!RuntimeShapes::api.mesh){
        panel.globalMaterials.SetAutoAlignStatus("3D mesh API unavailable", targetSlot);
      }else{
        RuntimeCharacterScanner::ScanSceneAnimators(false);
        std::set<void*> seenRoots;
        std::vector<std::pair<void*,std::string>> candRoots;
        auto addRoot=[&](const Ref& ref,const std::string& path){
          void* r=ref.Get();
          if(!r||!RuntimeShapes::Alive(r)||!seenRoots.insert(r).second)return;
          if(RuntimeCharacterScanner::IsNpcPath(path))return;
          std::string ch=RuntimeCharacterScanner::ResolveCharacterCodeDeep(r,path,false);
          if(ch.empty()||RuntimeCharacterScanner::IsExcludedNpc(r,path,ch))return;
          if(!targetChar.empty()&&ch!=targetChar)return;
          candRoots.emplace_back(r,std::move(ch));
        };
        for(const auto& [k,part]:R::liveParts)if(part.part.Get())addRoot(part.root,part.path);
        for(const auto& [k,model]:R::liveUIModels)if(model.loader.Get())addRoot(model.root,model.path);
        for(const auto& [k,so]:RuntimeCharacterScanner::sceneOwners)addRoot(so.root,{});

        int bmId=0;
        if(api.propertyId){
          auto bk=Ref::Make(il2cpp_string_new("_BaseMap"),false);void* ba[]={bk.Get()};
          bmId=Scalar<int>(api.propertyId,nullptr,ba);
        }

        struct Vert { float x,y,z,u,v; };
        std::vector<Vert> bestVerts;
        std::vector<Vert> fallbackVerts;
        std::string matchedChar,matchedMesh,matchedMat,readMode;
        std::string fbChar,fbMesh,fbMat,fbMode;
        int matchedSubmesh=-1,fbSubmesh=-1;
        int mergedMeshes=0,fbMeshes=0;
        std::set<void*> seenMeshes;
        using RendEnabledFn = bool (*)(void*);
        static RendEnabledFn icRendEnabled = nullptr;
        static bool icRendEnabledInit = false;
        if(!icRendEnabledInit){
          icRendEnabledInit=true;
          if(il2cpp_resolve_icall) icRendEnabled=reinterpret_cast<RendEnabledFn>(il2cpp_resolve_icall("UnityEngine.Renderer::get_enabled"));
        }

        for(const auto& [root,ch]:candRoots){
          for(const auto& comp:R::Components(root)){
            void* rObj=comp.Get();
            if(!RuntimeShapes::Alive(rObj)||RuntimeShapes::RendererKind(rObj)!=137)continue;
            if(api.shadowMode&&Scalar<int>(api.shadowMode,rObj)==3)continue;
            bool isVis=true;
            std::string rGoName;
            try{
              if(R::api.componentGo){
                void* rgo=Call(R::api.componentGo,rObj);
                if(RuntimeShapes::Alive(rgo)){
                  rGoName=EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name,rgo)));
                  if(RuntimeShapes::api.activeInHierarchy&&!Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy,rgo))isVis=false;
                }
              }
              if(isVis&&icRendEnabled&&!icRendEnabled(rObj))isVis=false;
            }catch(...){}
            if(rGoName.find("shadowproxy")!=std::string::npos)continue;
            const bool isLodLow=(rGoName.find("_lod1")!=std::string::npos||rGoName.find("_lod2")!=std::string::npos||rGoName.find("_lod3")!=std::string::npos);
            if(isLodLow)continue;
            auto mats=Ref::Make(Call(api.materials,rObj),false);
            if(!mats.Get())continue;
            auto matList=R::ReferenceArray(mats.Get());
            std::vector<int> skinSubmeshes;
            std::string firstSkinMatName;
            for(size_t mi=0;mi<matList.size();++mi){
              void* mat=matList[mi];
              if(!RuntimeShapes::Alive(mat))continue;
              auto sh=Ref::Make(Call(R::api.shader,mat),false);
              if(!RuntimeShapes::Alive(sh.Get()))continue;
              if(String(Call(RuntimeShapes::api.name,sh.Get()))!="HGRP/CharacterNPR_Skin")continue;
              std::string mn=EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name,mat)));
              bool isFace=(mn.find("face")!=std::string::npos);
              if(!isFace&&api.getMaterialTexture&&bmId!=0){
                int bid=bmId;void* ba[]={&bid};
                void* bt=RuntimeMaterials::UnwrapOriginalBaseMap(Call(api.getMaterialTexture,mat,ba));
                if(RuntimeShapes::Alive(bt)){
                  if(EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name,bt))).find("face")!=std::string::npos)isFace=true;
                }
              }
              if(!isFace){
                skinSubmeshes.push_back(int(mi));
                if(firstSkinMatName.empty())firstSkinMatName=mn;
              }
            }
            if(skinSubmeshes.empty())continue;

            auto meshObj=Ref::Make(Call(RuntimeShapes::api.mesh,rObj),false);
            if(!RuntimeShapes::Alive(meshObj.Get()))continue;
            if(!seenMeshes.insert(meshObj.Get()).second)continue;
            const int subCount=ma.getSubMeshCount?Scalar<int>(ma.getSubMeshCount,meshObj.Get()):1;

            std::vector<Vert> allVerts;
            std::vector<uint8_t> inSkin;
            std::string mode;

            // Path 1: CPU-readable mesh (EFF .effres mods)
            if(RuntimeShapes::api.vertices&&ma.getUv){
              auto vArr=Ref::Make(Call(RuntimeShapes::api.vertices,meshObj.Get()),false);
              auto uvArr=Ref::Make(Call(ma.getUv,meshObj.Get()),false);
              size_t vLen=0,uvLen=0;
              if(vArr.Get()&&uvArr.Get()&&ArrayLength(vArr.Get(),&vLen)&&ArrayLength(uvArr.Get(),&uvLen)){
                const size_t n=std::min(vLen,uvLen);
                if(n>=100&&n<=250000){
                  std::vector<float> posRaw(n*3),uvRaw(n*2);
                  if(CopyRaw((char*)vArr.Get()+32,posRaw.data(),n*3*sizeof(float))&&
                     CopyRaw((char*)uvArr.Get()+32,uvRaw.data(),n*2*sizeof(float))){
                    allVerts.resize(n);
                    for(size_t i=0;i<n;++i){
                      allVerts[i]={posRaw[i*3+0],posRaw[i*3+1],posRaw[i*3+2],uvRaw[i*2+0],uvRaw[i*2+1]};
                    }
                    inSkin.assign(n,0);
                    if(ma.getTriangles&&subCount>1){
                      for(int sm:skinSubmeshes){
                        if(sm>=subCount)continue;
                        int smIdx=sm;void* sa[]={&smIdx};
                        auto tArr=Ref::Make(Call(ma.getTriangles,meshObj.Get(),sa),false);
                        size_t tLen=0;
                        if(tArr.Get()&&ArrayLength(tArr.Get(),&tLen)&&tLen>0&&tLen<=2000000){
                          std::vector<int> tris(tLen);
                          if(CopyRaw((char*)tArr.Get()+32,tris.data(),tLen*sizeof(int))){
                            for(int vi:tris)if(vi>=0&&size_t(vi)<n)inSkin[size_t(vi)]=1;
                          }
                        }
                      }
                    }else{
                      std::fill(inSkin.begin(),inSkin.end(),1);
                    }
                    mode="cpu";
                  }
                }
              }
            }

            // Path 2: D3D11 GPU Staging Buffer readback via direct UnityEngine.Mesh icalls (works on isReadable=false!)
            auto fetchNativeVb=[&](int streamIdx)->void*{
              if(ma.icNativeVb)return ma.icNativeVb(meshObj.Get(),streamIdx);
              if(ma.getNativeVb){
                try{
                  int s=streamIdx; void* a[]={&s};
                  return reinterpret_cast<void*>(Scalar<uintptr_t>(ma.getNativeVb,meshObj.Get(),a));
                }catch(...){}
              }
              return nullptr;
            };
            auto fetchNativeIb=[&]()->void*{
              if(ma.icNativeIb)return ma.icNativeIb(meshObj.Get());
              if(ma.getNativeIb){
                try{
                  return reinterpret_cast<void*>(Scalar<uintptr_t>(ma.getNativeIb,meshObj.Get()));
                }catch(...){}
              }
              return nullptr;
            };
            const bool hasNativeVb=(ma.icNativeVb!=nullptr||ma.getNativeVb!=nullptr);
            const bool hasNativeIb=(ma.icNativeIb!=nullptr||ma.getNativeIb!=nullptr);
            if(allVerts.empty()){
              Log("[GLOW-AUTO-ALIGN-GPU-PROBE] ch=%s mat=%s subCount=%d icall=(vc=%d vb=%d st=%d as=%d ao=%d af=%d ib=%d)",
                  ch.c_str(),firstSkinMatName.c_str(),subCount,
                  int(ma.getVertCount!=nullptr),int(hasNativeVb),int(ma.icVbStride!=nullptr),
                  int(ma.icAttrStream!=nullptr),int(ma.icAttrOffset!=nullptr),int(ma.icAttrFormat!=nullptr),
                  int(hasNativeIb));
            }
            if(allVerts.empty()&&ma.getVertCount&&hasNativeVb&&ma.icVbStride&&ma.icAttrStream&&ma.icAttrOffset&&ma.icAttrFormat){
              const int vCnt=Scalar<int>(ma.getVertCount,meshObj.Get());
              if(vCnt>=100&&vCnt<=250000){
                const int posStream=ma.icAttrStream(meshObj.Get(),0); // Position=0
                const int posOff=ma.icAttrOffset(meshObj.Get(),0);
                const int posFmt=ma.icAttrFormat(meshObj.Get(),0);
                const int uvStream=ma.icAttrStream(meshObj.Get(),4);  // TexCoord0=4
                const int uvOff=ma.icAttrOffset(meshObj.Get(),4);
                const int uvFmt=ma.icAttrFormat(meshObj.Get(),4);
                if(posStream>=0&&uvStream>=0&&(posFmt==0||posFmt==1)&&(uvFmt==0||uvFmt==1)){
                  const int posStride=ma.icVbStride(meshObj.Get(),posStream);
                  const int uvStride=ma.icVbStride(meshObj.Get(),uvStream);
                  void* posVbPtr=fetchNativeVb(posStream);
                  void* uvVbPtr=(uvStream==posStream)?posVbPtr:fetchNativeVb(uvStream);
                  std::vector<unsigned char> posBytes,uvBytes;
                  const bool okPos=posStride>0&&readD3D11Buffer(posVbPtr,posBytes);
                  const bool okUv=okPos&&((uvStream==posStream)?true:(uvStride>0&&readD3D11Buffer(uvVbPtr,uvBytes)));
                  const auto& uvSrc=(uvStream==posStream)?posBytes:uvBytes;
                  const size_t posNeed=size_t(vCnt-1)*size_t(posStride)+size_t(posOff)+(posFmt==0?12u:6u);
                  const size_t uvNeed=size_t(vCnt-1)*size_t(uvStride)+size_t(uvOff)+(uvFmt==0?8u:4u);
                  Log("[GLOW-AUTO-ALIGN-GPU-LAYOUT] ch=%s vCnt=%d pos(s=%d off=%d fmt=%d str=%d bytes=%zu) uv(s=%d off=%d fmt=%d str=%d bytes=%zu) okPos=%d okUv=%d",
                      ch.c_str(),vCnt,posStream,posOff,posFmt,posStride,posBytes.size(),
                      uvStream,uvOff,uvFmt,uvStride,uvSrc.size(),int(okPos),int(okUv));
                  if(okUv&&posBytes.size()>=posNeed&&uvSrc.size()>=uvNeed){
                    allVerts.resize(size_t(vCnt));
                    for(int i=0;i<vCnt;++i){
                      const unsigned char* pb=posBytes.data()+size_t(i)*size_t(posStride)+size_t(posOff);
                      const unsigned char* ub=uvSrc.data()+size_t(i)*size_t(uvStride)+size_t(uvOff);
                      float x=0,y=0,z=0,u=0,v=0;
                      if(posFmt==0){
                        std::memcpy(&x,pb+0,4);std::memcpy(&y,pb+4,4);std::memcpy(&z,pb+8,4);
                      }else{
                        uint16_t hx,hy,hz;std::memcpy(&hx,pb+0,2);std::memcpy(&hy,pb+2,2);std::memcpy(&hz,pb+4,2);
                        x=fp16ToF32(hx);y=fp16ToF32(hy);z=fp16ToF32(hz);
                      }
                      if(uvFmt==0){
                        std::memcpy(&u,ub+0,4);std::memcpy(&v,ub+4,4);
                      }else{
                        uint16_t hu,hv;std::memcpy(&hu,ub+0,2);std::memcpy(&hv,ub+2,2);
                        u=fp16ToF32(hu);v=fp16ToF32(hv);
                      }
                      allVerts[size_t(i)]={x,y,z,u,v};
                    }
                    inSkin.assign(size_t(vCnt),0);
                    bool filteredSub=false;
                    if(subCount>1&&hasNativeIb&&ma.icIdxStart&&ma.icIdxCount&&ma.icIdxFmt){
                      void* ibPtr=fetchNativeIb();
                      const int idxFmt=ma.icIdxFmt(meshObj.Get()); // 0=UInt16, 1=UInt32
                      const size_t idxSize=(idxFmt==1)?4u:2u;
                      std::vector<unsigned char> ibBytes;
                      if(readD3D11Buffer(ibPtr,ibBytes)){
                        for(int sm:skinSubmeshes){
                          if(sm>=subCount)continue;
                          const uint32_t iStart=ma.icIdxStart(meshObj.Get(),sm);
                          const uint32_t iCount=ma.icIdxCount(meshObj.Get(),sm);
                          const uint32_t baseV=ma.icBaseVert?ma.icBaseVert(meshObj.Get(),sm):0u;
                          if(size_t(iStart+iCount)*idxSize<=ibBytes.size()){
                            for(uint32_t k=0;k<iCount;++k){
                              uint32_t vi=0;
                              if(idxSize==4){std::memcpy(&vi,ibBytes.data()+size_t(iStart+k)*4,4);}
                              else{uint16_t v16=0;std::memcpy(&v16,ibBytes.data()+size_t(iStart+k)*2,2);vi=v16;}
                              vi+=baseV;
                              if(vi<uint32_t(vCnt)){inSkin[vi]=1;filteredSub=true;}
                            }
                          }
                        }
                      }
                    }
                    if(!filteredSub)std::fill(inSkin.begin(),inSkin.end(),1);
                    mode="gpu-staging";
                  }
                }
              }
            }

            if(!allVerts.empty()){
              std::vector<Vert> skinVerts;
              skinVerts.reserve(allVerts.size());
              for(size_t i=0;i<allVerts.size();++i){
                if(inSkin[i])skinVerts.push_back(allVerts[i]);
              }
              if(!skinVerts.empty()){
                std::string mName;
                try{mName=String(Call(RuntimeShapes::api.name,meshObj.Get()));}catch(...){}
                if(isVis){
                  float mx0=1e9f,mx1=-1e9f,my0=1e9f,my1=-1e9f,mz0=1e9f,mz1=-1e9f;
                  for(const auto& sv:skinVerts){
                    if(sv.x<mx0)mx0=sv.x; if(sv.x>mx1)mx1=sv.x;
                    if(sv.y<my0)my0=sv.y; if(sv.y>my1)my1=sv.y;
                    if(sv.z<mz0)mz0=sv.z; if(sv.z>mz1)mz1=sv.z;
                  }
                  Log("[GLOW-AUTO-ALIGN-MESH] ch=%s mesh=%s mode=%s verts=%zu x=[%.2f..%.2f] y=[%.2f..%.2f] z=[%.2f..%.2f]",
                      ch.c_str(),mName.c_str(),mode.c_str(),skinVerts.size(),mx0,mx1,my0,my1,mz0,mz1);
                  bestVerts.insert(bestVerts.end(),skinVerts.begin(),skinVerts.end());
                  ++mergedMeshes;
                  if(matchedChar.empty()||skinVerts.size()>2000){
                    matchedChar=ch;matchedMat=firstSkinMatName;matchedSubmesh=skinSubmeshes.front();readMode=mode;matchedMesh=mName;
                  }
                }else{
                  fallbackVerts.insert(fallbackVerts.end(),skinVerts.begin(),skinVerts.end());
                  ++fbMeshes;
                  if(fbChar.empty()||skinVerts.size()>2000){
                    fbChar=ch;fbMat=firstSkinMatName;fbSubmesh=skinSubmeshes.front();fbMode=mode;fbMesh=mName;
                  }
                }
              }
            }
          }
          if(!bestVerts.empty())break;
        }
        if(bestVerts.size()<80&&fallbackVerts.size()>=80){
          bestVerts=std::move(fallbackVerts);
          matchedChar=fbChar;matchedMesh=fbMesh;matchedMat=fbMat;matchedSubmesh=fbSubmesh;readMode=fbMode;mergedMeshes=fbMeshes;
        }

        if(bestVerts.size()<80){
          panel.globalMaterials.SetAutoAlignStatus("No body skin SkinnedMeshRenderer found (scan chars first)", targetSlot);
        }else{
          // Detect height axis (Y vs Z) and front facing sign in bind-pose space
          float minX=1e9f,maxX=-1e9f,minY=1e9f,maxY=-1e9f,minZ=1e9f,maxZ=-1e9f;
          for(const auto& v:bestVerts){
            if(v.x<minX)minX=v.x; if(v.x>maxX)maxX=v.x;
            if(v.y<minY)minY=v.y; if(v.y>maxY)maxY=v.y;
            if(v.z<minZ)minZ=v.z; if(v.z>maxZ)maxZ=v.z;
          }
          const bool zUp=((maxZ-minZ)>(maxY-minY)*1.15f);
          const float hMin=zUp?minZ:minY;
          const float hMax=zUp?maxZ:maxY;
          const float hSpan=std::max(0.2f,hMax-hMin);
          auto getH=[&](const Vert& v){return zUp?v.z:v.y;};
          auto getD=[&](const Vert& v){return zUp?v.y:v.z;};

          // Endfield Z-up bind-pose meshes ALWAYS face -Y (frontSign = -1.f); Unity Y-up meshes face +Z (frontSign = +1.f).
          const float frontSign=zUp?-1.f:1.f;

          // Detect anatomical upSign (+1 = feet at hMin, neck at hMax; -1 = neck at hMin, feet at hMax)
          // by comparing centerline torso solidity (|x|<0.025) vs leg gap (0.035<=|x|<=0.16) in both halves.
          auto halfCenterRatio=[&](float t0,float t1){
            int cCnt=0,sCnt=0;
            const float ha=hMin+t0*hSpan, hb=hMin+t1*hSpan;
            for(const auto& v:bestVerts){
              const float hv=getH(v);
              if(hv>=ha&&hv<=hb&&(getD(v)*frontSign)>-0.03f){
                const float ax=std::fabs(v.x);
                if(ax<0.025f)++cCnt;
                else if(ax>=0.035f&&ax<=0.16f)++sCnt;
              }
            }
            return float(cCnt)/float(sCnt+1);
          };
          const float lowRatio=halfCenterRatio(0.12f,0.42f);
          const float highRatio=halfCenterRatio(0.58f,0.88f);
          // Endfield Z-up bind-pose meshes ALWAYS stand upright (feet near z>=0, head at high z);
          // only allow upSign=-1 for non-Z-up or fully inverted negative-Z meshes so knee-cut meshes (e.g. zhuangfy z=0.42..1.67) never flip upside-down!
          const float upSign=(zUp&&hMax>0.30f)?1.f:((lowRatio>highRatio*1.15f)?-1.f:1.f);
          // Ground-anchored height span: when boots/stockings cut off lower legs (e.g. zMin=0.42, zMax=1.67),
          // anchor feet at ground z=0 so waist scan stays at anatomical waist (~1.05-1.25m) instead of drifting up to chest!
          const float effMin=(upSign>0.f&&hMin>0.0f&&hMin<0.85f&&hMax>=1.10f&&hMax<=2.10f)?0.0f:hMin;
          const float effSpan=std::max(0.2f,hMax-effMin);
          auto hToT=[&](float h){return (upSign>0.f)?((h-effMin)/effSpan):((hMax-h)/hSpan);};
          auto tToH=[&](float t){return (upSign>0.f)?(effMin+t*effSpan):(hMax-t*hSpan);};

          // Find narrowest waist in anatomical height (0=ground/feet, 1=top of skin mesh)
          float hWomb=tToH(0.66f);
          if(effSpan>0.70f){
            // Restrict waist search to realistic human waist band [0.98m..1.28m] when in standard meter-scale Z-up space
            const float scanLoH=(upSign>0.f&&effMin==0.0f&&hMax>=1.30f&&hMax<=2.10f)?0.98f:tToH(0.64f);
            const float scanHiH=(upSign>0.f&&effMin==0.0f&&hMax>=1.30f&&hMax<=2.10f)?std::min(1.26f,hMax-0.20f):tToH(0.82f);
            float bestWidth=1e9f,bestWaistH=0.5f*(scanLoH+scanHiH);
            bool foundWaist=false;
            for(int bi=0;bi<25;++bi){
              const float hb=scanLoH+(scanHiH-scanLoH)*(float(bi)/24.f);
              float bxMin=1e9f,bxMax=-1e9f;
              int cnt=0;
              for(const auto& v:bestVerts){
                if(std::fabs(getH(v)-hb)<0.015f&&std::fabs(v.x)<0.20f&&(getD(v)*frontSign)>-0.02f){
                  if(v.x<bxMin)bxMin=v.x;
                  if(v.x>bxMax)bxMax=v.x;
                  ++cnt;
                }
              }
              const float w=bxMax-bxMin;
              if(cnt>=10&&bxMin<-0.04f&&bxMax>0.04f&&w>=0.12f&&w<bestWidth){
                bestWidth=w;
                bestWaistH=hb;
                foundWaist=true;
              }
            }
            if(foundWaist){
              hWomb=bestWaistH-0.095f*upSign;
            }else if(upSign>0.f&&effMin==0.0f&&hMax>=1.30f&&hMax<=2.10f){
              hWomb=1.05f;
            }
          }
          // Universal partial lower-body mesh detection (feet at z~0, cut off at waist/under-bust z in [0.98..1.28]m
          // when upper torso is a separate non-readable mesh): lower belly sits ~0.11m below the waist cut (~1.02m).
          if(zUp&&upSign>0.f&&hMin<0.25f&&hMax>=0.98f&&hMax<1.30f){
            hWomb=std::clamp(hMax-0.11f,0.96f,hMax-0.06f);
          }

          std::vector<const Vert*> bellyMid;
          for(const auto& v:bestVerts){
            if(std::fabs(v.x)<0.045f&&std::fabs(getH(v)-hWomb)<0.035f){
              if(v.u>=0.f&&v.u<=1.f&&v.v>=0.f&&v.v<=1.f)bellyMid.push_back(&v);
            }
          }
          if(bellyMid.size()<8){
            for(const auto& v:bestVerts){
              if(std::fabs(v.x)<0.085f&&std::fabs(getH(v)-hWomb)<0.065f){
                if(v.u>=0.f&&v.u<=1.f&&v.v>=0.f&&v.v<=1.f)bellyMid.push_back(&v);
              }
            }
          }
          if(bellyMid.size()<6){
            panel.globalMaterials.SetAutoAlignStatus("Belly vertices too sparse on skin submesh of "+matchedMesh, targetSlot);
          }else{
            std::sort(bellyMid.begin(),bellyMid.end(),[&](const Vert* a,const Vert* b){
              return (getD(*a)*frontSign)>(getD(*b)*frontSign);
            });
            const float frontMaxD=getD(*bellyMid[0])*frontSign;
            size_t frontKeep=0;
            while(frontKeep<bellyMid.size()&&(frontMaxD-getD(*bellyMid[frontKeep])*frontSign)<=0.025f){
              ++frontKeep;
            }
            const size_t maxKeep=std::max<size_t>(4,bellyMid.size()*40/100);
            const size_t keepN=std::clamp<size_t>(frontKeep,4,std::min(bellyMid.size(),maxKeep));
            std::vector<float> us,vs;
            us.reserve(keepN);vs.reserve(keepN);
            for(size_t i=0;i<keepN;++i){us.push_back(bellyMid[i]->u);vs.push_back(bellyMid[i]->v);}
            std::sort(us.begin(),us.end());
            std::sort(vs.begin(),vs.end());
            float uCenter=us[us.size()/2];
            const float vCenter=vs[vs.size()/2];

            double sxx=0,sxu=0,shh=0,shv=0,mx=0,mu=0,mh=0,mv=0;
            std::vector<const Vert*> patch;
            for(const auto& v:bestVerts){
              if(std::fabs(v.u-uCenter)<0.08f&&std::fabs(v.v-vCenter)<0.08f&&
                 std::fabs(v.x)<0.085f&&std::fabs(getH(v)-hWomb)<0.045f&&
                 (frontMaxD-getD(v)*frontSign)<=0.030f){
                patch.push_back(&v);
              }
            }
            if(patch.size()<16){
              patch.clear();
              for(const auto& v:bestVerts){
                if(std::fabs(v.u-uCenter)<0.10f&&std::fabs(v.v-vCenter)<0.10f&&
                   std::fabs(v.x)<0.10f&&std::fabs(getH(v)-hWomb)<0.05f){
                  patch.push_back(&v);
                }
              }
              if(patch.size()>=16){
                std::sort(patch.begin(),patch.end(),[&](const Vert* a,const Vert* b){
                  return (getD(*a)*frontSign)>(getD(*b)*frontSign);
                });
                patch.resize(std::max<size_t>(12,patch.size()*50/100));
              }
            }
            double mAx=0.0, saa=0.0, sau=0.0;
            if(patch.size()>=16){
              for(const Vert* pv:patch){
                mx+=pv->x*100.0; mAx+=std::fabs(pv->x)*100.0; mu+=pv->u;
                mh+=(getH(*pv)-hWomb)*double(upSign)*100.0; mv+=pv->v;
              }
              const double invN=1.0/double(patch.size());
              mx*=invN;mAx*=invN;mu*=invN;mh*=invN;mv*=invN;
              for(const Vert* pv:patch){
                const double dx=pv->x*100.0-mx, dax=std::fabs(pv->x)*100.0-mAx, du=pv->u-mu;
                const double dh=(getH(*pv)-hWomb)*double(upSign)*100.0-mh, dv=pv->v-mv;
                sxx+=dx*dx; sxu+=dx*du;
                saa+=dax*dax; sau+=dax*du;
                shh+=dh*dh; shv+=dh*dv;
              }
            }
            const double aU=(sxx>1.0)?(sxu/sxx):0.0;
            const double aUAbs=(saa>0.5)?(sau/saa):0.0;
            const double aV=(shh>1.0)?(shv/shh):0.0;
            const double duPerCm=std::fabs(aU);
            const double duAbsPerCm=std::fabs(aUAbs);
            const double dvPerCm=std::fabs(aV);
            const bool isMirroredUV=(dvPerCm>1e-4 && duPerCm<dvPerCm*0.25 && duAbsPerCm>dvPerCm*0.25);
            const double effDuPerCm=isMirroredUV?duAbsPerCm:duPerCm;
            if(isMirroredUV){
              // Snap uCenter directly onto the UV mirror seam (|x|=0 intercept) so symmetric tattoos fuse seamlessly into ONE!
              uCenter=std::clamp(float(mu-aUAbs*mAx),0.0f,1.0f);
            }

            float outScale=0.22f;
            float outAspect=1.0f;
            bool outFlipY=false;
            if(dvPerCm>1e-4){
              outScale=std::clamp(float(dvPerCm*14.0),0.08f,0.85f);
              outFlipY=(aV<0.0);
              if(effDuPerCm>1e-4){
                const double aspLin=dvPerCm/effDuPerCm;
                if(std::fabs(aspLin-1.0)>0.08){
                  outAspect=std::clamp(float(effDuPerCm/dvPerCm),0.45f,2.20f);
                }
              }
            }
            const float outOX=std::clamp(uCenter-0.5f,-0.50f,0.50f);
            const float outOY=std::clamp(vCenter-0.5f,-0.50f,0.50f);

            auto cfg=panel.globalMaterials.ReadConfig();
            auto& dstProf=targetChar.empty()?cfg.global:cfg.perChar[targetChar];
            const double gradRef=std::max(effDuPerCm,dvPerCm);
            const double avgGrad=(effDuPerCm>1e-4&&dvPerCm>1e-4)?(0.5*(effDuPerCm+dvPerCm)):gradRef;
            const char* slotTag="Tattoo";
            float appliedScale=outScale;
            if(targetSlot==1||targetSlot==2){
              // BodyMilk & BodyGraffiti are full-body 1024x1024 UV overlays (standard belly anchor at U=0.160, V_top=0.330, ~0.0075 UV/cm).
              // For mirrored/non-standard UV mods (e.g. sweetpie), use denser seamless tiling (0.60) so both breasts & limbs are evenly covered!
              constexpr float kSrcBellyU=0.160f;
              constexpr float kSrcBellyV=0.330f;
              constexpr double kSrcUvPerCm=0.0075;
              slotTag=(targetSlot==1)?"Milk":"Graffiti";
              const bool isNonStandardUV=isMirroredUV||(std::fabs(uCenter-kSrcBellyU)>0.20f);
              appliedScale=isNonStandardUV?0.60f:((avgGrad>1e-4)?std::clamp(float(avgGrad/kSrcUvPerCm),0.95f,1.45f):1.0f);
              const float fullOX=std::clamp(uCenter-0.5f-(kSrcBellyU-0.5f)*appliedScale,-0.50f,0.50f);
              const float fullOY=std::clamp(
                  outFlipY?(vCenter-0.5f-(kSrcBellyV-0.5f)*appliedScale)
                          :(vCenter-0.5f+(kSrcBellyV-0.5f)*appliedScale),
                  -0.50f,0.50f);
              auto& dstLayer=(targetSlot==1)?dstProf.quick.bodyMilk:dstProf.quick.bodyGraffiti;
              dstLayer.offsetX=fullOX;
              dstLayer.offsetY=fullOY;
              dstLayer.scale=appliedScale;
              dstLayer.flipY=outFlipY;
              dstLayer.rotate=0.f;
              dstLayer.tile=true;
              dstLayer.autoAligned=true;
            }else if(targetSlot==3){
              slotTag="Custom";
              appliedScale=(gradRef>1e-4)?std::clamp(float(gradRef*18.0),0.10f,1.00f):0.25f;
              dstProf.quick.bodyCustom.offsetX=outOX;
              dstProf.quick.bodyCustom.offsetY=outOY;
              dstProf.quick.bodyCustom.scale=appliedScale;
              dstProf.quick.bodyCustom.flipY=outFlipY;
              dstProf.quick.bodyCustom.rotate=0.f;
              dstProf.quick.bodyCustom.tile=false;
              dstProf.quick.bodyCustom.autoAligned=true;
            }else{
              dstProf.quick.glowOffsetX=outOX;
              dstProf.quick.glowOffsetY=outOY;
              dstProf.quick.glowScale=outScale;
              dstProf.quick.glowAspect=outAspect;
              dstProf.quick.glowFlipY=outFlipY;
              dstProf.quick.glowAutoAligned=true;
              dstProf.quick.SaveCurrentGlowToSlot();
            }
            panel.globalMaterials.WriteConfig(std::move(cfg));
            panel.globalMaterials.SaveNow();
            panel.globalMaterials.revision.fetch_add(1,std::memory_order_release);

            char msg[256];
            std::snprintf(msg,sizeof(msg),"OK[%s/%s] %s/%s sm=%d UV=(%.3f,%.3f) S=%.3f Asp=%.2f",
                          slotTag,readMode.c_str(),matchedChar.c_str(),matchedMesh.c_str(),matchedSubmesh,uCenter,vCenter,appliedScale,outAspect);
            panel.globalMaterials.SetAutoAlignStatus(msg, targetSlot);
            Log("[GLOW-AUTO-ALIGN] %s mat=%s meshes=%d hWomb=%.3f bbox=[x:%.2f..%.2f y:%.2f..%.2f z:%.2f..%.2f] zUp=%d up=%.0f(%.2f/%.2f) fSign=%.0f du/cm=%.4f dv/cm=%.4f skinVerts=%zu",
                msg,matchedMat.c_str(),mergedMeshes,hWomb,minX,maxX,minY,maxY,minZ,maxZ,int(zUp),upSign,lowRatio,highRatio,frontSign,duPerCm,dvPerCm,bestVerts.size());
          }
        }
      }
    }catch(const std::exception& e){
      panel.globalMaterials.SetAutoAlignStatus(std::string("Auto-align error: ")+e.what(), targetSlot);
      Log("[GLOW-AUTO-ALIGN-GAP] reason=%s",e.what());
    }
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
  auto tickGlowAnim=[&]() noexcept {
    if(!api.propertyId||tracked.empty())return;
    try{
      const auto gcfg=panel.globalMaterials.ReadConfig();
      if(!gcfg.masterEnabled)return;
      bool anyAnim=gcfg.global.quick.glowEnabled&&gcfg.global.quick.glowEmit&&gcfg.global.quick.glowAnimMode!=2;
      if(!anyAnim){
        for(const auto& [cid,pr]:gcfg.perChar){
          if(pr.quick.glowEnabled&&pr.quick.glowEmit&&pr.quick.glowAnimMode!=2){anyAnim=true;break;}
        }
      }
      if(!anyAnim)return;
      static int emColId=0,emBriId=0;
      if(emColId==0){
        auto k1=Ref::Make(il2cpp_string_new("_EmissionColor"),false);void* a1[]={k1.Get()};
        emColId=Scalar<int>(api.propertyId,nullptr,a1);
        auto k2=Ref::Make(il2cpp_string_new("_EmissionBrightness"),false);void* a2[]={k2.Get()};
        emBriId=Scalar<int>(api.propertyId,nullptr,a2);
      }
      const double tSec=double(now)*0.001;
      for(auto& [matPtr,entry]:tracked){
        if(entry.shaderName!="HGRP/CharacterNPR_Skin")continue;
        if(!entry.saved.count(emColId)||!entry.saved.count(emBriId))continue;
        void* mat=entry.material.Get();
        if(mat!=matPtr||!RuntimeShapes::Alive(mat))continue;
        const EiemGlobalMaterials::QuickStudio* qPtr=nullptr;
        if(!entry.character.empty()){
          auto cit=gcfg.perChar.find(entry.character);
          if(cit!=gcfg.perChar.end()&&cit->second.quick.glowEnabled&&cit->second.quick.glowEmit)qPtr=&cit->second.quick;
        }
        if(!qPtr&&gcfg.global.quick.glowEnabled&&gcfg.global.quick.glowEmit)qPtr=&gcfg.global.quick;
        if(!qPtr||qPtr->glowAnimMode==2)continue;
        const float spd=std::clamp(qPtr->glowSpeed,0.05f,4.0f);
        const float phase=float(0.5-0.5*std::cos(6.283185307179586*tSec*double(spd)));
        float sx=phase*phase*(3.f-2.f*phase);
        sx=sx*sx;
        const float minR=std::clamp(qPtr->glowMinRatio,0.10f,1.0f);
        const float curBright=std::clamp(qPtr->glowBrightness,0.2f,12.0f)*(minR+(1.f-minR)*sx);
        std::array<float,4> curCol{1.f,1.f,1.f,1.f};
        if(qPtr->glowAnimMode==1){
          const float h=float(std::fmod(tSec*double(spd)*0.28,1.0));
          const float f=h*6.f;
          const int sec=int(std::floor(f))%6;
          const float frac=f-std::floor(f);
          const float sat=0.80f;
          const float p0=1.f-sat,q0=1.f-frac*sat,t0=1.f-(1.f-frac)*sat;
          switch(sec){
            case 0:curCol={1.f,t0,p0,1.f};break;
            case 1:curCol={q0,1.f,p0,1.f};break;
            case 2:curCol={p0,1.f,t0,1.f};break;
            case 3:curCol={p0,q0,1.f,1.f};break;
            case 4:curCol={t0,p0,1.f,1.f};break;
            default:curCol={1.f,p0,q0,1.f};break;
          }
        }else if(qPtr->glowUseTint){
          curCol={qPtr->glowColor[0],qPtr->glowColor[1],qPtr->glowColor[2],1.f};
        }
        WriteMaterialValue(mat,emColId,Rule::Color,curCol);
        WriteMaterialValue(mat,emBriId,Rule::Float,{curBright,0.f,0.f,0.f});
      }
    }catch(...){}
  };
  const bool dirtyReady=dirty&&now>=nextDirtyScan;
  if(ruleRevision==materialOverrideRevision&&!ownersChanged&&!controlsChanged&&!dirtyReady){
    tickGlowAnim();
    return;
  }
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

    const bool rescanRoots=(ownersChanged||controlsChanged||dirtyReady);
    for(const auto& [rootPtr,owner]:owners){
      auto found=roots.find(rootPtr);
      if(found==roots.end()||found->second.object.Get()!=rootPtr||rescanRoots){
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

    // Resolve property IDs once per frame (negative synthetic IDs for Rule::Keyword)
    std::vector<int> rulePropIds(appliedRules.size(),0);
    int baseMapPropId=0;
    {
      auto bmKey=Ref::Make(il2cpp_string_new("_BaseMap"),false);
      void* ba[]={bmKey.Get()};
      baseMapPropId=Scalar<int>(api.propertyId,nullptr,ba);
    }
    for(size_t ri=0;ri<appliedRules.size();++ri){
      if(appliedRules[ri].kind==Rule::Keyword){
        rulePropIds[ri]=-1-int(std::hash<std::string>{}(appliedRules[ri].property)&0x3FFFFFFF);
      }else{
        auto key=Ref::Make(il2cpp_string_new(appliedRules[ri].property.c_str()),false);
        void* a[]={key.Get()};
        rulePropIds[ri]=Scalar<int>(api.propertyId,nullptr,a);
      }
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
        else if(rule.excludeFace||(rule.kind==Rule::Texture&&rule.texturePath.rfind("procedural:body_basemap",0)==0)){
          std::string mn;
          try{mn=EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name,matPtr)));}catch(...){}
          bool isFace=(mn.find("face")!=std::string::npos);
          if(!isFace&&api.getMaterialTexture&&baseMapPropId!=0){
            try{
              int bid=baseMapPropId;void* ba[]={&bid};
              void* bt=RuntimeMaterials::UnwrapOriginalBaseMap(Call(api.getMaterialTexture,matPtr,ba));
              if(RuntimeShapes::Alive(bt)){
                auto tn=EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name,bt)));
                if(tn.find("face")!=std::string::npos)isFace=true;
              }
            }catch(...){}
          }
          if(isFace)continue;
        }
        int id=rulePropIds[ri];
        if(rule.kind==Rule::Keyword){
          if(rule.property.empty()||!api.keywordOn||!api.keywordOff)continue;
        }else{
          auto key=Ref::Make(il2cpp_string_new(rule.property.c_str()),false);
          void* a[]={key.Get()};
          if(!Scalar<unsigned char>(api.has,matPtr,a))continue;
          if(rule.kind!=Rule::Texture){
            const auto has=rule.kind==Rule::Float?api.hasFloat:rule.kind==Rule::Color?api.hasColor:api.hasVector;
            void* ta[]={&id};
            if(has&&!Scalar<unsigned char>(has,matPtr,ta)){
              if(!(rule.kind==Rule::Color&&api.hasVector&&Scalar<unsigned char>(api.hasVector,matPtr,ta)))continue;
            }
          }else if(!api.texture){
            continue;
          }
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

      auto& entry=tracked.try_emplace(matPtr,TrackedMaterial{Ref::Make(matPtr,true),visit.shaderName,visit.character,{}}).first->second;
      if(entry.material.Get()!=matPtr){
        entry.material=Ref::Make(matPtr,true);
        entry.shaderName=visit.shaderName;
        entry.character=visit.character;
        entry.saved.clear();
      }else if(!visit.character.empty()&&entry.character.empty()){
        entry.character=visit.character;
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
          const bool allowCanon=(!baseMatName.empty()&&firstRule.kind!=Rule::Texture&&firstRule.kind!=Rule::Keyword);
          auto canonIt=allowCanon?canonicalOriginals.find(canonKey):canonicalOriginals.end();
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
            }else if(firstRule.kind==Rule::Keyword){
              sp.keywordName=firstRule.property;
              if(api.keywordEnabled){
                auto kw=Ref::Make(il2cpp_string_new(firstRule.property.c_str()),false);
                void* ka[]={kw.Get()};
                sp.origKeywordEnabled=Scalar<unsigned char>(api.keywordEnabled,matPtr,ka)!=0;
              }
            }else{
              bool hb=false;
              sp.origValues=ReadMaterialBase(matPtr,propId,firstRule.kind,hb);
            }
            if(allowCanon&&canonicalOriginals.size()<4096){
              canonicalOriginals.emplace(canonKey,sp);
            }
          }
          spIt=entry.saved.emplace(propId,std::move(sp)).first;
        }
        auto& sp=spIt->second;
        sp.activeThisPass=true;
        ++appliedProps;

        if(firstRule.kind==Rule::Keyword){
          const auto& kwRule=appliedRules[ruleIndices.back()];
          const bool enable=(kwRule.values[0]>0.5f);
          auto kw=Ref::Make(il2cpp_string_new(kwRule.property.c_str()),false);
          void* ka[]={kw.Get()};
          Call(enable?api.keywordOn:api.keywordOff,matPtr,ka);
          continue;
        }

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
                if(texRule.texturePath.rfind("procedural:body_basemap",0)==0){
                  static std::unordered_map<void*,std::string> lastBodyLog;
                  if(lastBodyLog[matPtr]!=texRule.texturePath){
                    lastBodyLog[matPtr]=texRule.texturePath;
                    std::string origN;
                    if(RuntimeShapes::Alive(sp.origTexture.Get())){try{origN=String(Call(RuntimeShapes::api.name,sp.origTexture.Get()));}catch(...){}}
                    Log("[TATTOO-APPLY-BODY] ch=%s mat=%s ptr=%p orig=%s(%p) out=%p",
                        visit.character.c_str(),baseMatName.c_str(),matPtr,origN.c_str(),sp.origTexture.Get(),compTex);
                  }
                }
              }
            }else if(const auto* lease=RuntimeMaterials::RequestDissolveTexture(texRule.texturePath)){
              if(lease->source.Get()&&RuntimeShapes::Alive(lease->source.Get())){
                int pid=propId;
                void* ta[]={&pid,lease->source.Get()};
                Call(api.texture,matPtr,ta);
                if(texRule.texturePath.rfind("procedural:glow_tattoo",0)==0){
                  static std::unordered_map<void*,std::string> lastGlowLog;
                  if(lastGlowLog[matPtr]!=texRule.texturePath){
                    lastGlowLog[matPtr]=texRule.texturePath;
                    int emKw=-1;
                    if(api.keywordEnabled){
                      try{auto kw=Ref::Make(il2cpp_string_new("_EMISSION"),false);void* ka[]={kw.Get()};emKw=Scalar<unsigned char>(api.keywordEnabled,matPtr,ka)?1:0;}catch(...){}
                    }
                    Log("[TATTOO-APPLY-GLOW] ch=%s mat=%s ptr=%p tex=%p emKw=%d",
                        visit.character.c_str(),baseMatName.c_str(),matPtr,lease->source.Get(),emKw);
                  }
                }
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
    tickGlowAnim();
  }catch(const std::exception& error){
    RestoreAll();
    Log("[MATERIAL-OVERRIDE-GAP] frame=%s",error.what());
  }
}
}
