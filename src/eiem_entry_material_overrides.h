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
  static ULONGLONG lastSceneScanTick = 0;
  const ULONGLONG nowScanTick = GetTickCount64();
  if (!force && (frame == lastSceneScanFrame || (lastSceneScanTick && nowScanTick - lastSceneScanTick < 2000))) return;
  lastSceneScanFrame = frame;
  lastSceneScanTick = nowScanTick;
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
      if (force || addedOrUpdated > 0 || settings.DetailedDiagnostics()) {
        Log("[CHAR-SCAN] animators=%zu sceneOwners=%zu updated=%zu chars=[%s]",
            animators.size(), sceneOwners.size(), addedOrUpdated, joined.c_str());
      }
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
  std::string character;
  bool isCharacter=false;
  bool isUiModel=false;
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

inline bool IsSyntheticGlowTexture(void* tex) noexcept {
  if(!tex||!RuntimeShapes::Alive(tex)||!RuntimeShapes::api.name)return false;
  try{
    const std::string nm=String(Call(RuntimeShapes::api.name,tex));
    return nm=="EFF_GlowTattoo"||nm=="EFF_GlowTest";
  }catch(...){return false;}
}

inline void ForceClearGlowEmission(void* material,int emMapPropId) noexcept {
  if(!material||!RuntimeShapes::Alive(material))return;
  try{
    if(api.texture&&emMapPropId!=0){
      int pid=emMapPropId;
      void* nullTex=nullptr;
      void* sa[]={&pid,nullTex};
      Call(api.texture,material,sa);
    }
    if(api.propertyId){
      static int useEmId=0,emBriId=0,emColId=0;
      if(useEmId==0){
        auto k0=Ref::Make(il2cpp_string_new("_UseEmission"),false);void* a0[]={k0.Get()};useEmId=Scalar<int>(api.propertyId,nullptr,a0);
        auto k1=Ref::Make(il2cpp_string_new("_EmissionBrightness"),false);void* a1[]={k1.Get()};emBriId=Scalar<int>(api.propertyId,nullptr,a1);
        auto k2=Ref::Make(il2cpp_string_new("_EmissionColor"),false);void* a2[]={k2.Get()};emColId=Scalar<int>(api.propertyId,nullptr,a2);
      }
      if(useEmId!=0)WriteMaterialValue(material,useEmId,Rule::Float,{0.f,0.f,0.f,0.f});
      if(emBriId!=0)WriteMaterialValue(material,emBriId,Rule::Float,{0.f,0.f,0.f,0.f});
      if(emColId!=0)WriteMaterialValue(material,emColId,Rule::Color,{0.f,0.f,0.f,0.f});
    }
    if(api.keywordOff){
      static constexpr const char* kGlowKws[]={"_EMISSION","_USE_EMISSION","_EMISSION_ON","_USEEMISSION_ON"};
      for(const char* kn:kGlowKws){
        auto kw=Ref::Make(il2cpp_string_new(kn),false);
        void* ka[]={kw.Get()};
        Call(api.keywordOff,material,ka);
      }
    }
  }catch(...){}
}

inline void* SafeGetMaterialTexture(void* mat,int propId) {
  if(!mat||!RuntimeShapes::Alive(mat)||propId==0||!api.getMaterialTexture)return nullptr;
  struct HasTexApi { bool tried=false; void* hasTexture=nullptr; void* hasPropInt=nullptr; };
  static HasTexApi ht;
  if(!ht.tried){
    ht.tried=true;
    size_t ac=0;
    if(auto asms=il2cpp_domain_get_assemblies(il2cpp_domain_get(),&ac)){
      if(auto mc=FindClass("UnityEngine","Material",asms,ac)){
        ht.hasTexture=Exact(mc,"HasTexture",{"System.Int32"},"System.Boolean",false);
        ht.hasPropInt=Exact(mc,"HasProperty",{"System.Int32"},"System.Boolean",false);
      }
    }
  }
  int id=propId;
  void* a[]={&id};
  try{
    if(ht.hasTexture){
      if(!Scalar<unsigned char>(ht.hasTexture,mat,a))return nullptr;
    }else if(ht.hasPropInt){
      if(!Scalar<unsigned char>(ht.hasPropInt,mat,a))return nullptr;
    }
    return Call(api.getMaterialTexture,mat,a);
  }catch(...){return nullptr;}
}
inline bool MaterialHasPropertyId(void* mat,int propId,const std::string& propName) {
  if(!mat||!RuntimeShapes::Alive(mat))return false;
  struct HasPropIntApi { bool tried=false; void* hasPropInt=nullptr; };
  static HasPropIntApi hp;
  if(!hp.tried){
    hp.tried=true;
    size_t ac=0;
    if(auto asms=il2cpp_domain_get_assemblies(il2cpp_domain_get(),&ac)){
      if(auto mc=FindClass("UnityEngine","Material",asms,ac)){
        hp.hasPropInt=Exact(mc,"HasProperty",{"System.Int32"},"System.Boolean",false);
      }
    }
  }
  if(hp.hasPropInt&&propId!=0){
    int id=propId;
    void* a[]={&id};
    return Scalar<unsigned char>(hp.hasPropInt,mat,a)!=0;
  }
  if(api.has){
    auto key=Ref::Make(il2cpp_string_new(propName.c_str()),false);
    void* a[]={key.Get()};
    return Scalar<unsigned char>(api.has,mat,a)!=0;
  }
  return false;
}
void RestoreProp(void* material,int id,const SavedProp& sp){
  try{
    if(sp.kind==Rule::Texture){
      if(api.texture){
        void* tex=RuntimeMaterials::UnwrapOriginalBaseMap(sp.origTexture.Get());
        if(tex&&!RuntimeShapes::Alive(tex))tex=nullptr;
        if(IsSyntheticGlowTexture(tex))tex=nullptr;
        void* curTex=nullptr;
        if(api.getMaterialTexture){
          int gid=id;
          void* ga[]={&gid};
          curTex=SafeGetMaterialTexture(material,gid);
          if(!tex&&curTex&&RuntimeMaterials::IsCompositedBaseMap(curTex)){
            void* unwrapped=RuntimeMaterials::UnwrapOriginalBaseMap(curTex);
            if(unwrapped&&RuntimeShapes::Alive(unwrapped))tex=unwrapped;
          }
        }
        if(!tex&&IsSyntheticGlowTexture(curTex)){
          ForceClearGlowEmission(material,id);
          return;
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
  // Also sweep any Unity-cloned materials in cached roots that may still hold a composited _BaseMap or EFF_GlowTattoo _EmissionMap
  if(api.getMaterialTexture&&api.texture&&api.propertyId){
    try{
      auto bmKey=Ref::Make(il2cpp_string_new("_BaseMap"),false);
      void* ka[]={bmKey.Get()};
      int bmId=Scalar<int>(api.propertyId,nullptr,ka);
      auto emKey=Ref::Make(il2cpp_string_new("_EmissionMap"),false);
      void* eka[]={emKey.Get()};
      int emId=Scalar<int>(api.propertyId,nullptr,eka);
      const bool hasComp=!RuntimeMaterials::compositeToTrueOrig.empty();
      for(auto& [rootPtr,root]:roots){
        for(const auto& comp:root.renderers){
          void* rObj=comp.Get();
          if(!RuntimeShapes::Alive(rObj))continue;
          auto matsArr=Ref::Make(Call(api.materials,rObj),false);
          if(!matsArr.Get())continue;
          for(auto mat:FullResourceReload::ReferenceArray(matsArr.Get())){
            if(!RuntimeShapes::Alive(mat))continue;
            if(hasComp&&bmId!=0){
              void* ga[]={&bmId};
              void* curTex=SafeGetMaterialTexture(mat,bmId);
              if(RuntimeMaterials::IsCompositedBaseMap(curTex)){
                void* trueOrig=RuntimeMaterials::UnwrapOriginalBaseMap(curTex);
                if(trueOrig&&RuntimeShapes::Alive(trueOrig)){
                  void* sa[]={&bmId,trueOrig};
                  Call(api.texture,mat,sa);
                }
              }
            }
            if(emId!=0){
              void* ega[]={&emId};
              void* curEm=SafeGetMaterialTexture(mat,emId);
              if(IsSyntheticGlowTexture(curEm)){
                ForceClearGlowEmission(mat,emId);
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

void ScanLiveShaders(bool manual = true) noexcept {
  namespace R=FullResourceReload;
  if(!RuntimeMaterials::enabled||!R::api.shader)return;
  try{
    auto catalog=std::make_shared<EiemGlobalMaterials::ShaderCatalog>();
    catalog->generation=++catalogGeneration;
    const bool managedRefl=(api.shaderPropCount&&api.shaderPropName&&api.shaderPropType);
    const bool icallRefl=(api.shaderPropCountIcall&&api.shaderPropNameIcall&&api.shaderPropTypeIcall);
    const bool matNamesRefl=(api.materialPropNamesIcall!=nullptr);
    catalog->reflectionAvailable=(managedRefl||icallRefl||matNamesRefl);
    RuntimeCharacterScanner::ScanSceneAnimators(manual);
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
    if(manual && !cfgPath.empty()){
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
    if(manual || settings.DetailedDiagnostics()){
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
    }
    RuntimeControls::panel.globalMaterials.PublishCatalog(std::move(catalog));
  }catch(const std::exception& error){
    Log("[GLOBAL-MATERIAL-SCAN-GAP] reason=%s",error.what());
  }
}

struct GraffitiVert { float x,y,z,u,v; };
struct GraffitiTri { GraffitiVert v[3]; };

#pragma optimize("g", off)
__declspec(noinline) bool Bake3DBodyGraffitiPng(
    int bakeKind /*0=graffiti,1=milk,2=custom*/,
    int milkDensity /*0=light,1=medium,2=heavy*/,
    const std::string& customSrcUtf8,
    const std::vector<GraffitiVert>& bestVerts,
    const std::vector<GraffitiTri>& bestTris,
    const std::filesystem::path& pluginDir,
    const std::string& safeCharIn,
    const std::string& matchedChar,
    const std::string& matchedMesh,
    bool zUp, float upSign, float frontSign, float hWomb, float effSpan,
    bool isMirroredUV, double aU,
    std::string& outPathUtf8, size_t& outBakedPx) noexcept {
  outPathUtf8.clear();
  outBakedPx=0;
  try{
    auto getH=[&](const GraffitiVert& v){return zUp?v.z:v.y;};
    auto getD=[&](const GraffitiVert& v){return zUp?v.y:v.z;};

    const bool isMilk=(bakeKind==1);
    const bool isCustom=(bakeKind==2);
    auto loadGraffitiSrc=[&](int& outW,int& outH,std::vector<unsigned char>& outRgba)->bool{
      outW=0;outH=0;outRgba.clear();
      std::vector<unsigned char> pngBytes;
      std::error_code ec;
      if(isCustom){
        if(customSrcUtf8.empty())return false;
        int wl=MultiByteToWideChar(CP_UTF8,0,customSrcUtf8.c_str(),int(customSrcUtf8.size()),nullptr,0);
        std::wstring wp(size_t(std::max(0,wl)),L'\0');
        if(wl>0)MultiByteToWideChar(CP_UTF8,0,customSrcUtf8.c_str(),int(customSrcUtf8.size()),wp.data(),wl);
        std::filesystem::path cp(wp);
        if(!cp.empty()&&std::filesystem::is_regular_file(cp,ec)){
          const auto fsz=std::filesystem::file_size(cp,ec);
          if(!ec&&fsz>0&&fsz<=32*1024*1024){
            std::ifstream in(cp,std::ios::binary);
            pngBytes.resize(static_cast<size_t>(fsz));
            if(!in.read(reinterpret_cast<char*>(pngBytes.data()),std::streamsize(fsz)))pngBytes.clear();
          }
        }
        if(pngBytes.size()<4||(pngBytes[0]=='D'&&pngBytes[1]=='D'&&pngBytes[2]=='S'&&pngBytes[3]==' '))return false;
      }else{
        const wchar_t* srcName=L"body_graffiti_simple_4k.png";
        const wchar_t* legacyName=nullptr;
        if(isMilk){
          if(milkDensity==1)srcName=L"body_milk_medium_4k.png";
          else if(milkDensity==2)srcName=L"body_milk_heavy_4k.png";
          else { srcName=L"body_milk_light_4k.png"; legacyName=L"body_milk_1024.png"; }
        }else{
          if(milkDensity==1)srcName=L"body_graffiti_preset_4k.png";
          else if(milkDensity==2)srcName=L"body_graffiti_qos_4k.png";
          else { srcName=L"body_graffiti_simple_4k.png"; legacyName=L"body_graffiti_1024.png"; }
        }
        std::vector<std::filesystem::path> cands={
          pluginDir/L"body_overlays"/srcName,
          std::filesystem::path(L"C:\\Users\\asus\\Desktop\\EFF-EX\\assets\\body_overlays")/srcName
        };
        if(legacyName){
          cands.push_back(pluginDir/L"body_overlays"/legacyName);
          cands.push_back(std::filesystem::path(L"C:\\Users\\asus\\Desktop\\EFF-EX\\assets\\body_overlays")/legacyName);
        }
        for(const auto& p:cands){
          if(!p.empty()&&std::filesystem::is_regular_file(p,ec)){
            const auto fsz=std::filesystem::file_size(p,ec);
            if(!ec&&fsz>0&&fsz<=32*1024*1024){
              std::ifstream in(p,std::ios::binary);
              pngBytes.resize(static_cast<size_t>(fsz));
              if(in.read(reinterpret_cast<char*>(pngBytes.data()),std::streamsize(fsz)))break;
              pngBytes.clear();
            }
          }
        }
        if(pngBytes.empty())pngBytes=isMilk?EiemFaceOverlayAssets::DecodeBodyMilkPng():EiemFaceOverlayAssets::DecodeBodyGraffitiPng();
      }
      if(pngBytes.empty())return false;
      struct ComGuard{HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);~ComGuard(){if(SUCCEEDED(hr))CoUninitialize();}} com;
      Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
      if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))))return false;
      Microsoft::WRL::ComPtr<IWICStream> stream;
      Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
      Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
      Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
      UINT iw=0,ih=0;
      if(SUCCEEDED(factory->CreateStream(&stream))&&
         SUCCEEDED(stream->InitializeFromMemory(pngBytes.data(),DWORD(pngBytes.size())))&&
         SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder))&&
         SUCCEEDED(decoder->GetFrame(0,&frame))&&
         SUCCEEDED(frame->GetSize(&iw,&ih))&&iw>0&&ih>0&&iw<=4096&&ih<=4096&&
         SUCCEEDED(factory->CreateFormatConverter(&conv))&&
         SUCCEEDED(conv->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))){
        outW=int(iw);outH=int(ih);
        outRgba.resize(size_t(outW)*size_t(outH)*4);
        if(SUCCEEDED(conv->CopyPixels(nullptr,UINT(outW*4),UINT(outRgba.size()),outRgba.data())))return true;
        outRgba.clear();
      }
      return false;
    };

    int srcW=0,srcH=0;
    std::vector<unsigned char> srcRgba;
    if(!loadGraffitiSrc(srcW,srcH,srcRgba))return false;

    // Detect whether the source texture is full-canvas seamless (e.g. medium/heavy milk or custom 2D sheet)
    // vs zoned 4-part template (front/back/arm1/arm2 where bottom-right quadrant is empty).
    bool isFullCanvas=false;
    {
      size_t brCnt=0, brTotal=0;
      const int y0=int(srcH*0.50f), y1=int(srcH*0.92f);
      const int x0=int(srcW*0.64f), x1=int(srcW*0.96f);
      for(int y=y0;y<y1;y+=4){
        for(int x=x0;x<x1;x+=4){
          ++brTotal;
          if(srcRgba[(size_t(y)*size_t(srcW)+size_t(x))*4+3]>15)++brCnt;
        }
      }
      if(brTotal>0&&double(brCnt)/double(brTotal)>0.015)isFullCanvas=true;
    }

    const float S=std::clamp(effSpan/1.55f,0.70f,1.35f);
    const float xRightSign=zUp?(frontSign*upSign):-(frontSign*upSign);

    // Measure actual mesh vertical extent relative to hWomb so full body (neck/shoulders down to ankles/feet) is covered
    float dyMeshMin=1e9f, dyMeshMax=-1e9f;
    for(const auto& v:bestVerts){
      const float dy=(getH(v)-hWomb)*upSign;
      if(dy<dyMeshMin)dyMeshMin=dy;
      if(dy>dyMeshMax)dyMeshMax=dy;
    }
    if(dyMeshMin>dyMeshMax){dyMeshMin=-1.00f*S;dyMeshMax=+0.46f*S;}
    const float dyTop=std::clamp(std::max(0.46f*S,dyMeshMax+0.01f),0.42f*S,0.62f*S);
    const float dyBot=std::clamp(std::min(-0.98f*S,dyMeshMin-0.01f),-1.14f*S,-0.90f*S);
    const float dyCrotch=-0.26f*S;
    const float armStart=0.190f*S;

    // 1. Per-height-slice geometric midpoint (p05+p95)/2, torso half-width/half-depth, and per-leg X/D bounds
    // Using (p05+p95)/2 prevents high-poly breast submeshes from pulling dMid forward,
    // and normalized elliptical (lx/hw, dd/hd) eliminates side-hip barcode streaking!
    constexpr int kSlices=48;
    const float dyLo=dyBot-0.04f*S, dyHi=dyTop+0.04f*S;
    std::vector<float> sliceDs[kSlices];
    std::vector<float> sliceAbsX[kSlices];
    std::vector<float> sliceLegL[kSlices], sliceLegLD[kSlices];
    std::vector<float> sliceLegR[kSlices], sliceLegRD[kSlices];
    for(const auto& v:bestVerts){
      const float lx=v.x*xRightSign;
      const float dy=(getH(v)-hWomb)*upSign;
      const float vd=getD(v)*frontSign;
      if(std::fabs(lx)<=armStart+0.025f*S&&dy>=dyLo&&dy<=dyHi){
        const int bi=std::clamp(int((dy-dyLo)/(dyHi-dyLo)*float(kSlices)),0,kSlices-1);
        sliceDs[bi].push_back(vd);
        sliceAbsX[bi].push_back(std::fabs(lx));
        if(dy<dyCrotch+0.02f*S){
          if(lx<-0.010f*S){sliceLegL[bi].push_back(lx);sliceLegLD[bi].push_back(vd);}
          else if(lx>0.010f*S){sliceLegR[bi].push_back(lx);sliceLegRD[bi].push_back(vd);}
        }
      }
    }
    float dMidSlice[kSlices]{};
    float torsoHalfW[kSlices]{};
    float torsoHalfD[kSlices]{};
    float legLMin[kSlices]{}, legLMax[kSlices]{}, legLMidD[kSlices]{}, legLHalfD[kSlices]{};
    float legRMin[kSlices]{}, legRMax[kSlices]{}, legRMidD[kSlices]{}, legRHalfD[kSlices]{};
    bool sliceValid[kSlices]{};
    bool legLValid[kSlices]{};
    bool legRValid[kSlices]{};
    float globalDMid=0.0f;
    {
      std::vector<float> allMids;
      for(int i=0;i<kSlices;++i){
        if(sliceDs[i].size()>=6){
          auto& ds=sliceDs[i];
          std::sort(ds.begin(),ds.end());
          const size_t n=ds.size();
          const float dLo=ds[n*5/100];
          const float dHi=ds[std::min(n-1,n*95/100)];
          dMidSlice[i]=0.5f*(dLo+dHi);
          torsoHalfD[i]=std::clamp(0.5f*(dHi-dLo),0.032f*S,0.22f*S);
          auto& ax=sliceAbsX[i];
          std::sort(ax.begin(),ax.end());
          torsoHalfW[i]=std::clamp(ax[std::min(ax.size()-1,ax.size()*96/100)],0.032f*S,armStart);
          sliceValid[i]=true;
          allMids.push_back(dMidSlice[i]);
        }
        if(sliceLegL[i].size()>=4){
          auto& ll=sliceLegL[i];
          std::sort(ll.begin(),ll.end());
          legLMin[i]=ll[ll.size()*3/100];
          legLMax[i]=ll[std::min(ll.size()-1,ll.size()*97/100)];
          if(legLMax[i]-legLMin[i]<0.04f*S){
            const float c=0.5f*(legLMin[i]+legLMax[i]);
            legLMin[i]=c-0.025f*S; legLMax[i]=c+0.025f*S;
          }
          auto& ld=sliceLegLD[i];
          std::sort(ld.begin(),ld.end());
          const float ldLo=ld[ld.size()*5/100], ldHi=ld[std::min(ld.size()-1,ld.size()*95/100)];
          legLMidD[i]=0.5f*(ldLo+ldHi);
          legLHalfD[i]=std::clamp(0.5f*(ldHi-ldLo),0.030f*S,0.16f*S);
          legLValid[i]=true;
        }
        if(sliceLegR[i].size()>=4){
          auto& lr=sliceLegR[i];
          std::sort(lr.begin(),lr.end());
          legRMin[i]=lr[lr.size()*3/100];
          legRMax[i]=lr[std::min(lr.size()-1,lr.size()*97/100)];
          if(legRMax[i]-legRMin[i]<0.04f*S){
            const float c=0.5f*(legRMin[i]+legRMax[i]);
            legRMin[i]=c-0.025f*S; legRMax[i]=c+0.025f*S;
          }
          auto& rd=sliceLegRD[i];
          std::sort(rd.begin(),rd.end());
          const float rdLo=rd[rd.size()*5/100], rdHi=rd[std::min(rd.size()-1,rd.size()*95/100)];
          legRMidD[i]=0.5f*(rdLo+rdHi);
          legRHalfD[i]=std::clamp(0.5f*(rdHi-rdLo),0.030f*S,0.16f*S);
          legRValid[i]=true;
        }
      }
      if(!allMids.empty()){
        std::nth_element(allMids.begin(),allMids.begin()+allMids.size()/2,allMids.end());
        globalDMid=allMids[allMids.size()/2];
      }
      for(int i=0;i<kSlices;++i){
        if(!sliceValid[i]){
          float bestD=globalDMid, bestW=0.14f*S, bestHD=0.09f*S; int bestDist=999;
          for(int j=0;j<kSlices;++j){
            if(sliceValid[j]&&std::abs(j-i)<bestDist){bestDist=std::abs(j-i);bestD=dMidSlice[j];bestW=torsoHalfW[j];bestHD=torsoHalfD[j];}
          }
          dMidSlice[i]=bestD; torsoHalfW[i]=bestW; torsoHalfD[i]=bestHD;
        }
        if(!legLValid[i]){
          float bMin=-0.16f*S, bMax=-0.02f*S, bMD=dMidSlice[i], bHD=0.06f*S; int bestDist=999;
          for(int j=0;j<kSlices;++j){
            if(legLValid[j]&&std::abs(j-i)<bestDist){bestDist=std::abs(j-i);bMin=legLMin[j];bMax=legLMax[j];bMD=legLMidD[j];bHD=legLHalfD[j];}
          }
          legLMin[i]=bMin; legLMax[i]=bMax; legLMidD[i]=bMD; legLHalfD[i]=bHD;
        }
        if(!legRValid[i]){
          float bMin=+0.02f*S, bMax=+0.16f*S, bMD=dMidSlice[i], bHD=0.06f*S; int bestDist=999;
          for(int j=0;j<kSlices;++j){
            if(legRValid[j]&&std::abs(j-i)<bestDist){bestDist=std::abs(j-i);bMin=legRMin[j];bMax=legRMax[j];bMD=legRMidD[j];bHD=legRHalfD[j];}
          }
          legRMin[i]=bMin; legRMax[i]=bMax; legRMidD[i]=bMD; legRHalfD[i]=bHD;
        }
      }
      // 3-tap box smooth on torso AND leg slices to eliminate sudden jumps at neck/breast/hip/knee submeshes
      static_assert(kSlices==48);
      auto smoothArr=[](float* arr){
        float tmp[48]{};
        for(int i=0;i<48;++i){
          const int i0=(i>0)?(i-1):0, i1=(i<47)?(i+1):47;
          tmp[i]=(arr[i0]+2.f*arr[i]+arr[i1])*0.25f;
        }
        for(int i=0;i<48;++i)arr[i]=tmp[i];
      };
      smoothArr(dMidSlice); smoothArr(torsoHalfW); smoothArr(torsoHalfD);
      smoothArr(legLMin); smoothArr(legLMax); smoothArr(legLMidD); smoothArr(legLHalfD);
      smoothArr(legRMin); smoothArr(legRMax); smoothArr(legRMidD); smoothArr(legRHalfD);
    }
    auto sampleSlice=[&](const float* arr,float dy)->float{
      const float f=std::clamp((dy-dyLo)/(dyHi-dyLo)*float(kSlices)-0.5f,0.f,float(kSlices-1));
      const int i0=std::clamp(int(std::floor(f)),0,kSlices-1);
      const int i1=std::min(i0+1,kSlices-1);
      const float t=f-float(i0);
      return arr[i0]*(1.f-t)+arr[i1]*t;
    };
    auto getSliceDMid=[&](float dy)->float{return sampleSlice(dMidSlice,dy);};

    // 2. Left & Right Arm centerlines (|lx| > armStart) for seamless 360-degree cylindrical arm wrap
    constexpr int kArmSlices=16;
    float armMaxR[2]={armStart,armStart};
    bool armValid[2]={false,false};
    float armMidH[2][kArmSlices]{};
    float armMidD[2][kArmSlices]{};
    for(const auto& v:bestVerts){
      const float lx=v.x*xRightSign;
      const float dy=(getH(v)-hWomb)*upSign;
      const float ax=std::fabs(lx);
      if(ax>armStart&&dy>-0.55f*S){
        const int side=(lx>=0.f)?0:1;
        if(ax>armMaxR[side])armMaxR[side]=ax;
      }
    }
    for(int side=0;side<2;++side){
      if(armMaxR[side]<=armStart+0.04f*S)continue;
      std::vector<float> bh[kArmSlices], bd[kArmSlices];
      const float invSpan=1.0f/std::max(1e-4f,armMaxR[side]-armStart);
      for(const auto& v:bestVerts){
        const float lx=v.x*xRightSign;
        const float dy=(getH(v)-hWomb)*upSign;
        if(((side==0)?(lx>armStart):(lx<-armStart))&&dy>-0.55f*S){
          const float r=std::fabs(lx);
          const int bi=std::clamp(int((r-armStart)*invSpan*float(kArmSlices)),0,kArmSlices-1);
          bh[bi].push_back(dy);
          bd[bi].push_back(getD(v)*frontSign);
        }
      }
      bool bv[kArmSlices]{};
      int validCnt=0;
      for(int i=0;i<kArmSlices;++i){
        if(bh[i].size()>=3){
          std::nth_element(bh[i].begin(),bh[i].begin()+bh[i].size()/2,bh[i].end());
          std::nth_element(bd[i].begin(),bd[i].begin()+bd[i].size()/2,bd[i].end());
          armMidH[side][i]=bh[i][bh[i].size()/2];
          armMidD[side][i]=bd[i][bd[i].size()/2];
          bv[i]=true;
          ++validCnt;
        }
      }
      if(validCnt>0){
        armValid[side]=true;
        for(int i=0;i<kArmSlices;++i){
          if(bv[i])continue;
          int bestDist=999; float bestH=0.15f*S, bestD=globalDMid;
          for(int j=0;j<kArmSlices;++j){
            if(bv[j]&&std::abs(j-i)<bestDist){bestDist=std::abs(j-i);bestH=armMidH[side][j];bestD=armMidD[side][j];}
          }
          armMidH[side][i]=bestH;
          armMidD[side][i]=bestD;
        }
      }
    }
    auto sampleArmSlice=[&](int side,const float arr[kArmSlices],float r)->float{
      const float t=std::clamp((r-armStart)/std::max(1e-4f,armMaxR[side]-armStart),0.f,1.f);
      const float f=std::clamp(t*float(kArmSlices)-0.5f,0.f,float(kArmSlices-1));
      const int i0=std::clamp(int(std::floor(f)),0,kArmSlices-1);
      const int i1=std::min(i0+1,kArmSlices-1);
      const float frac=f-float(i0);
      return arr[i0]*(1.f-frac)+arr[i1]*frac;
    };

    // 3. Full-body anatomical zones matching the actual painted silhouette of body_milk_light_4k.png & body_graffiti_simple_4k.png
    // Tight silhouette envelope eliminates empty side margins so breasts, waist sides, ribs, hips, and legs are 100% covered!
    struct ZoneSpec {
      bool isFront;
      float uCenter;
      float hwTorso; // painted half-width at chest/waist (sv <= 0.30)
      float hwHip;   // painted half-width at hips/upper thighs (sv ~ 0.44)
      float hwLeg;   // painted half-width at shins/ankles (sv ~ 0.80)
      float svTop,svBelly,svCrotch,svBot;
    };
    const ZoneSpec zones[2]={
      isMilk ? ZoneSpec{true,  0.158f, 0.088f, 0.138f, 0.105f, 0.030f, 0.330f, 0.455f, 0.850f}
             : ZoneSpec{true,  0.165f, 0.084f, 0.132f, 0.102f, 0.050f, 0.330f, 0.455f, 0.800f},
      isMilk ? ZoneSpec{false, 0.452f, 0.084f, 0.118f, 0.088f, 0.055f, 0.330f, 0.455f, 0.885f}
             : ZoneSpec{false, 0.450f, 0.082f, 0.112f, 0.086f, 0.055f, 0.330f, 0.455f, 0.960f},
    };
    struct ArmZoneSpec {
      float su0,su1,sv0,sv1;
    };
    const ArmZoneSpec armZones[2]={
      isMilk ? ArmZoneSpec{0.602f, 0.998f, 0.042f, 0.248f}
             : ArmZoneSpec{0.650f, 0.960f, 0.105f, 0.200f},
      isMilk ? ArmZoneSpec{0.630f, 0.982f, 0.281f, 0.434f}
             : ArmZoneSpec{0.695f, 0.960f, 0.295f, 0.430f},
    };

    // Piecewise-linear vertical mapping anchored at Neck/Shoulders -> Belly -> Crotch -> Ankles/Feet
    auto dyToSv=[&](float dy,const ZoneSpec& z)->float{
      if(dy>=0.0f){
        const float t=std::clamp(dy/std::max(1e-4f,dyTop),0.f,1.f);
        return z.svBelly+t*(z.svTop-z.svBelly);
      }else if(dy>=dyCrotch){
        const float t=std::clamp((-dy)/std::max(1e-4f,-dyCrotch),0.f,1.f);
        return z.svBelly+t*(z.svCrotch-z.svBelly);
      }else{
        const float t=std::clamp((dyCrotch-dy)/std::max(1e-4f,dyCrotch-dyBot),0.f,1.f);
        return z.svCrotch+t*(z.svBot-z.svCrotch);
      }
    };
    // Smooth painted half-width at source row sv
    auto svToSrcHalfW=[&](float sv,const ZoneSpec& z)->float{
      if(sv<=0.28f){
        return z.hwTorso;
      }else if(sv<=z.svCrotch){
        const float t=std::clamp((sv-0.28f)/std::max(1e-4f,z.svCrotch-0.28f),0.f,1.f);
        return z.hwTorso+t*(z.hwHip-z.hwTorso);
      }else{
        const float t=std::clamp((sv-z.svCrotch)/std::max(1e-4f,z.svBot-z.svCrotch),0.f,1.f);
        return z.hwHip+t*(z.hwLeg-z.hwHip);
      }
    };

    // Adaptive output resolution: if body UVs occupy < 40% of the atlas (e.g. 1/4 quadrant),
    // bake at 4096x4096 so effective body texel density stays crisp (>= 2048 equivalent).
    double totalUvTriArea=0.0;
    for(const auto& tri:bestTris){
      const GraffitiVert& ta=tri.v[0]; const GraffitiVert& tb=tri.v[1]; const GraffitiVert& tc=tri.v[2];
      if(ta.u<-0.05f||ta.u>1.05f||tb.u<-0.05f||tb.u>1.05f||tc.u<-0.05f||tc.u>1.05f||
         ta.v<-0.05f||ta.v>1.05f||tb.v<-0.05f||tb.v>1.05f||tc.v<-0.05f||tc.v>1.05f)continue;
      if(std::fabs(ta.u-tb.u)>0.45f||std::fabs(tb.u-tc.u)>0.45f||std::fabs(tc.u-ta.u)>0.45f||
         std::fabs(ta.v-tb.v)>0.45f||std::fabs(tb.v-tc.v)>0.45f||std::fabs(tc.v-ta.v)>0.45f)continue;
      totalUvTriArea+=0.5*std::fabs(double(tb.u-ta.u)*double(tc.v-ta.v)-double(tb.v-ta.v)*double(tc.u-ta.u));
    }
    const int kOutW=(totalUvTriArea>0.01&&totalUvTriArea<0.38)?4096:2048;
    const int kOutH=kOutW;
    std::vector<unsigned char> canvas(size_t(kOutW)*size_t(kOutH)*4,0);
    std::vector<unsigned char> uvCovered(size_t(kOutW)*size_t(kOutH),0);
    constexpr float kPi=3.14159265358979323846f;
    constexpr float kHalfPi=0.5f*kPi;

    auto smoothstep01=[](float e0,float e1,float x)->float{
      const float t=std::clamp((x-e0)/(e1-e0),0.0f,1.0f);
      return t*t*(3.0f-2.0f*t);
    };
    // Smooth per-vertex hip-to-leg blend factor (eliminates hard horizontal cut at dy==dyCrotch)
    auto calcLegBlend=[&](float dy,float lx)->float{
      const float tv=smoothstep01(dyCrotch+0.05f*S,dyCrotch-0.10f*S,dy);
      const float tc=(dy>dyCrotch-0.07f*S)?smoothstep01(0.005f*S,0.045f*S,std::fabs(lx)):1.0f;
      return tv*tc;
    };

    // Full-canvas continuous 360-degree cylindrical projection (Neck -> Torso -> Smooth Hip Blend -> Legs):
    // Zero front/back split seam, zero inner-thigh jump, zero side clamping!
    auto calcSeamlessCoord=[&](const GraffitiVert& vk,bool triRightLeg,float cyTri,float& outSu,float& outSv){
      const float lx=vk.x*xRightSign;
      const float dy=(getH(vk)-hWomb)*upSign;
      const float vd=getD(vk)*frontSign;
      const auto& zRef=zones[0];
      const float sv=dyToSv(dy,zRef);
      outSv=std::clamp(0.02f+(sv-zRef.svTop)/std::max(1e-4f,zRef.svBot-zRef.svTop)*0.96f,0.01f,0.99f);

      const float tLeg=calcLegBlend(dy,lx);
      const bool useRight=(cyTri<dyCrotch-0.05f*S)?triRightLeg:(lx>=0.0f);
      const float torsoMidD=getSliceDMid(dy);
      const float torsoHW=std::max(0.032f*S,sampleSlice(torsoHalfW,dy));
      const float torsoHD=std::max(0.032f*S,sampleSlice(torsoHalfD,dy));

      const float lMin=useRight?sampleSlice(legRMin,dy):sampleSlice(legLMin,dy);
      const float lMax=useRight?sampleSlice(legRMax,dy):sampleSlice(legLMax,dy);
      const float legCenter=0.5f*(lMin+lMax);
      const float legMidD=useRight?sampleSlice(legRMidD,dy):sampleSlice(legLMidD,dy);
      const float legHW=std::max(0.022f*S,0.5f*(lMax-lMin));
      const float legHD=std::max(0.024f*S,useRight?sampleSlice(legRHalfD,dy):sampleSlice(legLHalfD,dy));

      const float cX=tLeg*legCenter;
      const float cD=torsoMidD*(1.0f-tLeg)+legMidD*tLeg;
      const float rW=torsoHW*(1.0f-tLeg)+legHW*tLeg;
      const float rD=torsoHD*(1.0f-tLeg)+legHD*tLeg;
      const float ux=(lx-cX)/std::max(0.022f*S,rW);
      const float ud=(vd-cD)/std::max(0.022f*S,rD);
      const float th=std::atan2(ux,ud); // [-pi, +pi], 0=front, +-pi=back
      outSu=0.5f+th/(2.0f*kPi);         // [0, 1] continuous periodic wrap
    };

    // 4-zone anatomical projection (body_graffiti_simple_4k.png / body_milk_light_4k.png):
    // Smooth per-vertex hip-to-leg blend eliminates hard thigh cut; true neck radius eliminates neck side pinch!
    auto calcOrthoCoord=[&](const GraffitiVert& vk,const ZoneSpec& z,bool triRightLeg,float cyTri,float& outSu,float& outSv){
      const float lx=vk.x*xRightSign;
      const float dy=(getH(vk)-hWomb)*upSign;
      const float vd=getD(vk)*frontSign;
      const float sv=dyToSv(dy,z);
      const float effHW=svToSrcHalfW(sv,z);
      const float uC=z.uCenter;
      outSv=sv;

      // Torso / Neck normalized elliptical projection (min clamp 0.032*S fits slim necks cleanly)
      const float hw3d=std::max(0.032f*S,sampleSlice(torsoHalfW,dy));
      const float hd3d=std::max(0.032f*S,sampleSlice(torsoHalfD,dy));
      const float uxT=lx/hw3d;
      const float udT=(vd-getSliceDMid(dy))/hd3d;
      const float thT=std::atan2(uxT,udT);
      float suTorso=uC;
      if(z.isFront){
        const float nx=std::clamp(thT/kHalfPi,-1.0f,1.0f);
        suTorso=uC+nx*effHW;
      }else{
        const float bTh=(thT>=0.f)?(kPi-thT):(-kPi-thT);
        const float nx=std::clamp(bTh/kHalfPi,-1.0f,1.0f);
        suTorso=uC-nx*effHW;
      }

      const float tLeg=calcLegBlend(dy,lx);
      if(tLeg<=1e-4f){
        outSu=suTorso;
        return;
      }

      const bool useRight=(cyTri<dyCrotch-0.05f*S)?triRightLeg:(lx>=0.0f);
      const float lMin=useRight?sampleSlice(legRMin,dy):sampleSlice(legLMin,dy);
      const float lMax=useRight?sampleSlice(legRMax,dy):sampleSlice(legLMax,dy);
      const float legMidD=useRight?sampleSlice(legRMidD,dy):sampleSlice(legLMidD,dy);
      const float legHD=std::max(0.024f*S,useRight?sampleSlice(legRHalfD,dy):sampleSlice(legLHalfD,dy));
      const float legCenter=0.5f*(lMin+lMax);
      const float legHW=std::max(0.022f*S,0.5f*(lMax-lMin));
      const float uxL=(lx-legCenter)/legHW;
      const float udL=(vd-legMidD)/legHD;
      const float thL=std::atan2(uxL,udL);
      float suLeg=uC;
      if(z.isFront){
        const float nx=std::clamp(thL/kHalfPi,-1.0f,1.0f);
        const float tL=0.5f+0.5f*nx;
        suLeg=useRight?(uC+tL*effHW):(uC-effHW+tL*effHW);
      }else{
        const float bTh=(thL>=0.f)?(kPi-thL):(-kPi-thL);
        const float nx=std::clamp(bTh/kHalfPi,-1.0f,1.0f);
        const float tL=0.5f+0.5f*nx;
        suLeg=useRight?(uC-tL*effHW):(uC+effHW-tL*effHW);
      }
      outSu=suTorso*(1.0f-tLeg)+suLeg*tLeg;
    };

    for(const auto& tri:bestTris){
      const GraffitiVert& a=tri.v[0]; const GraffitiVert& b=tri.v[1]; const GraffitiVert& c=tri.v[2];
      if(a.u<-0.05f||a.u>1.05f||b.u<-0.05f||b.u>1.05f||c.u<-0.05f||c.u>1.05f||
         a.v<-0.05f||a.v>1.05f||b.v<-0.05f||b.v>1.05f||c.v<-0.05f||c.v>1.05f)continue;
      if(std::fabs(a.u-b.u)>0.45f||std::fabs(b.u-c.u)>0.45f||std::fabs(c.u-a.u)>0.45f||
         std::fabs(a.v-b.v)>0.45f||std::fabs(b.v-c.v)>0.45f||std::fabs(c.v-a.v)>0.45f)continue;

      const float rawCx=(a.x+b.x+c.x)*(1.f/3.f);
      const float cx=rawCx*xRightSign;
      const float cy=((getH(a)+getH(b)+getH(c))*(1.f/3.f)-hWomb)*upSign;
      const float cd=(getD(a)+getD(b)+getD(c))*(1.f/3.f)*frontSign;

      const int armSide=(cx>=0.f)?0:1;
      const bool isArmTri=(std::fabs(cx)>armStart&&cy>-0.55f*S&&armValid[armSide]);

      float suV[3]{}, svV[3]{};
      float suMin=0.f, suMax=1.f, svMin=0.f, svMax=1.f;
      bool wrapArmV=false;
      bool wrapU=false;

      if(isArmTri){
        const auto& az=armZones[armSide];
        suMin=isFullCanvas?0.02f:az.su0; suMax=isFullCanvas?0.98f:az.su1;
        svMin=isFullCanvas?(armSide==0?0.04f:0.52f):az.sv0;
        svMax=isFullCanvas?(armSide==0?0.48f:0.96f):az.sv1;
        wrapArmV=true;
        const float invArmLen=1.0f/std::max(0.05f*S,armMaxR[armSide]-armStart);
        float tWrap[3]{};
        for(int k=0;k<3;++k){
          const float r=std::fabs(tri.v[k].x*xRightSign);
          const float tAlong=std::clamp((r-armStart)*invArmLen,0.f,1.f);
          suV[k]=suMin+tAlong*(suMax-suMin);
          const float dh=(getH(tri.v[k])-hWomb)*upSign-sampleArmSlice(armSide,armMidH[armSide],r);
          const float dd=getD(tri.v[k])*frontSign-sampleArmSlice(armSide,armMidD[armSide],r);
          tWrap[k]=(std::atan2(dh,dd)+kPi)/(2.0f*kPi);
        }
        const float wMin=std::min({tWrap[0],tWrap[1],tWrap[2]});
        const float wMax=std::max({tWrap[0],tWrap[1],tWrap[2]});
        if(wMax-wMin>0.5f){
          for(int k=0;k<3;++k){if(tWrap[k]<0.5f)tWrap[k]+=1.0f;}
        }
        for(int k=0;k<3;++k)svV[k]=tWrap[k];
      }else{
        if(cy<dyBot-0.08f*S||cy>dyTop+0.08f*S)continue;
        const bool triRightLeg=(cx>=0.f);
        if(isFullCanvas){
          wrapU=true;
          svMin=0.01f; svMax=0.99f;
          for(int k=0;k<3;++k){
            calcSeamlessCoord(tri.v[k],triRightLeg,cy,suV[k],svV[k]);
          }
          const float uMinW=std::min({suV[0],suV[1],suV[2]});
          const float uMaxW=std::max({suV[0],suV[1],suV[2]});
          if(uMaxW-uMinW>0.5f){
            for(int k=0;k<3;++k){if(suV[k]<0.5f)suV[k]+=1.0f;}
          }
        }else{
          // Use blended leg depth midpoint below hips so front/back split matches each leg's true center
          const float tLegTri=calcLegBlend(cy,cx);
          const float legMidTri=triRightLeg?sampleSlice(legRMidD,cy):sampleSlice(legLMidD,cy);
          const float localMid=getSliceDMid(cy)*(1.0f-tLegTri)+legMidTri*tLegTri;
          const bool triFront=(cd>=localMid);
          const auto& z=zones[triFront?0:1];
          suMin=std::max(0.0f,z.uCenter-z.hwHip);
          suMax=std::min(0.60f,z.uCenter+z.hwHip);
          svMin=z.svTop; svMax=z.svBot;
          for(int k=0;k<3;++k){
            calcOrthoCoord(tri.v[k],z,triRightLeg,cy,suV[k],svV[k]);
          }
        }
      }

      const float x0=a.u*float(kOutW-1), y0=(1.f-a.v)*float(kOutH-1);
      const float x1=b.u*float(kOutW-1), y1=(1.f-b.v)*float(kOutH-1);
      const float x2=c.u*float(kOutW-1), y2=(1.f-c.v)*float(kOutH-1);
      const float area=(x1-x0)*(y2-y0)-(y1-y0)*(x2-x0);
      if(std::fabs(area)<1e-3f)continue;
      const float invArea=1.0f/area;

      const int minXpx=std::clamp(int(std::floor(std::min({x0,x1,x2}))),0,kOutW-1);
      const int maxXpx=std::clamp(int(std::ceil (std::max({x0,x1,x2}))),0,kOutW-1);
      const int minYpx=std::clamp(int(std::floor(std::min({y0,y1,y2}))),0,kOutH-1);
      const int maxYpx=std::clamp(int(std::ceil (std::max({y0,y1,y2}))),0,kOutH-1);

      for(int py=minYpx;py<=maxYpx;++py){
        const float fy=float(py)+0.5f;
        for(int px=minXpx;px<=maxXpx;++px){
          const float fx=float(px)+0.5f;
          const float w0=((x1-fx)*(y2-fy)-(y1-fy)*(x2-fx))*invArea;
          const float w1=((x2-fx)*(y0-fy)-(y2-fy)*(x0-fx))*invArea;
          const float w2=1.0f-w0-w1;
          if(w0<-0.015f||w1<-0.015f||w2<-0.015f)continue;
          uvCovered[size_t(py)*size_t(kOutW)+size_t(px)]=1;
          float su=0.f;
          if(wrapU){
            su=w0*suV[0]+w1*suV[1]+w2*suV[2];
            su=su-std::floor(su);
          }else{
            su=std::clamp(w0*suV[0]+w1*suV[1]+w2*suV[2],suMin,suMax);
          }
          float sv=0.f;
          if(wrapArmV){
            float tw=w0*svV[0]+w1*svV[1]+w2*svV[2];
            tw=tw-std::floor(tw);
            sv=svMin+tw*(svMax-svMin);
          }else{
            sv=std::clamp(w0*svV[0]+w1*svV[1]+w2*svV[2],svMin,svMax);
          }

          const float sfx=wrapU?(su*float(srcW)):(std::clamp(su,0.f,1.f)*float(srcW-1));
          const float sfy=std::clamp(sv,0.f,1.f)*float(srcH-1);
          const int sxBase=int(std::floor(sfx));
          const int sx0=wrapU?(((sxBase%srcW)+srcW)%srcW):std::clamp(sxBase,0,srcW-1);
          const int sy0=std::clamp(int(sfy),0,srcH-1);
          const int sx1=wrapU?((sx0+1)%srcW):std::min(sx0+1,srcW-1);
          const int sy1=std::min(sy0+1,srcH-1);
          const unsigned char* p00=srcRgba.data()+(size_t(sy0)*size_t(srcW)+size_t(sx0))*4;
          const unsigned char* p10=srcRgba.data()+(size_t(sy0)*size_t(srcW)+size_t(sx1))*4;
          const unsigned char* p01=srcRgba.data()+(size_t(sy1)*size_t(srcW)+size_t(sx0))*4;
          const unsigned char* p11=srcRgba.data()+(size_t(sy1)*size_t(srcW)+size_t(sx1))*4;
          if((p00[3]|p10[3]|p01[3]|p11[3])==0)continue;
          // Clean ringing-free bilinear sampling (no negative-lobe overshoot, no staircase S-curve)
          const float tx=sfx-float(sxBase), ty=sfy-float(sy0);
          const float w00=(1.f-tx)*(1.f-ty), w10=tx*(1.f-ty), w01=(1.f-tx)*ty, w11=tx*ty;
          const float fa=p00[3]*w00+p10[3]*w10+p01[3]*w01+p11[3]*w11;
          const unsigned char effA=static_cast<unsigned char>(std::clamp(int(fa+0.5f),0,255));
          if(effA>2){
            unsigned char* dst=canvas.data()+(size_t(py)*size_t(kOutW)+size_t(px))*4;
            if(effA>dst[3]){
              if(dst[3]==0)++outBakedPx;
              dst[0]=static_cast<unsigned char>(std::clamp(int(p00[0]*w00+p10[0]*w10+p01[0]*w01+p11[0]*w11+0.5f),0,255));
              dst[1]=static_cast<unsigned char>(std::clamp(int(p00[1]*w00+p10[1]*w10+p01[1]*w01+p11[1]*w11+0.5f),0,255));
              dst[2]=static_cast<unsigned char>(std::clamp(int(p00[2]*w00+p10[2]*w10+p01[2]*w01+p11[2]*w11+0.5f),0,255));
              dst[3]=effA;
            }
          }
        }
      }
    }

    if(outBakedPx<200)return false;

    // Frontier-based 6-pass UV seam bleed: mathematically identical to full-canvas 6-pass
    // 8-neighbor dilation outside uvCovered, but avoids 6x 64MB copies and 100M pixel scans.
    const int dx8[8]={-1,1,0,0,-1,-1,1,1}, dy8[8]={0,0,-1,1,-1,1,-1,1};
    std::vector<uint32_t> candidates;
    candidates.reserve(std::min<size_t>(outBakedPx,size_t(kOutW)*4));
    for(int py=0;py<kOutH;++py){
      const size_t rowBase=size_t(py)*size_t(kOutW);
      const unsigned char* rowC=canvas.data()+rowBase*4;
      for(int px=0;px<kOutW;++px){
        if(rowC[size_t(px)*4+3]<=16)continue;
        for(int d=0;d<8;++d){
          const int nx=px+dx8[d], ny=py+dy8[d];
          if(nx<1||nx>=kOutW-1||ny<1||ny>=kOutH-1)continue;
          const size_t nIdx=size_t(ny)*size_t(kOutW)+size_t(nx);
          if(uvCovered[nIdx]==0&&canvas[nIdx*4+3]==0){
            uvCovered[nIdx]|=2;
            candidates.push_back(uint32_t(nIdx));
          }
        }
      }
    }
    struct BleedWrite { uint32_t idx; unsigned char r,g,b,a; };
    std::vector<BleedWrite> writes;
    std::vector<uint32_t> nextCandidates;
    for(int pass=0;pass<6&&!candidates.empty();++pass){
      writes.clear();
      writes.reserve(candidates.size());
      for(uint32_t p32:candidates){
        const size_t pIdx=size_t(p32);
        const int py=int(pIdx/size_t(kOutW));
        const int px=int(pIdx-size_t(py)*size_t(kOutW));
        int bestA=0;
        size_t bestN=0;
        for(int d=0;d<8;++d){
          const size_t nIdx=(size_t(py+dy8[d])*size_t(kOutW)+size_t(px+dx8[d]))*4;
          if(canvas[nIdx+3]>bestA){bestA=canvas[nIdx+3];bestN=nIdx;}
        }
        if(bestA>16){
          writes.push_back({p32,canvas[bestN+0],canvas[bestN+1],canvas[bestN+2],static_cast<unsigned char>(bestA)});
        }
      }
      for(const auto& w:writes){
        const size_t idx=size_t(w.idx)*4;
        canvas[idx+0]=w.r; canvas[idx+1]=w.g; canvas[idx+2]=w.b; canvas[idx+3]=w.a;
      }
      if(pass<5){
        nextCandidates.clear();
        for(const auto& w:writes){
          const size_t pIdx=size_t(w.idx);
          const int py=int(pIdx/size_t(kOutW));
          const int px=int(pIdx-size_t(py)*size_t(kOutW));
          for(int d=0;d<8;++d){
            const int nx=px+dx8[d], ny=py+dy8[d];
            if(nx<1||nx>=kOutW-1||ny<1||ny>=kOutH-1)continue;
            const size_t nIdx=size_t(ny)*size_t(kOutW)+size_t(nx);
            if(uvCovered[nIdx]==0&&canvas[nIdx*4+3]==0){
              uvCovered[nIdx]|=2;
              nextCandidates.push_back(uint32_t(nIdx));
            }
          }
        }
        candidates.swap(nextCandidates);
      }
    }
    for(size_t i=0;i<canvas.size();i+=4){
      std::swap(canvas[i+0],canvas[i+2]);
    }

    std::string safeChar=safeCharIn;
    for(char& ch2:safeChar){
      if(!((ch2>='a'&&ch2<='z')||(ch2>='A'&&ch2<='Z')||(ch2>='0'&&ch2<='9')||ch2=='_'||ch2=='-'))ch2='_';
    }
    std::filesystem::path cacheDir=pluginDir/L".eff-cache";
    std::error_code ec;
    std::filesystem::create_directories(cacheDir,ec);
    const char* kindPfx=(bakeKind==1)?"milk_3d_":((bakeKind==2)?"custom_3d_":"graffiti_3d_");
    const std::string prefix=std::string(kindPfx)+safeChar+"_";
    for(const auto& ent:std::filesystem::directory_iterator(cacheDir,ec)){
      if(ent.is_regular_file(ec)){
        const std::string fn=ent.path().filename().string();
        if(fn.rfind(prefix,0)==0&&fn.size()>4&&fn.substr(fn.size()-4)==".png"){
          std::filesystem::remove(ent.path(),ec);
        }
      }
    }
    const std::string outName=prefix+std::to_string(GetTickCount64()%100000ULL)+".png";
    const std::filesystem::path outPath=cacheDir/outName;

    struct ComGuard{HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);~ComGuard(){if(SUCCEEDED(hr))CoUninitialize();}} com;
    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    Microsoft::WRL::ComPtr<IWICStream> stream;
    Microsoft::WRL::ComPtr<IWICBitmapEncoder> encoder;
    Microsoft::WRL::ComPtr<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;
    if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))&&
       SUCCEEDED(factory->CreateStream(&stream))&&
       SUCCEEDED(stream->InitializeFromFilename(outPath.wstring().c_str(),GENERIC_WRITE))&&
       SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder))&&
       SUCCEEDED(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache))&&
       SUCCEEDED(encoder->CreateNewFrame(&frame,nullptr))&&
       SUCCEEDED(frame->Initialize(nullptr))&&
       SUCCEEDED(frame->SetSize(UINT(kOutW),UINT(kOutH)))&&
       SUCCEEDED(frame->SetPixelFormat(&fmt))&&
       SUCCEEDED(frame->WritePixels(UINT(kOutH),UINT(kOutW*4),UINT(canvas.size()),canvas.data()))&&
       SUCCEEDED(frame->Commit())&&
       SUCCEEDED(encoder->Commit())){
      auto u8s=outPath.u8string();
      outPathUtf8.assign(reinterpret_cast<const char*>(u8s.data()),u8s.size());
      Log("[GLOW-AUTO-ALIGN-3D-BAKE] ch=%s mesh=%s tris=%zu px=%zu S=%.2f dMid=%.3f xRight=%.0f out=%s",
          matchedChar.c_str(),matchedMesh.c_str(),bestTris.size(),outBakedPx,S,globalDMid,xRightSign,outPathUtf8.c_str());
      return true;
    }
  }catch(const std::exception& be){
    Log("[GLOW-AUTO-ALIGN-3D-BAKE-ERR] %s",be.what());
  }
  return false;
}

__declspec(noinline) bool Bake3DBellyProjectionMap(
    const std::vector<GraffitiVert>& bestVerts,
    const std::vector<GraffitiTri>& bestTris,
    const std::filesystem::path& pluginDir,
    const std::string& safeCharIn,
    const std::string& matchedChar,
    const std::string& matchedMesh,
    bool zUp, float upSign, float frontSign, float hWomb, float effSpan,
    bool isMirroredUV, double aU,
    std::string& outPathUtf8, size_t& outBakedPx) noexcept {
  outPathUtf8.clear();
  outBakedPx = 0;
  try {
    auto getH = [&](const GraffitiVert& v) { return zUp ? v.z : v.y; };
    auto getD = [&](const GraffitiVert& v) { return zUp ? v.y : v.z; };
    const float S = std::clamp(effSpan / 1.55f, 0.70f, 1.35f);
    const float xRightSign = zUp ? (frontSign * upSign) : -(frontSign * upSign);
    const float armStart = 0.195f * S;
    const float dyLo = -0.32f * S, dyHi = 0.48f * S;

    constexpr int kSlices = 32;
    std::vector<float> sliceDs[kSlices], sliceAbsX[kSlices];
    for (const auto& v : bestVerts) {
      const float lx = v.x * xRightSign;
      const float dy = (getH(v) - hWomb) * upSign;
      const float vd = getD(v) * frontSign;
      if (std::fabs(lx) <= armStart + 0.025f * S && dy >= dyLo && dy <= dyHi) {
        const int bi = std::clamp(int((dy - dyLo) / (dyHi - dyLo) * float(kSlices)), 0, kSlices - 1);
        sliceDs[bi].push_back(vd);
        sliceAbsX[bi].push_back(std::fabs(lx));
      }
    }
    float dMid[kSlices]{}, halfW[kSlices]{}, halfD[kSlices]{};
    bool valid[kSlices]{};
    float gMid = 0.f; int gCnt = 0;
    for (int i = 0; i < kSlices; ++i) {
      if (sliceDs[i].size() >= 6) {
        std::sort(sliceDs[i].begin(), sliceDs[i].end());
        std::sort(sliceAbsX[i].begin(), sliceAbsX[i].end());
        const size_t n = sliceDs[i].size();
        const float d05 = sliceDs[i][n * 5 / 100], d95 = sliceDs[i][std::min(n - 1, n * 95 / 100)];
        dMid[i] = 0.5f * (d05 + d95);
        halfD[i] = std::max(0.045f * S, 0.5f * (d95 - d05));
        halfW[i] = std::max(0.075f * S, sliceAbsX[i][std::min(n - 1, n * 92 / 100)]);
        valid[i] = true;
        gMid += dMid[i]; ++gCnt;
      }
    }
    if (gCnt > 0) gMid /= float(gCnt);
    for (int i = 0; i < kSlices; ++i) {
      if (valid[i]) continue;
      int bestDist = 999; float bm = gMid, bw = 0.11f * S, bd = 0.08f * S;
      for (int j = 0; j < kSlices; ++j) {
        if (valid[j] && std::abs(j - i) < bestDist) {
          bestDist = std::abs(j - i); bm = dMid[j]; bw = halfW[j]; bd = halfD[j];
        }
      }
      dMid[i] = bm; halfW[i] = bw; halfD[i] = bd;
    }
    auto smpSlice = [&](const float arr[kSlices], float dy) -> float {
      const float f = std::clamp((dy - dyLo) / (dyHi - dyLo) * float(kSlices) - 0.5f, 0.f, float(kSlices - 1));
      const int i0 = std::clamp(int(std::floor(f)), 0, kSlices - 1);
      const int i1 = std::min(i0 + 1, kSlices - 1);
      return arr[i0] * (1.f - (f - float(i0))) + arr[i1] * (f - float(i0));
    };

    // Physical normalization: R_ref = 0.070 * S (~7cm half-width -> 14cm full tattoo at scale=1.0 on every character!)
    const float invR = 1.0f / std::max(0.03f, 0.070f * S);
    constexpr float kPi = 3.14159265358979323846f;
    constexpr int kMapW = 1024, kMapH = 1024;
    constexpr int16_t kInv = -32768;
    std::vector<int16_t> grid(size_t(kMapW) * size_t(kMapH) * 2, kInv);
    std::vector<unsigned char> cov(size_t(kMapW) * size_t(kMapH), 0);
    int minX = kMapW, maxX = -1, minY = kMapH, maxY = -1;
    double sumUvGrad = 0.0;
    size_t cntUvGrad = 0;

    for (const auto& tri : bestTris) {
      const GraffitiVert& a = tri.v[0]; const GraffitiVert& b = tri.v[1]; const GraffitiVert& c = tri.v[2];
      if (a.u < -0.05f || a.u > 1.05f || b.u < -0.05f || b.u > 1.05f || c.u < -0.05f || c.u > 1.05f ||
          a.v < -0.05f || a.v > 1.05f || b.v < -0.05f || b.v > 1.05f || c.v < -0.05f || c.v > 1.05f) continue;
      if (std::fabs(a.u - b.u) > 0.45f || std::fabs(b.u - c.u) > 0.45f || std::fabs(c.u - a.u) > 0.45f ||
          std::fabs(a.v - b.v) > 0.45f || std::fabs(b.v - c.v) > 0.45f || std::fabs(c.v - a.v) > 0.45f) continue;
      const float cx = (a.x + b.x + c.x) * (1.f / 3.f) * xRightSign;
      const float cy = ((getH(a) + getH(b) + getH(c)) * (1.f / 3.f) - hWomb) * upSign;
      const float cd = (getD(a) + getD(b) + getD(c)) * (1.f / 3.f) * frontSign;
      if (cy < dyLo || cy > dyHi || std::fabs(cx) > armStart + 0.02f * S) continue;
      if (cd < smpSlice(dMid, cy) - 0.015f * S) continue; // front torso only

      float bxV[3]{}, byV[3]{};
      for (int k = 0; k < 3; ++k) {
        const GraffitiVert& vk = tri.v[k];
        const float lx = vk.x * xRightSign;
        const float dy = (getH(vk) - hWomb) * upSign;
        const float vd = getD(vk) * frontSign;
        const float hw3d = std::max(0.075f * S, smpSlice(halfW, dy));
        const float hd3d = std::max(0.045f * S, smpSlice(halfD, dy));
        const float ux = lx / hw3d;
        const float ud = std::max(0.001f, (vd - smpSlice(dMid, dy)) / hd3d);
        const float th = std::clamp(std::atan2(ux, ud), -0.55f * kPi, 0.55f * kPi);
        // Smooth elliptical arc-length along waist/belly so wide tattoos wrap cleanly without side stretching
        const float arcX = th * hw3d;
        bxV[k] = arcX * invR;
        byV[k] = dy * invR;
      }
      const float uvArea = 0.5f * std::fabs((b.u - a.u) * (c.v - a.v) - (b.v - a.v) * (c.u - a.u));
      const float bArea = 0.5f * std::fabs((bxV[1] - bxV[0]) * (byV[2] - byV[0]) - (byV[1] - byV[0]) * (bxV[2] - bxV[0]));
      if (bArea > 1e-5f && uvArea > 1e-7f && std::fabs(cy) < 0.14f * S && std::fabs(cx) < 0.10f * S) {
        sumUvGrad += std::sqrt(double(uvArea) / double(bArea));
        ++cntUvGrad;
      }

      // Rasterize in Unity UV row order (py=0 -> v=0 bottom, py=kMapH-1 -> v=1 top)
      const float x0 = a.u * float(kMapW - 1), y0 = a.v * float(kMapH - 1);
      const float x1 = b.u * float(kMapW - 1), y1 = b.v * float(kMapH - 1);
      const float x2 = c.u * float(kMapW - 1), y2 = c.v * float(kMapH - 1);
      const float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
      if (std::fabs(area) < 1e-3f) continue;
      const float invArea = 1.0f / area;
      const int tx0 = std::clamp(int(std::floor(std::min({x0, x1, x2}))), 0, kMapW - 1);
      const int tx1 = std::clamp(int(std::ceil (std::max({x0, x1, x2}))), 0, kMapW - 1);
      const int ty0 = std::clamp(int(std::floor(std::min({y0, y1, y2}))), 0, kMapH - 1);
      const int ty1 = std::clamp(int(std::ceil (std::max({y0, y1, y2}))), 0, kMapH - 1);
      for (int py = ty0; py <= ty1; ++py) {
        const float fy = float(py) + 0.5f;
        for (int px = tx0; px <= tx1; ++px) {
          const float fx = float(px) + 0.5f;
          const float w0 = ((x1 - fx) * (y2 - fy) - (y1 - fy) * (x2 - fx)) * invArea;
          const float w1 = ((x2 - fx) * (y0 - fy) - (y2 - fy) * (x0 - fx)) * invArea;
          const float w2 = 1.0f - w0 - w1;
          if (w0 < -0.015f || w1 < -0.015f || w2 < -0.015f) continue;
          const float bx = w0 * bxV[0] + w1 * bxV[1] + w2 * bxV[2];
          const float by = w0 * byV[0] + w1 * byV[1] + w2 * byV[2];
          if (std::fabs(bx) > 7.9f || std::fabs(by) > 7.9f) continue;
          const size_t pi = size_t(py) * size_t(kMapW) + size_t(px);
          grid[pi * 2 + 0] = static_cast<int16_t>(std::clamp(int(std::lround(bx * 4000.f)), -32000, 32000));
          grid[pi * 2 + 1] = static_cast<int16_t>(std::clamp(int(std::lround(by * 4000.f)), -32000, 32000));
          if (!cov[pi]) { cov[pi] = 1; ++outBakedPx; }
          if (px < minX) minX = px; if (px > maxX) maxX = px;
          if (py < minY) minY = py; if (py > maxY) maxY = py;
        }
      }
    }
    if (outBakedPx < 64 || maxX < minX || maxY < minY) return false;

    // 2-pixel seam bleed strictly outside UV-covered pixels so island edges interpolate cleanly
    for (int pass = 0; pass < 2; ++pass) {
      std::vector<int16_t> next = grid;
      std::vector<unsigned char> nextCov = cov;
      const int bx0 = std::max(1, minX - 2), bx1 = std::min(kMapW - 2, maxX + 2);
      const int by0 = std::max(1, minY - 2), by1 = std::min(kMapH - 2, maxY + 2);
      for (int py = by0; py <= by1; ++py) {
        for (int px = bx0; px <= bx1; ++px) {
          const size_t pi = size_t(py) * size_t(kMapW) + size_t(px);
          if (cov[pi]) continue;
          static constexpr int ox[4] = {-1, 1, 0, 0};
          static constexpr int oy[4] = {0, 0, -1, 1};
          for (int d = 0; d < 4; ++d) {
            const size_t ni = size_t(py + oy[d]) * size_t(kMapW) + size_t(px + ox[d]);
            if (cov[ni]) {
              next[pi * 2 + 0] = grid[ni * 2 + 0];
              next[pi * 2 + 1] = grid[ni * 2 + 1];
              nextCov[pi] = 1;
              if (px < minX) minX = px; if (px > maxX) maxX = px;
              if (py < minY) minY = py; if (py > maxY) maxY = py;
              break;
            }
          }
        }
      }
      grid.swap(next);
      cov.swap(nextCov);
    }

    std::string cleanName = safeCharIn.empty() ? "global" : safeCharIn;
    for (char& ch : cleanName) {
      if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) ch = '_';
    }
    std::filesystem::path outDir = pluginDir / L".eff-cache";
    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);
    const std::string fname = "baked_tattoo3d_" + cleanName + ".bin";
    std::filesystem::path outPath = outDir / std::filesystem::path(fname);
    std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    struct Header {
      uint32_t magic;
      uint32_t w, h;
      int32_t minX, maxX, minY, maxY;
      float uvPerR;
    } hdr{0x33544245u, uint32_t(kMapW), uint32_t(kMapH), minX, maxX, minY, maxY,
          (cntUvGrad > 0) ? std::clamp(float(sumUvGrad / double(cntUvGrad)), 0.01f, 0.50f) : 0.08f};
    out.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
    out.write(reinterpret_cast<const char*>(grid.data()), std::streamsize(grid.size() * sizeof(int16_t)));
    out.close();
    if (!out) return false;
    auto u8 = outPath.u8string();
    outPathUtf8.assign(reinterpret_cast<const char*>(u8.data()), u8.size());
    Log("[TATTOO-3D-BAKE] char=%s mesh=%s out=%s px=%zu bbox=[%d..%d,%d..%d] uvPerR=%.4f",
        matchedChar.c_str(), matchedMesh.c_str(), outPathUtf8.c_str(), outBakedPx, minX, maxX, minY, maxY, hdr.uvPerR);
    return true;
  } catch (...) {
    return false;
  }
}
#pragma optimize("", on)

struct AsyncBakeResult {
  uint64_t jobId=0;
  std::string jobKey;
  int targetSlot=0;
  std::string targetChar,matchedChar,matchedMesh,matchedMat,readMode;
  int matchedSubmesh=0,mergedMeshes=0;
  float uCenter=0.5f,vCenter=0.5f,outScale=0.22f,outAspect=1.0f,outOX=0.0f,outOY=0.0f;
  bool outFlipY=false,isMirroredUV=false,zUp=true;
  float upSign=1.0f,frontSign=1.0f,hWomb=0.0f,effSpan=1.0f;
  float minX=0.0f,maxX=0.0f,minY=0.0f,maxY=0.0f,minZ=0.0f,maxZ=0.0f;
  float lowRatio=0.0f,highRatio=0.0f;
  double duPerCm=0.0,dvPerCm=0.0,gradRef=0.0,avgGrad=0.0;
  size_t skinVerts=0;
  bool bakedOk=false;
  std::string outPathUtf8;
  size_t bakedPx=0;
};
std::mutex asyncBakeMutex;
std::mutex asyncBakeWorkerMutex;
std::vector<AsyncBakeResult> asyncBakeCompleted;
std::atomic<uint64_t> asyncBakeSeq{0};
std::unordered_map<std::string,uint64_t> asyncBakeLatestByKey;

inline void ApplyAutoAlignResult(const AsyncBakeResult& res) noexcept {
  using namespace RuntimeControls;
  try{
    auto cfg=panel.globalMaterials.ReadConfig();
    auto& dstProf=res.targetChar.empty()?cfg.global:cfg.perChar[res.targetChar];
    const char* slotTag="Tattoo";
    float appliedScale=res.outScale;
    if(res.targetSlot==1||res.targetSlot==2||res.targetSlot==3){
      if(res.bakedOk&&!res.outPathUtf8.empty()){
        auto& dstLayer=(res.targetSlot==1)?dstProf.quick.bodyMilk:((res.targetSlot==3)?dstProf.quick.bodyCustom:dstProf.quick.bodyGraffiti);
        dstLayer.bakedTex=res.outPathUtf8;
        dstLayer.scale=1.0f;
        dstLayer.offsetX=0.0f;
        dstLayer.offsetY=0.0f;
        dstLayer.rotate=0.0f;
        dstLayer.flipY=false;
        dstLayer.tile=false;
        dstLayer.autoAligned=true;
        slotTag=(res.targetSlot==1)?"Milk-3D":((res.targetSlot==3)?"Custom-3D":"Graffiti-3D");
        appliedScale=1.0f;
      }else{
        if(res.targetSlot==3){
          slotTag="Custom";
          appliedScale=(res.gradRef>1e-4)?std::clamp(float(res.gradRef*18.0),0.10f,1.00f):0.25f;
          dstProf.quick.bodyCustom.bakedTex.clear();
          dstProf.quick.bodyCustom.offsetX=res.outOX;
          dstProf.quick.bodyCustom.offsetY=res.outOY;
          dstProf.quick.bodyCustom.scale=appliedScale;
          dstProf.quick.bodyCustom.flipY=res.outFlipY;
          dstProf.quick.bodyCustom.rotate=0.f;
          dstProf.quick.bodyCustom.tile=false;
          dstProf.quick.bodyCustom.autoAligned=true;
        }else{
          constexpr float kSrcBellyU=0.160f;
          constexpr float kSrcBellyV=0.330f;
          constexpr double kSrcUvPerCm=0.0075;
          slotTag=(res.targetSlot==1)?"Milk":"Graffiti";
          const bool isNonStandardUV=res.isMirroredUV||(std::fabs(res.uCenter-kSrcBellyU)>0.20f);
          appliedScale=isNonStandardUV?0.60f:((res.avgGrad>1e-4)?std::clamp(float(res.avgGrad/kSrcUvPerCm),0.95f,1.45f):1.0f);
          const float fullOX=std::clamp(res.uCenter-0.5f-(kSrcBellyU-0.5f)*appliedScale,-0.50f,0.50f);
          const float fullOY=std::clamp(
              res.outFlipY?(res.vCenter-0.5f-(kSrcBellyV-0.5f)*appliedScale)
                          :(res.vCenter-0.5f+(kSrcBellyV-0.5f)*appliedScale),
              -0.50f,0.50f);
          auto& dstLayer=(res.targetSlot==1)?dstProf.quick.bodyMilk:dstProf.quick.bodyGraffiti;
          dstLayer.bakedTex.clear();
          dstLayer.offsetX=fullOX;
          dstLayer.offsetY=fullOY;
          dstLayer.scale=appliedScale;
          dstLayer.flipY=res.outFlipY;
          dstLayer.rotate=0.f;
          dstLayer.tile=true;
          dstLayer.autoAligned=true;
        }
      }
    }else{
      if(res.bakedOk&&!res.outPathUtf8.empty()){
        dstProf.quick.glow3DMap=res.outPathUtf8;
        dstProf.quick.glowOffsetX=0.f;
        dstProf.quick.glowOffsetY=0.f;
        dstProf.quick.glowScale=1.0f;
        dstProf.quick.glowAspect=1.0f;
        dstProf.quick.glowRotate=0.f;
        dstProf.quick.glowFlipY=false;
        dstProf.quick.glowAutoAligned=true;
        for(auto& [pid,sl]:dstProf.quick.glowPerPattern){
          sl.scale=1.0f;sl.aspect=1.0f;sl.offsetX=0.f;sl.offsetY=0.f;sl.rotate=0.f;sl.flipY=false;
        }
        dstProf.quick.SaveCurrentGlowToSlot();
        slotTag="Tattoo-3D";
        appliedScale=1.0f;
      }else{
        dstProf.quick.glow3DMap.clear();
        dstProf.quick.glowOffsetX=res.outOX;
        dstProf.quick.glowOffsetY=res.outOY;
        dstProf.quick.glowScale=res.outScale;
        dstProf.quick.glowAspect=res.outAspect;
        dstProf.quick.glowFlipY=res.outFlipY;
        dstProf.quick.glowAutoAligned=true;
        dstProf.quick.SaveCurrentGlowToSlot();
      }
    }
    panel.globalMaterials.WriteConfig(std::move(cfg));
    panel.globalMaterials.SaveNow();
    panel.globalMaterials.revision.fetch_add(1,std::memory_order_release);

    char msg[256];
    std::snprintf(msg,sizeof(msg),"OK[%s/%s] %s/%s sm=%d UV=(%.3f,%.3f) S=%.3f Asp=%.2f",
                  slotTag,res.readMode.c_str(),res.matchedChar.c_str(),res.matchedMesh.c_str(),res.matchedSubmesh,res.uCenter,res.vCenter,appliedScale,res.outAspect);
    panel.globalMaterials.SetAutoAlignStatus(msg, res.targetSlot);
    Log("[GLOW-AUTO-ALIGN] %s mat=%s meshes=%d hWomb=%.3f bbox=[x:%.2f..%.2f y:%.2f..%.2f z:%.2f..%.2f] zUp=%d up=%.0f(%.2f/%.2f) fSign=%.0f du/cm=%.4f dv/cm=%.4f skinVerts=%zu",
        msg,res.matchedMat.c_str(),res.mergedMeshes,res.hWomb,res.minX,res.maxX,res.minY,res.maxY,res.minZ,res.maxZ,int(res.zUp),res.upSign,res.lowRatio,res.highRatio,res.frontSign,res.duPerCm,res.dvPerCm,res.skinVerts);
  }catch(const std::exception& e){
    panel.globalMaterials.SetAutoAlignStatus(std::string("Auto-align apply error: ")+e.what(), res.targetSlot);
    Log("[GLOW-AUTO-ALIGN-GAP] apply=%s",e.what());
  }
}

void Frame() noexcept {
  using namespace RuntimeControls;
  namespace R=FullResourceReload;
  if(!RuntimeMaterials::enabled||!R::api.shader)return;
  {
    std::vector<AsyncBakeResult> ready;
    {
      std::lock_guard<std::mutex> lk(asyncBakeMutex);
      if(!asyncBakeCompleted.empty()) ready.swap(asyncBakeCompleted);
    }
    for(const auto& res:ready){
      bool isLatest=true;
      {
        std::lock_guard<std::mutex> lk(asyncBakeMutex);
        auto it=asyncBakeLatestByKey.find(res.jobKey);
        if(it!=asyncBakeLatestByKey.end()&&it->second!=res.jobId) isLatest=false;
      }
      if(isLatest) ApplyAutoAlignResult(res);
    }
  }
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

        using Vert = GraffitiVert;
        using Tri3 = GraffitiTri;
        std::vector<Vert> bestVerts;
        std::vector<Vert> fallbackVerts;
        std::vector<Tri3> bestTris;
        std::vector<Tri3> fallbackTris;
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
                void* bt=RuntimeMaterials::UnwrapOriginalBaseMap(SafeGetMaterialTexture(mat,bmId));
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
            std::vector<Tri3> meshTris;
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
                    if(ma.getTriangles&&(subCount>1||(targetSlot>=0&&targetSlot<=3))){
                      for(int sm:skinSubmeshes){
                        if(sm>=subCount)continue;
                        int smIdx=sm;void* sa[]={&smIdx};
                        auto tArr=Ref::Make(Call(ma.getTriangles,meshObj.Get(),sa),false);
                        size_t tLen=0;
                        if(tArr.Get()&&ArrayLength(tArr.Get(),&tLen)&&tLen>0&&tLen<=2000000){
                          std::vector<int> tris(tLen);
                          if(CopyRaw((char*)tArr.Get()+32,tris.data(),tLen*sizeof(int))){
                            for(int vi:tris)if(vi>=0&&size_t(vi)<n)inSkin[size_t(vi)]=1;
                            if(targetSlot>=0&&targetSlot<=3){
                              meshTris.reserve(meshTris.size()+tLen/3);
                              for(size_t k=0;k+2<tLen;k+=3){
                                const int i0=tris[k],i1=tris[k+1],i2=tris[k+2];
                                if(i0>=0&&i1>=0&&i2>=0&&size_t(i0)<n&&size_t(i1)<n&&size_t(i2)<n){
                                  meshTris.push_back({{allVerts[size_t(i0)],allVerts[size_t(i1)],allVerts[size_t(i2)]}});
                                }
                              }
                            }
                          }
                        }
                      }
                      if(subCount<=1)std::fill(inSkin.begin(),inSkin.end(),1);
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
                    if((subCount>1||(targetSlot>=0&&targetSlot<=3))&&hasNativeIb&&ma.icIdxStart&&ma.icIdxCount&&ma.icIdxFmt){
                      void* ibPtr=fetchNativeIb();
                      const int idxFmt=ma.icIdxFmt(meshObj.Get()); // 0=UInt16, 1=UInt32
                      const size_t idxSize=(idxFmt==1)?4u:2u;
                      std::vector<unsigned char> ibBytes;
                      if(readD3D11Buffer(ibPtr,ibBytes)){
                        auto readIdx=[&](uint32_t pos)->uint32_t{
                          if(idxSize==4){uint32_t v32=0;std::memcpy(&v32,ibBytes.data()+size_t(pos)*4,4);return v32;}
                          uint16_t v16=0;std::memcpy(&v16,ibBytes.data()+size_t(pos)*2,2);return v16;
                        };
                        for(int sm:skinSubmeshes){
                          if(sm>=subCount)continue;
                          const uint32_t iStart=ma.icIdxStart(meshObj.Get(),sm);
                          const uint32_t iCount=ma.icIdxCount(meshObj.Get(),sm);
                          const uint32_t baseV=ma.icBaseVert?ma.icBaseVert(meshObj.Get(),sm):0u;
                          if(size_t(iStart+iCount)*idxSize<=ibBytes.size()){
                            for(uint32_t k=0;k<iCount;++k){
                              const uint32_t vi=readIdx(iStart+k)+baseV;
                              if(vi<uint32_t(vCnt)){inSkin[vi]=1;if(subCount>1)filteredSub=true;}
                            }
                            if(targetSlot>=0&&targetSlot<=3){
                              meshTris.reserve(meshTris.size()+size_t(iCount/3));
                              for(uint32_t k=0;k+2<iCount;k+=3){
                                const uint32_t i0=readIdx(iStart+k)+baseV;
                                const uint32_t i1=readIdx(iStart+k+1)+baseV;
                                const uint32_t i2=readIdx(iStart+k+2)+baseV;
                                if(i0<uint32_t(vCnt)&&i1<uint32_t(vCnt)&&i2<uint32_t(vCnt)){
                                  meshTris.push_back({{allVerts[i0],allVerts[i1],allVerts[i2]}});
                                }
                              }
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
                  if(!meshTris.empty())bestTris.insert(bestTris.end(),meshTris.begin(),meshTris.end());
                  ++mergedMeshes;
                  if(matchedChar.empty()||skinVerts.size()>2000){
                    matchedChar=ch;matchedMat=firstSkinMatName;matchedSubmesh=skinSubmeshes.front();readMode=mode;matchedMesh=mName;
                  }
                }else{
                  fallbackVerts.insert(fallbackVerts.end(),skinVerts.begin(),skinVerts.end());
                  if(!meshTris.empty())fallbackTris.insert(fallbackTris.end(),meshTris.begin(),meshTris.end());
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
          bestTris=std::move(fallbackTris);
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
            const auto& dstProf=targetChar.empty()?cfg.global:cfg.perChar[targetChar];
            const double gradRef=std::max(effDuPerCm,dvPerCm);
            const double avgGrad=(effDuPerCm>1e-4&&dvPerCm>1e-4)?(0.5*(effDuPerCm+dvPerCm)):gradRef;

            AsyncBakeResult baseRes;
            baseRes.targetSlot=targetSlot;
            baseRes.targetChar=targetChar;
            baseRes.matchedChar=matchedChar;
            baseRes.matchedMesh=matchedMesh;
            baseRes.matchedMat=matchedMat;
            baseRes.readMode=readMode;
            baseRes.matchedSubmesh=matchedSubmesh;
            baseRes.mergedMeshes=mergedMeshes;
            baseRes.uCenter=uCenter; baseRes.vCenter=vCenter;
            baseRes.outScale=outScale; baseRes.outAspect=outAspect;
            baseRes.outOX=outOX; baseRes.outOY=outOY;
            baseRes.outFlipY=outFlipY; baseRes.isMirroredUV=isMirroredUV; baseRes.zUp=zUp;
            baseRes.upSign=upSign; baseRes.frontSign=frontSign;
            baseRes.hWomb=hWomb; baseRes.effSpan=effSpan;
            baseRes.minX=minX; baseRes.maxX=maxX;
            baseRes.minY=minY; baseRes.maxY=maxY;
            baseRes.minZ=minZ; baseRes.maxZ=maxZ;
            baseRes.lowRatio=lowRatio; baseRes.highRatio=highRatio;
            baseRes.duPerCm=duPerCm; baseRes.dvPerCm=dvPerCm;
            baseRes.gradRef=gradRef; baseRes.avgGrad=avgGrad;
            baseRes.skinVerts=bestVerts.size();
            baseRes.jobKey=targetChar+"#"+std::to_string(targetSlot);

            const bool needBody3D=(targetSlot==1||targetSlot==2||targetSlot==3)&&
                                  bestTris.size()>=50&&
                                  (targetSlot!=3||!dstProf.quick.bodyCustomTex.empty());
            const bool needTattoo3D=(targetSlot==0)&&dstProf.quick.glowUse3D&&bestTris.size()>=50;
            if(needBody3D||needTattoo3D){
              const uint64_t myJob=++asyncBakeSeq;
              baseRes.jobId=myJob;
              {
                std::lock_guard<std::mutex> lk(asyncBakeMutex);
                asyncBakeLatestByKey[baseRes.jobKey]=myJob;
              }
              const int bKind=(targetSlot==1)?1:((targetSlot==3)?2:0);
              const int bakeVariant=(targetSlot==1)?dstProf.quick.bodyMilkDensity:((targetSlot==2)?dstProf.quick.bodyGraffitiStyle:0);
              const std::string customSrcCopy=dstProf.quick.bodyCustomTex;
              const std::filesystem::path pluginDirCopy=panel.globalMaterials.configPath.parent_path();
              const std::string safeChar=targetChar.empty()?(matchedChar.empty()?"global":matchedChar):targetChar;
              panel.globalMaterials.SetAutoAlignStatus("Baking 3D...", targetSlot);
              std::thread([res=std::move(baseRes),
                           verts=std::move(bestVerts),
                           tris=std::move(bestTris),
                           needBody3D,bKind,bakeVariant,customSrcCopy,pluginDirCopy,safeChar,aU]() mutable {
                try{
                  std::lock_guard<std::mutex> wlk(asyncBakeWorkerMutex);
                  {
                    std::lock_guard<std::mutex> lk(asyncBakeMutex);
                    auto it=asyncBakeLatestByKey.find(res.jobKey);
                    if(it!=asyncBakeLatestByKey.end()&&it->second!=res.jobId) return;
                  }
                  if(needBody3D){
                    res.bakedOk=Bake3DBodyGraffitiPng(
                        bKind,bakeVariant,customSrcCopy,
                        verts,tris,pluginDirCopy,
                        safeChar,res.matchedChar,res.matchedMesh,
                        res.zUp,res.upSign,res.frontSign,res.hWomb,res.effSpan,res.isMirroredUV,aU,
                        res.outPathUtf8,res.bakedPx);
                  }else{
                    res.bakedOk=Bake3DBellyProjectionMap(
                        verts,tris,pluginDirCopy,
                        safeChar,res.matchedChar,res.matchedMesh,
                        res.zUp,res.upSign,res.frontSign,res.hWomb,res.effSpan,res.isMirroredUV,aU,
                        res.outPathUtf8,res.bakedPx);
                  }
                  {
                    std::lock_guard<std::mutex> lk(asyncBakeMutex);
                    asyncBakeCompleted.push_back(std::move(res));
                  }
                }catch(...){}
              }).detach();
            }else{
              const uint64_t myJob=++asyncBakeSeq;
              baseRes.jobId=myJob;
              {
                std::lock_guard<std::mutex> lk(asyncBakeMutex);
                asyncBakeLatestByKey[baseRes.jobKey]=myJob;
              }
              ApplyAutoAlignResult(baseRes);
            }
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
    static ULONGLONG lastAutoScanTick=0;
    const uint64_t curRev=R::charOwnerRevision+RuntimeCharacterScanner::sceneOwnerRevision;
    const ULONGLONG nowTick=GetTickCount64();
    if(autoScanOwnerRev!=curRev){
      autoScanOwnerRev=curRev;
      const ULONGLONG earliest=lastAutoScanTick?(lastAutoScanTick+4000):0;
      autoScanAt=std::max(nowTick+900,earliest);
    }
    if(autoScanAt&&nowTick>=autoScanAt){autoScanAt=0;lastAutoScanTick=nowTick;ScanLiveShaders(false);}
  }
  const auto now=GetTickCount64();
  if(!materialOverrides.empty()&&now>=nextTextureKeepAlive){
    nextTextureKeepAlive=now+10000;
    for(const auto& rule:materialOverrides){
      if(rule.kind==Rule::Texture&&!rule.texturePath.empty()&&
         rule.texturePath.rfind("procedural:heart_basemap",0)!=0&&
         rule.texturePath.rfind("procedural:face_basemap",0)!=0&&
         rule.texturePath.rfind("procedural:hair_basemap",0)!=0&&
         rule.texturePath.rfind("procedural:body_basemap",0)!=0&&
         rule.texturePath.rfind("procedural:body_wetmap",0)!=0&&
         rule.texturePath.rfind("procedural:glow_tattoo",0)!=0){
        RuntimeMaterials::RequestDissolveTexture(rule.texturePath);
      }
    }
  }
  if(materialOverrides.empty()&&tracked.empty()){
    if(!appliedRules.empty()){appliedRules.clear();roots.clear();dirty=false;}
    return;
  }
  const bool ownersChanged=ownerRevision!=R::charOwnerRevision||cloneRevision!=R::materialCloneRevision||
                           sceneRev!=RuntimeCharacterScanner::sceneOwnerRevision;
  const bool controlsChanged=controlRevision!=revision;
  auto tickGlowAnim=[&]() noexcept {
    if(!api.propertyId||tracked.empty())return;
    static uint64_t cachedGlowRev=~uint64_t(0);
    static bool cachedGlowAnim=false;
    static EiemGlobalMaterials::Config cachedGlowCfg;
    const uint64_t curGlowRev=panel.globalMaterials.revision.load(std::memory_order_acquire);
    if(cachedGlowRev!=curGlowRev){
      cachedGlowRev=curGlowRev;
      cachedGlowCfg=panel.globalMaterials.ReadConfig();
      cachedGlowAnim=false;
      if(cachedGlowCfg.masterEnabled){
        if(cachedGlowCfg.global.quick.glowEnabled&&cachedGlowCfg.global.quick.glowEmit&&cachedGlowCfg.global.quick.glowAnimMode!=2)
          cachedGlowAnim=true;
        else{
          for(const auto& [cid,pr]:cachedGlowCfg.perChar){
            if(pr.quick.glowEnabled&&pr.quick.glowEmit&&pr.quick.glowAnimMode!=2){cachedGlowAnim=true;break;}
          }
        }
      }
    }
    if(!cachedGlowAnim)return;
    try{
      const auto& gcfg=cachedGlowCfg;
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
        const float minR=std::clamp(qPtr->glowMinRatio,0.02f,1.0f);
        const float curBright=std::clamp(qPtr->glowBrightness,0.2f,12.0f)*(minR+(1.f-minR)*sx);
        std::array<float,4> curCol{1.f,1.f,1.f,1.f};
        if(qPtr->glowAnimMode==1){
          const float h=float(std::fmod(tSec*double(spd)*1.6666667,1.0));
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
  auto isRendererVisibleFast=[&](void* rObj) noexcept -> bool {
    try{
      if(RuntimeShapes::api.getEnabled&&Scalar<unsigned char>(RuntimeShapes::api.getEnabled,rObj)==0)return false;
      if(RuntimeShapes::api.rendererGameObject){
        void* go=Call(RuntimeShapes::api.rendererGameObject,rObj);
        if(RuntimeShapes::Alive(go)){
          if(RuntimeShapes::api.activeInHierarchyIcall){
            if(RuntimeShapes::api.activeInHierarchyIcall(go)==0)return false;
          }else if(RuntimeShapes::api.activeInHierarchy){
            if(Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy,go)==0)return false;
          }
        }
      }
    }catch(...){}
    return true;
  };
  static ULONGLONG nextVisPollAt=0;
  static uint64_t lastVisHash=0;
  if(!roots.empty()&&!materialOverrides.empty()&&now>=nextVisPollAt){
    nextVisPollAt=now+1000;
    uint64_t vh=1469598103934665603ULL;
    for(const auto& [rp,rt]:roots){
      for(const auto& comp:rt.renderers){
        void* rObj=comp.Get();
        if(!RuntimeShapes::Alive(rObj))continue;
        // Skip VFX/weapon MeshRenderers that blink constantly during combat/movement
        if(RuntimeShapes::RendererKind(rObj)!=137)continue;
        const uint64_t bit=isRendererVisibleFast(rObj)?1ULL:0ULL;
        vh^=(reinterpret_cast<uintptr_t>(rObj)<<1)|bit;
        vh*=1099511628211ULL;
      }
    }
    if(lastVisHash!=0&&vh!=lastVisHash){dirty=true;nextDirtyScan=std::min(nextDirtyScan,now+500);}
    lastVisHash=vh;
  }
  const bool dirtyReady=dirty&&now>=nextDirtyScan;
  if(ruleRevision==materialOverrideRevision&&!ownersChanged&&!controlsChanged&&!dirtyReady){
    tickGlowAnim();
    return;
  }  ++EffDiag::cur.matOvFullScans;
  gameThread.store(GetCurrentThreadId(),std::memory_order_relaxed);
  try{
    ruleRevision=materialOverrideRevision;
    ownerRevision=R::charOwnerRevision;
    cloneRevision=R::materialCloneRevision;
    sceneRev=RuntimeCharacterScanner::sceneOwnerRevision;
    controlRevision=revision;
    if(dirtyReady){dirty=false;nextDirtyScan=now+250;}
    appliedRules=materialOverrides;
    {
      // Global EFMI EFF_Overlay_Bridge DDS applies to ALL characters on the GPU, so ONLY export
      // Global (rule.character.empty()) overlay rules; per-character rules must stay isolated to Unity _BaseMap!
      const std::string* lastFaceSpec=nullptr;
      const std::string* lastHairSpec=nullptr;
      const std::string* lastBodySpec=nullptr;
      for(const auto& rule:appliedRules){
        if(rule.kind!=Rule::Texture||!rule.character.empty())continue;
        if(rule.texturePath.rfind("procedural:face_basemap",0)==0)lastFaceSpec=&rule.texturePath;
        else if(rule.texturePath.rfind("procedural:hair_basemap",0)==0)lastHairSpec=&rule.texturePath;
        else if(rule.texturePath.rfind("procedural:body_basemap",0)==0)lastBodySpec=&rule.texturePath;
      }
      if(lastFaceSpec)RuntimeMaterials::ExportOverlayBridgeStandalone(*lastFaceSpec);
      else EiemEfmiBridge::ClearFaceOverlay();
      if(lastHairSpec)RuntimeMaterials::ExportOverlayBridgeStandalone(*lastHairSpec);
      else EiemEfmiBridge::ClearHairOverlay();
      if(lastBodySpec)RuntimeMaterials::ExportOverlayBridgeStandalone(*lastBodySpec);
      else EiemEfmiBridge::ClearBodyOverlay();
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
    struct OwnerInfo {Ref root;std::set<std::string> paths;std::string character;bool isCharacter=false;bool isUiModel=false;};
    std::unordered_map<void*,OwnerInfo> owners;
    const auto add=[&](const Ref& ref,const std::string& path,bool isUi=false){
      auto root=ref.Get();
      if(!RuntimeShapes::Alive(root)||RuntimeCharacterScanner::IsNpcPath(path))return;
      const auto resolvedCh=RuntimeCharacterScanner::ResolveCharacterCodeDeep(root,path,false);
      if(RuntimeCharacterScanner::IsExcludedNpc(root,path,resolvedCh))return;
      auto& info=owners.try_emplace(root,OwnerInfo{ref,{},{},false,false}).first->second;
      if(isUi)info.isUiModel=true;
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
    for(const auto& [key,part]:R::liveParts)if(part.part.Get())add(part.root,part.path,false);
    for(const auto& [key,model]:R::liveUIModels)if(model.loader.Get())add(model.root,model.path,true);
    for(const auto& [key,clone]:R::liveControlledClones)add(clone.root,clone.path,false);
    for(const auto& [key,clone]:R::liveMaterialClones)add(clone.root,clone.path,false);
    for(const auto& [key,so]:RuntimeCharacterScanner::sceneOwners)add(so.root,{},false);

    for(auto it=roots.begin();it!=roots.end();)
      if(!owners.count(it->first))it=roots.erase(it);else ++it;

    // Collect unique live Material* instances from all matching renderers
    struct MatVisit {
      std::string shaderName;
      std::string character;
      bool isCharacter=false;
      bool isUiModel=false;
      std::set<std::string> meshes;
      std::set<std::string> paths;
    };
    std::unordered_map<void*,MatVisit> uniqueMats;
    std::set<void*> seenRenderers;
    const bool anyMeshFilter=std::any_of(appliedRules.begin(),appliedRules.end(),[](const Rule& r){return !r.mesh.empty();});

    const bool rescanRoots=ownersChanged;
    for(const auto& [rootPtr,owner]:owners){
      auto found=roots.find(rootPtr);
      if(found==roots.end()||found->second.object.Get()!=rootPtr||rescanRoots){
        Root candidate{owner.root,{},owner.character,owner.isCharacter,owner.isUiModel};
        for(const auto& comp:R::Components(rootPtr)){
          auto obj=comp.Get();
          if(RuntimeShapes::Alive(obj)&&RuntimeShapes::RendererKind(obj))
            candidate.renderers.push_back(Ref::Make(obj,true));
        }
        found=roots.insert_or_assign(rootPtr,std::move(candidate)).first;
      }else{
        found->second.character=owner.character;found->second.isCharacter=owner.isCharacter;found->second.isUiModel=owner.isUiModel;
      }
      if(!owner.isUiModel&&!RuntimeCharacterScanner::IsRootActive(rootPtr))continue;
      for(const auto& comp:found->second.renderers){
        auto rObj=comp.Get();
        if(!RuntimeShapes::Alive(rObj)||!seenRenderers.insert(rObj).second)continue;
        if(api.shadowMode&&Scalar<int>(api.shadowMode,rObj)==3)continue;
        if(!isRendererVisibleFast(rObj))continue;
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
          it->second.isUiModel=it->second.isUiModel||owner.isUiModel;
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
    int baseMapPropId=0,emMapPropId=0;
    {
      auto bmKey=Ref::Make(il2cpp_string_new("_BaseMap"),false);
      void* ba[]={bmKey.Get()};
      baseMapPropId=Scalar<int>(api.propertyId,nullptr,ba);
      auto emKey=Ref::Make(il2cpp_string_new("_EmissionMap"),false);
      void* ea[]={emKey.Get()};
      emMapPropId=Scalar<int>(api.propertyId,nullptr,ea);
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
    std::unordered_set<void*> activeBaseMapMats;
    std::unordered_set<void*> activeEmissionMats;
    int newCompositesThisFrame=0;
    bool deferredComposites=false; bool waitingMipComposites=false;
    for(const auto& [matPtr,visit]:uniqueMats){
      if(visit.shaderName.empty()||!RuntimeShapes::Alive(matPtr))continue;
      const bool shaderIsChar=visit.shaderName.rfind("HGRP/Character",0)==0||visit.shaderName.find("Character")!=std::string::npos;

      std::string rawMatName;
      try{rawMatName=String(Call(RuntimeShapes::api.name,matPtr));}catch(...){}
      const std::string matNameLow=EiemGlobalMaterials::LowerAscii(rawMatName);
      int faceChecked=-1; // -1=unknown, 0=not face, 1=face
      auto checkIsFaceMat=[&](int texPropId)->bool{
        if(faceChecked>=0)return faceChecked!=0;
        bool isFace=(matNameLow.find("face")!=std::string::npos);
        if(!isFace&&api.getMaterialTexture&&texPropId!=0){
          try{
            void* bt=RuntimeMaterials::UnwrapOriginalBaseMap(SafeGetMaterialTexture(matPtr,texPropId));
            if(RuntimeShapes::Alive(bt)){
              auto tn=EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name,bt)));
              if(tn.find("face")!=std::string::npos)isFace=true;
            }
          }catch(...){}
        }
        faceChecked=isFace?1:0;
        return isFace;
      };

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
          if(!checkIsFaceMat(rulePropIds[ri]))continue;
        }
        else if(rule.excludeFace||(rule.kind==Rule::Texture&&(rule.texturePath.rfind("procedural:body_basemap",0)==0||rule.texturePath.rfind("procedural:body_wetmap",0)==0))){
          if(checkIsFaceMat(baseMapPropId))continue;
        }
        int id=rulePropIds[ri];
        if(rule.kind==Rule::Keyword){
          if(rule.property.empty()||!api.keywordOn||!api.keywordOff)continue;
        }else{
          if(!MaterialHasPropertyId(matPtr,id,rule.property))continue;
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
      const std::string baseMatName=StripInstanceSuffix(rawMatName);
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
            const bool matHasGlowClone=[&]()->bool{
              if(emMapPropId==0||!api.getMaterialTexture)return false;
              try{return IsSyntheticGlowTexture(SafeGetMaterialTexture(matPtr,emMapPropId));}
              catch(...){return false;}
            }();
            if(firstRule.kind==Rule::Texture){
              if(api.getMaterialTexture){
                int pid=propId;
                void* a[]={&pid};
                void* origTex=RuntimeMaterials::UnwrapOriginalBaseMap(SafeGetMaterialTexture(matPtr,propId));
                if(RuntimeShapes::Alive(origTex)&&!IsSyntheticGlowTexture(origTex)){
                  sp.origTexture=Ref::Make(origTex,true);sp.hadOrigTexture=true;
                }
              }
            }else if(firstRule.kind==Rule::Keyword){
              sp.keywordName=firstRule.property;
              if(matHasGlowClone&&(firstRule.property=="_EMISSION"||firstRule.property=="_USE_EMISSION"||
                                   firstRule.property=="_EMISSION_ON"||firstRule.property=="_USEEMISSION_ON")){
                sp.origKeywordEnabled=false;
              }else if(api.keywordEnabled){
                auto kw=Ref::Make(il2cpp_string_new(firstRule.property.c_str()),false);
                void* ka[]={kw.Get()};
                sp.origKeywordEnabled=Scalar<unsigned char>(api.keywordEnabled,matPtr,ka)!=0;
              }
            }else{
              if(matHasGlowClone&&(firstRule.property=="_UseEmission"||firstRule.property=="_EmissionBrightness"||firstRule.property=="_EmissionColor")){
                sp.origValues={0.f,0.f,0.f,0.f};
              }else{
                bool hb=false;
                sp.origValues=ReadMaterialBase(matPtr,propId,firstRule.kind,hb);
              }
            }
            if(allowCanon&&canonicalOriginals.size()<4096){
              canonicalOriginals.emplace(canonKey,sp);
            }
          }
          spIt=entry.saved.emplace(propId,std::move(sp)).first;
        }
        auto& sp=spIt->second;
        sp.activeThisPass=true;
        if(firstRule.kind==Rule::Texture&&propId==baseMapPropId)activeBaseMapMats.insert(matPtr);
        if(firstRule.kind==Rule::Texture&&propId==emMapPropId)activeEmissionMats.insert(matPtr);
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
                     texRule.texturePath.rfind("procedural:body_basemap",0)==0||
                     texRule.texturePath.rfind("procedural:body_wetmap",0)==0){
              std::string compSpec=texRule.texturePath;
              std::string origTexName;
              if(RuntimeShapes::Alive(sp.origTexture.Get())){try{origTexName=String(Call(RuntimeShapes::api.name,sp.origTexture.Get()));}catch(...){}}
              if(compSpec.rfind("procedural:body_basemap",0)==0){
                const std::string matLow=EiemGlobalMaterials::LowerAscii(baseMatName);
                const std::string texLow=EiemGlobalMaterials::LowerAscii(origTexName);
                const bool isSecondary=(matLow.find("_lod_")!=std::string::npos||matLow.find("lod_")!=std::string::npos||
                                        texLow.find("_fx")!=std::string::npos||texLow.find("_lod")!=std::string::npos||
                                        texLow.find("crotchanus")!=std::string::npos||texLow.find("crotchinner")!=std::string::npos);
                if(isSecondary&&!RuntimeMaterials::IsFaceOverlayCached(sp.origTexture.Get(),compSpec))compSpec+="&lod=1";
              }
              static std::unordered_map<void*,unsigned> compNullRetries;
              static uint64_t compRetryRev=~uint64_t(0);
              const uint64_t curRetryRev=materialOverrideRevision^(revision<<1);
              if(compRetryRev!=curRetryRev){compRetryRev=curRetryRev;compNullRetries.clear();}
              if(!RuntimeShapes::Alive(sp.origTexture.Get()))continue;
              const bool wasCached=RuntimeMaterials::IsFaceOverlayCached(sp.origTexture.Get(),compSpec);
              if(!wasCached){
                auto rit=compNullRetries.find(matPtr);
                if(rit!=compNullRetries.end()&&rit->second>=26)continue;
                if(newCompositesThisFrame>=1){
                  deferredComposites=true;
                  continue;
                }
              }
              void* compTex=RuntimeMaterials::CompositeFaceOverlayOnBaseMap(sp.origTexture.Get(),compSpec);
              if(compTex&&RuntimeShapes::Alive(compTex)){
                compNullRetries.erase(matPtr);
                if(!wasCached)++newCompositesThisFrame;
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
              }else if(!wasCached){
                auto& rc=compNullRetries[matPtr];
                if(rc<26){++rc;waitingMipComposites=true;}
              }
            }else{
              const bool isGlowTex=(texRule.texturePath.rfind("procedural:glow_tattoo",0)==0);
              const bool wasGlowCached=!isGlowTex||RuntimeMaterials::IsDissolveTextureCached(texRule.texturePath);
              if(isGlowTex&&!wasGlowCached&&newCompositesThisFrame>=1){
                deferredComposites=true;
                continue;
              }
              if(const auto* lease=RuntimeMaterials::RequestDissolveTexture(texRule.texturePath)){
                if(isGlowTex&&!wasGlowCached)++newCompositesThisFrame;
                if(lease->source.Get()&&RuntimeShapes::Alive(lease->source.Get())){
                  int pid=propId;
                  void* ta[]={&pid,lease->source.Get()};
                  Call(api.texture,matPtr,ta);
                  if(isGlowTex){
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

    if(deferredComposites){dirty=true;nextDirtyScan=now+50;}else if(waitingMipComposites){dirty=true;nextDirtyScan=now+200;}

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

    // Sweep ALL live materials (including Unity-cloned Material (Instance) parts) that are no longer
    // targeted by a _BaseMap rule but still hold a composited overlay texture, and unwrap them immediately.
    if(baseMapPropId!=0&&api.getMaterialTexture&&api.texture&&!RuntimeMaterials::compositeToTrueOrig.empty()){
      size_t unwrappedClones=0;
      for(const auto& [matPtr,visit]:uniqueMats){
        if(activeBaseMapMats.count(matPtr)||!RuntimeShapes::Alive(matPtr))continue;
        try{
          int bid=baseMapPropId;
          void* ga[]={&bid};
          void* curTex=SafeGetMaterialTexture(matPtr,bid);
          if(curTex&&RuntimeMaterials::IsCompositedBaseMap(curTex)){
            void* trueOrig=RuntimeMaterials::UnwrapOriginalBaseMap(curTex);
            if(trueOrig&&RuntimeShapes::Alive(trueOrig)){
              void* sa[]={&bid,trueOrig};
              Call(api.texture,matPtr,sa);
              ++unwrappedClones;
            }
          }
        }catch(...){}
      }
      if(unwrappedClones>0){
        Log("[MATERIAL-OVERRIDE-UNWRAP-CLONE] restored=%zu",unwrappedClones);
      }
    }

    // Sweep ALL live materials that are no longer targeted by an _EmissionMap glow rule
    // but still hold our synthetic EFF_GlowTattoo texture (e.g. Unity-cloned VFXInstance materials).
    if(emMapPropId!=0&&api.getMaterialTexture&&api.texture){
      size_t clearedGlows=0;
      for(const auto& [matPtr,visit]:uniqueMats){
        if(activeEmissionMats.count(matPtr)||!RuntimeShapes::Alive(matPtr))continue;
        try{
          int eid=emMapPropId;
          void* ga[]={&eid};
          void* curEm=SafeGetMaterialTexture(matPtr,eid);
          if(IsSyntheticGlowTexture(curEm)){
            ForceClearGlowEmission(matPtr,emMapPropId);
            ++clearedGlows;
          }
        }catch(...){}
      }
      if(clearedGlows>0){
        Log("[MATERIAL-OVERRIDE-CLEAR-GLOW] cleared=%zu",clearedGlows);
      }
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
