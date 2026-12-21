#pragma once
// EFF-EX extension of RuntimeMaterials (TU6 / eff_runtime_surface.cpp), included right after
// eiem_entry_material_animation.h. Holds the Ins Material/Face Studio texture work: local DDS
// loading, procedural heart / glow-tattoo textures, face/body overlay compositing onto _BaseMap,
// BC7 re-encode, and the EFMI overlay bridge export.
//
// Ported from EFF-EX v0.61 (upstream v2.0.27) onto upstream v2.0.32. Upstream moved every
// Renderer property-block / material-slot hook into RendererCompositor, so this file keeps its
// own Unity binding table (RuntimeMaterials::api) and installs NO hooks of its own.
#include <wincodec.h>
#include <wrl/client.h>
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"windowscodecs.lib")
#include "eiem_face_overlay_assets.h"
#include "eiem_dds_mip_builder.h"
#include "eiem_efmi_bridge.h"
namespace Entry {
namespace RuntimeMaterials {
struct Api {void *blockClass=nullptr,*ctor=nullptr,*copy=nullptr,*clear=nullptr,*getSlot=nullptr,*getGlobal=nullptr,*empty=nullptr,*propertyId=nullptr,*has=nullptr,*hasFloat=nullptr,*hasColor=nullptr,*hasVector=nullptr,*materials=nullptr,*setFloat=nullptr,*setVector=nullptr,*setColor=nullptr,*getVector=nullptr;
 void *clone=nullptr,*sharedMaterial=nullptr,*setSharedMaterial=nullptr,*materialFloat=nullptr,*materialVector=nullptr,*materialColor=nullptr,*getMaterialFloat=nullptr,*getMaterialVector=nullptr;
 void *getMaterialColor=nullptr,*hasBlockVector=nullptr,*copyMaterial=nullptr,*arraySet=nullptr;
 void *keywordOn=nullptr,*keywordOff=nullptr,*keywordEnabled=nullptr,*keywordIndex=nullptr,*keywordCount=nullptr;
 void *shadowMode=nullptr,*texture=nullptr,*getMaterialTexture=nullptr;
 void *blockTexture=nullptr,*rendererBounds=nullptr;
 void *shaderPropCount=nullptr,*shaderPropName=nullptr,*shaderPropType=nullptr,*shaderPropRange=nullptr;
 void *textureClass=nullptr,*textureCtor=nullptr,*textureCtor6=nullptr,*textureRaw=nullptr,*textureApply=nullptr;
 void *textureFilter=nullptr,*textureWrap=nullptr,*textureAniso=nullptr,*textureName=nullptr,*objectDestroy=nullptr,*objectHideFlags=nullptr,*objectGetHideFlags=nullptr;
 int(*shaderPropCountIcall)(void*)=nullptr;
 void*(*shaderPropNameIcall)(void*,int)=nullptr;
 int(*shaderPropTypeIcall)(void*,int)=nullptr;
 void(*shaderPropRangeIcall)(void*,int,std::array<float,2>*)=nullptr;
 void*(*materialPropNamesIcall)(void*,int)=nullptr;
 float(*getMaterialFloatIcall)(void*,int)=nullptr;
 void(*getMaterialColorIcall)(void*,int,std::array<float,4>*)=nullptr;
 void(*getMaterialVectorIcall)(void*,int,std::array<float,4>*)=nullptr;
 void *setActive=nullptr,*getLayer=nullptr,*setLayer=nullptr;
 void *getHideFlags=nullptr,*setHideFlags=nullptr;
 bool(*emptyIcall)(void*)=nullptr;
 bool(*hasBlockVectorIcall)(void*,int)=nullptr;
 bool ready=false;};
inline Api api;

Ref CreateLocalDdsTexture(const std::string& absPath){
 if(!api.textureClass||!(api.textureCtor6||api.textureCtor)||!api.textureRaw||!api.textureApply)return {};
 try{
  const auto filePath=std::filesystem::u8path(absPath);
  std::ifstream in(filePath,std::ios::binary|std::ios::ate);
  if(!in)return {};
  const auto fileSize=in.tellg();
  if(fileSize<128||fileSize>(128LL<<20))return {};
  EiemNativeInput::Bytes raw(static_cast<size_t>(fileSize));
  in.seekg(0,std::ios::beg);
  if(!in.read(reinterpret_cast<char*>(raw.data()),fileSize))return {};
  auto layout=EiemDdsTexture::ParseAny(raw,raw.size());
  const auto maxSize=settings.Get().modTextureMaxSize;
  if(maxSize)layout=EiemDdsTexture::LimitSizeAny(layout,maxSize);
  auto tex=Ref::Make(il2cpp_object_new(api.textureClass),false);
  if(!tex.Get())return {};
  int w=int(layout.width),h=int(layout.height),fmt=int(layout.format),mips=int(layout.mips);
  unsigned char linear=layout.linear?1:0,uninit=1;
  if(api.textureCtor6){
   void* args[]={&w,&h,&fmt,&mips,&linear,&uninit};
   Call(api.textureCtor6,tex.Get(),args);
  }else{
   void* args[]={&w,&h,&fmt,&mips,&linear};
   Call(api.textureCtor,tex.Get(),args);
  }
  if(api.textureName){
   auto name=Ref::Make(il2cpp_string_new(filePath.filename().u8string().c_str()),false);
   void* args[]={name.Get()};
   Call(api.textureName,tex.Get(),args);
  }
  void* ptr=const_cast<unsigned char*>(raw.data()+layout.offset);
  int sz=int(layout.bytes);
  void* loadArgs[]={&ptr,&sz};
  Call(api.textureRaw,tex.Get(),loadArgs);
  if(api.textureFilter){int f=1;void* a[]={&f};Call(api.textureFilter,tex.Get(),a);}
  if(api.textureWrap){int wr=0;void* a[]={&wr};Call(api.textureWrap,tex.Get(),a);}
  unsigned char recalc=0,discardCpu=1;
  void* applyArgs[]={&recalc,&discardCpu};
  Call(api.textureApply,tex.Get(),applyArgs);
  Log("[LOCAL-DDS-TEXTURE] path=%s %ux%u fmt=%u mips=%u linear=%d",
      filePath.filename().u8string().c_str(),layout.width,layout.height,layout.format,layout.mips,int(layout.linear));
  return tex;
 }catch(const std::exception& error){
  Log("[LOCAL-DDS-TEXTURE-GAP] path=%s reason=%s",absPath.c_str(),error.what());
  return {};
 }
}
Ref CreateProceduralHeartMatcapTexture(){
 if(!api.textureClass||!(api.textureCtor6||api.textureCtor)||!api.textureRaw||!api.textureApply)return {};
 try{
  constexpr int kSize=128;
  std::vector<unsigned char> rgba(size_t(kSize)*size_t(kSize)*4,0);
  for(int py=0;py<kSize;++py){
   for(int px=0;px<kSize;++px){
    // Flip V vertically so the heart is upright (two lobes at TOP, sharp point at BOTTOM) in HGRP/CharacterNPR_Eye MatCap!
    const float u=(float(px)+0.5f)/float(kSize)*2.f-1.f;
    const float v=(float(py)+0.5f)/float(kSize)*2.f-1.f;
    const float x=u/0.30f;
    const float y=-(v+0.02f)/0.30f;
    // Classic anime heart curve with crisp cleft & pointed bottom (tight AA edge, no hazy bloom blob)
    const float a=x*x+y*y-1.f;
    const float f=a*a*a-x*x*y*y*y;
    const float gx=6.f*x*a*a-2.f*x*y*y*y;
    const float gy=6.f*y*a*a-3.f*x*x*y*y;
    const float grad=std::sqrt(gx*gx+gy*gy)+1e-4f;
    const float sd=f/grad; // <0 inside heart, >0 outside
    float alpha=0.f,core=0.f;
    if(sd<0.f){
     alpha=std::clamp(-sd/0.05f,0.f,1.f);
     core=std::clamp(-sd/0.45f,0.f,1.f);
    }else if(sd<0.045f){
     const float t=1.f-sd/0.045f;
     alpha=t*t*0.35f;
    }
    if(alpha>0.002f){
     // Crisp rose-magenta rim with softer pastel pink center (avoids HDR bloom washout so heart stays embedded & sharp!)
     const float r=std::clamp((0.88f+0.12f*core)*alpha,0.f,1.f);
     const float g=std::clamp((0.18f+0.42f*core)*alpha,0.f,1.f);
     const float b=std::clamp((0.52f+0.34f*core)*alpha,0.f,1.f);
     const size_t idx=(size_t(py)*size_t(kSize)+size_t(px))*4;
     rgba[idx+0]=static_cast<unsigned char>(std::lround(r*255.f));
     rgba[idx+1]=static_cast<unsigned char>(std::lround(g*255.f));
     rgba[idx+2]=static_cast<unsigned char>(std::lround(b*255.f));
     rgba[idx+3]=static_cast<unsigned char>(std::lround(std::clamp(alpha,0.f,1.f)*255.f));
    }
   }
  }
  auto tex=Ref::Make(il2cpp_object_new(api.textureClass),false);
  if(!tex.Get())return {};
  int w=kSize,h=kSize,fmt=4,mips=1;
  unsigned char linear=0,uninit=1;
  if(api.textureCtor6){
   void* args[]={&w,&h,&fmt,&mips,&linear,&uninit};
   Call(api.textureCtor6,tex.Get(),args);
  }else{
   void* args[]={&w,&h,&fmt,&mips,&linear};
   Call(api.textureCtor,tex.Get(),args);
  }
  if(api.textureName){
   auto name=Ref::Make(il2cpp_string_new("EFF_HeartMatcap"),false);
   void* args[]={name.Get()};
   Call(api.textureName,tex.Get(),args);
  }
  void* ptr=rgba.data();
  int sz=int(rgba.size());
  void* loadArgs[]={&ptr,&sz};
  Call(api.textureRaw,tex.Get(),loadArgs);
  if(api.textureFilter){int flt=1;void* a[]={&flt};Call(api.textureFilter,tex.Get(),a);}
  if(api.textureWrap){int wr=1;void* a[]={&wr};Call(api.textureWrap,tex.Get(),a);}
  unsigned char recalc=0,discardCpu=1;
  void* applyArgs[]={&recalc,&discardCpu};
  Call(api.textureApply,tex.Get(),applyArgs);
  Log("[PROCEDURAL-TEXTURE] name=EFF_HeartMatcap 128x128 RGBA32");
  return tex;
 }catch(const std::exception& error){
  Log("[PROCEDURAL-TEXTURE-GAP] name=EFF_HeartMatcap reason=%s",error.what());
  return {};
 }
}
// 256x256 UV-locked Heart-Eye texture for HGRP/CharacterNPR_Eye (_EmissionMap).
// Matches Endfield's universal 512x512 eye UV layout (iris centered at 0.50, 0.50;
// v=0.24 pointy tip, v=0.74 two plump lobes) so the heart NEVER drifts on side angles!
Ref CreateProceduralHeartUvTexture(){
 if(!api.textureClass||!(api.textureCtor6||api.textureCtor)||!api.textureRaw||!api.textureApply)return {};
 try{
  constexpr int kSize=256;
  std::vector<unsigned char> rgba(size_t(kSize)*size_t(kSize)*4,0);
  for(int py=0;py<kSize;++py){
   for(int px=0;px<kSize;++px){
    const float u=(float(px)+0.5f)/float(kSize)*2.f-1.f;
    const float v=(float(py)+0.5f)/float(kSize)*2.f-1.f;
    // Scale ~0.40 in [-1,1] => spans ~[0.28..0.72] in [0,1] UV, sitting right inside the iris pupil!
    const float x=u/0.38f;
    const float y=(v-0.02f)/0.38f;
    const float a=x*x+y*y-1.f;
    const float f=a*a*a-x*x*y*y*y;
    const float gx=6.f*x*a*a-2.f*x*y*y*y;
    const float gy=6.f*y*a*a-3.f*x*x*y*y;
    const float grad=std::sqrt(gx*gx+gy*gy)+1e-4f;
    const float sd=f/grad; // <0 inside heart
    if(sd<0.025f){
     const float alpha=std::clamp((0.025f-sd)/0.045f,0.f,1.f);
     const float depth=std::clamp(-sd/0.55f,0.f,1.f);
     // Rich 3D anime pillow-shaded heart: deep rose rim -> vivid pink mid -> soft pastel-white core
     const float core=std::pow(depth,0.75f);
     const float r=std::clamp((0.78f+0.22f*core)*alpha,0.f,1.f);
     const float g=std::clamp((0.14f+0.72f*core*core)*alpha,0.f,1.f);
     const float b=std::clamp((0.40f+0.52f*core)*alpha,0.f,1.f);
     const size_t idx=(size_t(py)*size_t(kSize)+size_t(px))*4;
     rgba[idx+0]=static_cast<unsigned char>(std::lround(r*255.f));
     rgba[idx+1]=static_cast<unsigned char>(std::lround(g*255.f));
     rgba[idx+2]=static_cast<unsigned char>(std::lround(b*255.f));
     rgba[idx+3]=static_cast<unsigned char>(std::lround(alpha*255.f));
    }
   }
  }
  auto tex=Ref::Make(il2cpp_object_new(api.textureClass),false);
  if(!tex.Get())return {};
  int w=kSize,h=kSize,fmt=4,mips=1;
  unsigned char linear=0,uninit=1;
  if(api.textureCtor6){
   void* args[]={&w,&h,&fmt,&mips,&linear,&uninit};
   Call(api.textureCtor6,tex.Get(),args);
  }else{
   void* args[]={&w,&h,&fmt,&mips,&linear};
   Call(api.textureCtor,tex.Get(),args);
  }
  if(api.textureName){
   auto name=Ref::Make(il2cpp_string_new("EFF_HeartEyeUV"),false);
   void* args[]={name.Get()};
   Call(api.textureName,tex.Get(),args);
  }
  void* ptr=rgba.data();
  int sz=int(rgba.size());
  void* loadArgs[]={&ptr,&sz};
  Call(api.textureRaw,tex.Get(),loadArgs);
  if(api.textureFilter){int flt=1;void* a[]={&flt};Call(api.textureFilter,tex.Get(),a);}
  if(api.textureWrap){int wr=1;void* a[]={&wr};Call(api.textureWrap,tex.Get(),a);}
  unsigned char recalc=0,discardCpu=1;
  void* applyArgs[]={&recalc,&discardCpu};
  Call(api.textureApply,tex.Get(),applyArgs);
  Log("[PROCEDURAL-TEXTURE] name=EFF_HeartEyeUV 256x256 RGBA32");
  return tex;
 }catch(const std::exception& error){
  Log("[PROCEDURAL-TEXTURE-GAP] name=EFF_HeartEyeUV reason=%s",error.what());
  return {};
 }
}

// 512x512 neon-magenta test emblem on pure black (0,0,0,0) for Step 1 native _EmissionMap / Bloom probe.
Ref CreateProceduralGlowTestTexture(){
 if(!api.textureClass||!(api.textureCtor6||api.textureCtor)||!api.textureRaw||!api.textureApply)return {};
 try{
  constexpr int kSize=512;
  std::vector<unsigned char> rgba(size_t(kSize)*size_t(kSize)*4,0);
  for(int py=0;py<kSize;++py){
   for(int px=0;px<kSize;++px){
    const float u=(float(px)+0.5f)/float(kSize);
    const float v=(float(py)+0.5f)/float(kSize);
    // Repeat a 4x4 grid of glowing neon diamonds across the full UV sheet so any body UV patch shows emission clearly
    const float gx=std::fmod(u*4.f,1.f)*2.f-1.f;
    const float gy=std::fmod(v*4.f,1.f)*2.f-1.f;
    const float d=std::fabs(gx)+std::fabs(gy);
    const float ring=std::fabs(d-0.42f);
    float mask=0.f;
    float core=0.f;
    if(ring<0.10f){
     mask=std::clamp((0.10f-ring)/0.06f,0.f,1.f);
     core=std::clamp((0.045f-ring)/0.045f,0.f,1.f);
    }else if(d<0.18f){
     mask=std::clamp((0.18f-d)/0.06f,0.f,1.f);
     core=std::clamp((0.12f-d)/0.12f,0.f,1.f);
    }
    if(mask>1e-3f){
     const float r=std::clamp((0.95f+0.05f*core)*mask,0.f,1.f);
     const float g=std::clamp((0.15f+0.80f*core)*mask,0.f,1.f);
     const float b=std::clamp((0.85f+0.15f*core)*mask,0.f,1.f);
     const size_t idx=(size_t(py)*size_t(kSize)+size_t(px))*4;
     rgba[idx+0]=static_cast<unsigned char>(std::lround(r*255.f));
     rgba[idx+1]=static_cast<unsigned char>(std::lround(g*255.f));
     rgba[idx+2]=static_cast<unsigned char>(std::lround(b*255.f));
     rgba[idx+3]=static_cast<unsigned char>(std::lround(mask*255.f));
    }
   }
  }
  auto tex=Ref::Make(il2cpp_object_new(api.textureClass),false);
  if(!tex.Get())return {};
  int w=kSize,h=kSize,fmt=4,mips=1;
  unsigned char linear=0,uninit=1;
  if(api.textureCtor6){
   void* args[]={&w,&h,&fmt,&mips,&linear,&uninit};
   Call(api.textureCtor6,tex.Get(),args);
  }else{
   void* args[]={&w,&h,&fmt,&mips,&linear};
   Call(api.textureCtor,tex.Get(),args);
  }
  if(api.textureName){
   auto name=Ref::Make(il2cpp_string_new("EFF_GlowTest"),false);
   void* args[]={name.Get()};
   Call(api.textureName,tex.Get(),args);
  }
  void* ptr=rgba.data();
  int sz=int(rgba.size());
  void* loadArgs[]={&ptr,&sz};
  Call(api.textureRaw,tex.Get(),loadArgs);
  if(api.textureFilter){int flt=1;void* a[]={&flt};Call(api.textureFilter,tex.Get(),a);}
  if(api.textureWrap){int wr=0;void* a[]={&wr};Call(api.textureWrap,tex.Get(),a);}
  unsigned char recalc=0,discardCpu=1;
  void* applyArgs[]={&recalc,&discardCpu};
  Call(api.textureApply,tex.Get(),applyArgs);
  Log("[PROCEDURAL-TEXTURE] name=EFF_GlowTest 512x512 RGBA32");
  return tex;
 }catch(const std::exception& error){
  Log("[PROCEDURAL-TEXTURE-GAP] name=EFF_GlowTest reason=%s",error.what());
  return {};
 }
}

// Cached conditioned source tattoo with premultiplied-alpha mipmap pyramid for crisp, alias-free sampling at any scale.
struct GlowMipLevel {
  int w=0,h=0;
  std::vector<unsigned char> pmRgba;
};
struct CachedGlowSource {
  int w=0,h=0;
  std::vector<unsigned char> rgba;
  std::vector<GlowMipLevel> mips;
};
inline void BuildGlowMipPyramid(CachedGlowSource& src){
  src.mips.clear();
  if(src.w<=0||src.h<=0||src.rgba.size()<size_t(src.w)*size_t(src.h)*4)return;
  GlowMipLevel lvl0;
  lvl0.w=src.w;lvl0.h=src.h;
  lvl0.pmRgba.resize(size_t(src.w)*size_t(src.h)*4);
  const size_t n0=size_t(src.w)*size_t(src.h);
  for(size_t i=0;i<n0;++i){
    const unsigned a=src.rgba[i*4+3];
    lvl0.pmRgba[i*4+0]=static_cast<unsigned char>((unsigned(src.rgba[i*4+0])*a+127u)/255u);
    lvl0.pmRgba[i*4+1]=static_cast<unsigned char>((unsigned(src.rgba[i*4+1])*a+127u)/255u);
    lvl0.pmRgba[i*4+2]=static_cast<unsigned char>((unsigned(src.rgba[i*4+2])*a+127u)/255u);
    lvl0.pmRgba[i*4+3]=static_cast<unsigned char>(a);
  }
  src.mips.push_back(std::move(lvl0));
  while(src.mips.back().w>32&&src.mips.back().h>32){
    const auto& prev=src.mips.back();
    GlowMipLevel next;
    next.w=std::max(1,prev.w/2);
    next.h=std::max(1,prev.h/2);
    next.pmRgba.resize(size_t(next.w)*size_t(next.h)*4,0);
    for(int y=0;y<next.h;++y){
      const int sy0=y*2,sy1=std::min(prev.h-1,sy0+1);
      for(int x=0;x<next.w;++x){
        const int sx0=x*2,sx1=std::min(prev.w-1,sx0+1);
        const size_t o00=(size_t(sy0)*size_t(prev.w)+size_t(sx0))*4;
        const size_t o10=(size_t(sy0)*size_t(prev.w)+size_t(sx1))*4;
        const size_t o01=(size_t(sy1)*size_t(prev.w)+size_t(sx0))*4;
        const size_t o11=(size_t(sy1)*size_t(prev.w)+size_t(sx1))*4;
        const size_t di=(size_t(y)*size_t(next.w)+size_t(x))*4;
        for(int ch=0;ch<4;++ch){
          next.pmRgba[di+ch]=static_cast<unsigned char>((unsigned(prev.pmRgba[o00+ch])+unsigned(prev.pmRgba[o10+ch])+unsigned(prev.pmRgba[o01+ch])+unsigned(prev.pmRgba[o11+ch])+2u)/4u);
        }
      }
    }
    src.mips.push_back(std::move(next));
  }
}
std::unordered_map<std::string,CachedGlowSource> glowSourceCache;

inline std::filesystem::path ResolveGlowTemplatePath(int pat){
  const std::string fname=std::to_string(pat)+".png";
  std::error_code ec;
  if(!RuntimeControls::panel.globalMaterials.configPath.empty()){
    auto p1=RuntimeControls::panel.globalMaterials.configPath.parent_path()/"glow_tattoos"/fname;
    if(std::filesystem::exists(p1,ec))return p1;
  }
  // Templates ship in plugin/glow_tattoos/ (developer-machine fallback paths removed).
  return {};
}

// Port of efmi-glow-tattoo-builder condition_tattoo_rgba (B2 Neon-Tube White-Hot Core + Dark-Ink Orchid Carrier).
inline void ApplyB2NeonCoreConditioning(std::vector<unsigned char>& rgba,int w,int h){
  if(w<=0||h<=0||rgba.size()<size_t(w)*size_t(h)*4)return;
  const size_t N=size_t(w)*size_t(h);
  std::vector<float> aBuf(N,0.f);
  for(size_t i=0;i<N;++i)aBuf[i]=float(rgba[i*4+3])/255.f;

  // Smooth O(N) separable dual-radius box blur for interior core depth (eliminates 8-point sparse-ring ghost streaks!)
  const int maxDim=std::max(w,h);
  const int r1=std::max(2,int(std::lround(float(maxDim)/256.f)));
  const int r2=std::max(4,int(std::lround(float(maxDim)/96.f)));
  auto boxBlur=[&](const std::vector<float>& src,int rad)->std::vector<float>{
    std::vector<float> tmp(N,0.f),dst(N,0.f);
    const float invD=1.f/float(2*rad+1);
    for(int y=0;y<h;++y){
      const float* sRow=src.data()+size_t(y)*size_t(w);
      float* tRow=tmp.data()+size_t(y)*size_t(w);
      float acc=0.f;
      for(int k=-rad;k<=rad;++k)acc+=sRow[std::clamp(k,0,w-1)];
      for(int x=0;x<w;++x){
        tRow[x]=acc*invD;
        acc+=sRow[std::min(x+rad+1,w-1)]-sRow[std::max(x-rad,0)];
      }
    }
    // Row-major vertical sliding accumulator (contiguous L1 cache streaming instead of 8KB-stride column misses)
    std::vector<float> colAcc(size_t(w),0.f);
    for(int k=-rad;k<=rad;++k){
      const float* tRow=tmp.data()+size_t(std::clamp(k,0,h-1))*size_t(w);
      for(int x=0;x<w;++x)colAcc[size_t(x)]+=tRow[x];
    }
    for(int y=0;y<h;++y){
      float* dRow=dst.data()+size_t(y)*size_t(w);
      const float* addRow=tmp.data()+size_t(std::min(y+rad+1,h-1))*size_t(w);
      const float* subRow=tmp.data()+size_t(std::max(y-rad,0))*size_t(w);
      for(int x=0;x<w;++x){
        dRow[x]=colAcc[size_t(x)]*invD;
        colAcc[size_t(x)]+=addRow[x]-subRow[x];
      }
    }
    return dst;
  };
  const std::vector<float> blur1=boxBlur(aBuf,r1);
  const std::vector<float> blur2=boxBlur(boxBlur(aBuf,r2),r2);

  static float gammaLut[256];
  static bool gammaLutInit=false;
  if(!gammaLutInit){
    for(int i=0;i<256;++i)gammaLut[i]=std::pow(float(i)/255.f,2.2f);
    gammaLutInit=true;
  }

  // Exact 1:1 port of EFMI tattoo_blit_cs.hlsl shade_neon_core:
  // Deep obsidian-ink outlines (13..16/255) + true 2.2 linear gamma + white-hot (0.85) neon tube core
  constexpr float obsEdge[3]={0.16f, 0.008f, 0.22f};
  constexpr float obsCore[3]={0.34f, 0.025f, 0.42f};

  for(int y=0;y<h;++y){
    for(int x=0;x<w;++x){
      const size_t i=size_t(y)*size_t(w)+size_t(x);
      const float a=aBuf[i];
      if(a<0.10f){
        rgba[i*4+0]=rgba[i*4+1]=rgba[i*4+2]=rgba[i*4+3]=0;
        continue;
      }
      const unsigned char r8=rgba[i*4+0],g8=rgba[i*4+1],b8=rgba[i*4+2];
      float r=float(r8)/255.f;
      float g=float(g8)/255.f;
      float b=float(b8)/255.f;
      const float mx=std::max({r,g,b});
      const float mn=std::min({r,g,b});
      const bool clampGreen=(mx-mn)<0.06f&&g>std::max(r,b);
      if(clampGreen)g=std::max(r,b);

      const float cov1=blur1[i];
      const float cov2=blur2[i];
      const float core=std::clamp((cov1*0.5f+cov2*0.5f-0.52f)/0.48f,0.f,1.f);

      const float or0=obsEdge[0]*(1.f-core)+obsCore[0]*core;
      const float og0=obsEdge[1]*(1.f-core)+obsCore[1]*core;
      const float ob0=obsEdge[2]*(1.f-core)+obsCore[2]*core;
      const float oa0=0.65f*(1.f-core)+1.00f*core;

      // True linear gamma (2.2) via 256-entry exact LUT + white-hot core (0.85) + neon-tube radial gain (0.68 -> 1.22)
      const float lr=gammaLut[r8];
      const float lg=clampGreen?gammaLut[std::max(r8,b8)]:gammaLut[g8];
      const float lb=gammaLut[b8];
      const float htr=std::max(lr,0.85f);
      const float htg=std::max(lg,0.85f);
      const float htb=std::max(lb,0.85f);
      const float wHot=0.20f*core*core;
      const float gain=0.68f+0.54f*core;
      float cr=std::clamp((lr*(1.f-wHot)+htr*wHot)*gain,0.f,1.f);
      float cg=std::clamp((lg*(1.f-wHot)+htg*wHot)*gain,0.f,1.f);
      float cb=std::clamp((lb*(1.f-wHot)+htb*wHot)*gain,0.f,1.f);
      const float cmx=std::max({cr,cg,cb});
      const float cmn=std::min({cr,cg,cb});
      if(cmx>0.02f&&(cmx-cmn)<0.005f)cb=std::clamp(cb+0.006f,0.f,1.f);
      const float ca=std::clamp(0.60f+0.40f*a,0.f,1.f);

      float t=std::clamp((mx-0.08f)/(0.16f-0.08f),0.f,1.f);
      t=t*t*(3.f-2.f*t);
      const float fr=std::max(or0,or0*(1.f-t)+cr*t);
      const float fg=std::max(og0,og0*(1.f-t)+cg*t);
      const float fb=std::max(ob0,ob0*(1.f-t)+cb*t);
      const float fa=oa0*(1.f-t)+ca*t;

      rgba[i*4+0]=static_cast<unsigned char>(std::lround(std::clamp(fr,0.f,1.f)*255.f));
      rgba[i*4+1]=static_cast<unsigned char>(std::lround(std::clamp(fg,0.f,1.f)*255.f));
      rgba[i*4+2]=static_cast<unsigned char>(std::lround(std::clamp(fb,0.f,1.f)*255.f));
      rgba[i*4+3]=static_cast<unsigned char>(std::lround(std::clamp(fa,0.f,1.f)*255.f));
    }
  }
}

inline const CachedGlowSource* LoadGlowTattooSource(const std::filesystem::path& path,bool neonCore){
  if(path.empty())return nullptr;
  const std::string key=path.u8string()+(neonCore?"#nc1":"#nc0");
  if(auto it=glowSourceCache.find(key);it!=glowSourceCache.end())return &it->second;

  std::vector<unsigned char> rawRgba;
  int w=0,h=0;
  std::error_code fszEc;
  const auto fsz=std::filesystem::file_size(path,fszEc);
  if(fszEc||fsz==0||fsz>64*1024*1024)return nullptr;
  std::ifstream f(path,std::ios::binary);
  if(!f)return nullptr;
  std::vector<unsigned char> bytes(static_cast<size_t>(fsz));
  if(!f.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(fsz)))return nullptr;

  struct ComGuard{
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    ~ComGuard(){if(SUCCEEDED(hr))CoUninitialize();}
  } com;
  Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
  if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))){
    Microsoft::WRL::ComPtr<IWICStream> stream;
    Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
    UINT iw=0,ih=0;
    if(SUCCEEDED(factory->CreateStream(&stream))&&
       SUCCEEDED(stream->InitializeFromMemory(bytes.data(),DWORD(bytes.size())))&&
       SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder))&&
       SUCCEEDED(decoder->GetFrame(0,&frame))&&
       SUCCEEDED(frame->GetSize(&iw,&ih))&&iw>0&&ih>0&&iw<=4096&&ih<=4096&&
       SUCCEEDED(factory->CreateFormatConverter(&conv))&&
       SUCCEEDED(conv->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))){
      w=int(iw);h=int(ih);
      rawRgba.resize(size_t(w)*size_t(h)*4);
      if(FAILED(conv->CopyPixels(nullptr,UINT(w*4),UINT(rawRgba.size()),rawRgba.data()))){rawRgba.clear();w=h=0;}
    }
  }
  if(rawRgba.empty()||w<=0||h<=0)return nullptr;

  // Alpha-weighted downscale to max 2048px to preserve full native 2K tattoo detail on 4K emission & 4K base maps
  constexpr int kMaxSrc=2048;
  if(w>kMaxSrc||h>kMaxSrc){
    const float sc=float(kMaxSrc)/float(std::max(w,h));
    const int nw=std::max(1,int(std::lround(w*sc)));
    const int nh=std::max(1,int(std::lround(h*sc)));
    std::vector<unsigned char> dst(size_t(nw)*size_t(nh)*4,0);
    for(int ny=0;ny<nh;++ny){
      const int y0=int(std::floor(float(ny)*float(h)/float(nh)));
      const int y1=std::min(h,std::max(y0+1,int(std::ceil(float(ny+1)*float(h)/float(nh)))));
      for(int nx=0;nx<nw;++nx){
        const int x0=int(std::floor(float(nx)*float(w)/float(nw)));
        const int x1=std::min(w,std::max(x0+1,int(std::ceil(float(nx+1)*float(w)/float(nw)))));
        double sr=0,sg=0,sb=0,sa=0,sw=0;
        int cnt=0;
        for(int sy=y0;sy<y1;++sy){
          for(int sx=x0;sx<x1;++sx){
            const size_t si=(size_t(sy)*size_t(w)+size_t(sx))*4;
            const double a=double(rawRgba[si+3])/255.0;
            sr+=double(rawRgba[si+0])*a;
            sg+=double(rawRgba[si+1])*a;
            sb+=double(rawRgba[si+2])*a;
            sa+=a;
            sw+=a;
            ++cnt;
          }
        }
        const size_t di=(size_t(ny)*size_t(nw)+size_t(nx))*4;
        if(sw>1e-5&&cnt>0){
          dst[di+0]=static_cast<unsigned char>(std::clamp(std::lround(sr/sw),0L,255L));
          dst[di+1]=static_cast<unsigned char>(std::clamp(std::lround(sg/sw),0L,255L));
          dst[di+2]=static_cast<unsigned char>(std::clamp(std::lround(sb/sw),0L,255L));
          dst[di+3]=static_cast<unsigned char>(std::clamp(std::lround((sa/double(cnt))*255.0),0L,255L));
        }
      }
    }
    rawRgba.swap(dst);
    w=nw;h=nh;
  }

  if(neonCore)ApplyB2NeonCoreConditioning(rawRgba,w,h);
  if(glowSourceCache.size()>=8)glowSourceCache.clear();
  CachedGlowSource entry;
  entry.w=w;entry.h=h;entry.rgba=std::move(rawRgba);
  BuildGlowMipPyramid(entry);
  auto [it,_]=glowSourceCache.emplace(key,std::move(entry));
  return &it->second;
}

// Trilinear premultiplied-alpha mipmap pyramid sampler for tattoo sources.
// Eliminates dark/black fringe and guarantees 100% pixel coverage (zero broken/aliased fine tendrils) at any scale.
inline bool SampleGlowSourceHQ(const CachedGlowSource* src, float su, float sv,
                               float stepX, float stepY,
                               float& outPr, float& outPg, float& outPb, float& outA) noexcept {
  if (!src || src->mips.empty()) return false;
  constexpr float kInv255 = 1.f / 255.f;
  const float maxStep = std::max(stepX, stepY);
  const int maxMip = int(src->mips.size()) - 1;
  auto sampleAt = [&](float u, float v, int m0, int m1, float mFrac,
                      float& pr, float& pg, float& pb, float& pa) {
    auto sampleMipUv = [&](const GlowMipLevel& mip, float& r, float& g, float& b, float& a) {
      const int mw = mip.w, mh = mip.h;
      const unsigned char* sdata = mip.pmRgba.data();
      const float fx = std::clamp(u * float(mw) - 0.5f, 0.f, float(mw - 1));
      const float fy = std::clamp(v * float(mh) - 0.5f, 0.f, float(mh - 1));
      const int x0 = int(fx), y0 = int(fy);
      const int x1 = (x0 + 1 < mw) ? (x0 + 1) : x0;
      const int y1 = (y0 + 1 < mh) ? (y0 + 1) : y0;
      const size_t o00 = (size_t(y0) * size_t(mw) + size_t(x0)) * 4;
      const size_t o10 = (size_t(y0) * size_t(mw) + size_t(x1)) * 4;
      const size_t o01 = (size_t(y1) * size_t(mw) + size_t(x0)) * 4;
      const size_t o11 = (size_t(y1) * size_t(mw) + size_t(x1)) * 4;
      if ((sdata[o00 + 3] | sdata[o10 + 3] | sdata[o01 + 3] | sdata[o11 + 3]) == 0) {
        r = g = b = a = 0.f;
        return;
      }
      const float tx = fx - float(x0), ty = fy - float(y0);
      const float w00 = (1.f - tx) * (1.f - ty), w10 = tx * (1.f - ty);
      const float w01 = (1.f - tx) * ty, w11 = tx * ty;
      r = (sdata[o00 + 0] * w00 + sdata[o10 + 0] * w10 + sdata[o01 + 0] * w01 + sdata[o11 + 0] * w11) * kInv255;
      g = (sdata[o00 + 1] * w00 + sdata[o10 + 1] * w10 + sdata[o01 + 1] * w01 + sdata[o11 + 1] * w11) * kInv255;
      b = (sdata[o00 + 2] * w00 + sdata[o10 + 2] * w10 + sdata[o01 + 2] * w01 + sdata[o11 + 2] * w11) * kInv255;
      a = (sdata[o00 + 3] * w00 + sdata[o10 + 3] * w10 + sdata[o01 + 3] * w01 + sdata[o11 + 3] * w11) * kInv255;
    };
    float r0, g0, b0, a0;
    sampleMipUv(src->mips[size_t(m0)], r0, g0, b0, a0);
    if (mFrac <= 1e-3f) {
      pr = r0; pg = g0; pb = b0; pa = a0;
      return;
    }
    float r1, g1, b1, a1;
    sampleMipUv(src->mips[size_t(m1)], r1, g1, b1, a1);
    const float iw = 1.f - mFrac;
    pr = r0 * iw + r1 * mFrac;
    pg = g0 * iw + g1 * mFrac;
    pb = b0 * iw + b1 * mFrac;
    pa = a0 * iw + a1 * mFrac;
  };

  if (maxStep > 1.35f) {
    // 2x2 rotated-grid supersampling at ~1.65 mip levels sharper than single-tap box mip:
    // eliminates cascaded box-blur mush on dense filigree while staying alias-free.
    const float mipF = std::max(0.f, std::log2(maxStep * 0.5f) - 0.65f);
    const int m0 = std::clamp(int(std::floor(mipF)), 0, maxMip);
    const int m1 = std::min(m0 + 1, maxMip);
    const float mFrac = (m1 > m0) ? std::clamp(mipF - float(m0), 0.f, 1.f) : 0.f;
    const float du = stepX / float(std::max(1, src->w));
    const float dv = stepY / float(std::max(1, src->h));
    static constexpr float kOff[4][2] = {
      { -0.18f, -0.32f }, {  0.32f, -0.18f },
      { -0.32f,  0.18f }, {  0.18f,  0.32f }
    };
    float sr = 0.f, sg = 0.f, sb = 0.f, sa = 0.f;
    for (int t = 0; t < 4; ++t) {
      const float tu = su + kOff[t][0] * du;
      const float tv = sv + kOff[t][1] * dv;
      if (tu < 0.f || tu > 1.f || tv < 0.f || tv > 1.f) continue;
      float r, g, b, a;
      sampleAt(tu, tv, m0, m1, mFrac, r, g, b, a);
      sr += r; sg += g; sb += b; sa += a;
    }
    outPr = sr * 0.25f; outPg = sg * 0.25f; outPb = sb * 0.25f; outA = sa * 0.25f;
    return outA > 1e-3f;
  }

  const float mipF = (maxStep > 1.0f) ? std::max(0.f, std::log2(maxStep) - 0.55f) : 0.f;
  const int m0 = std::clamp(int(std::floor(mipF)), 0, maxMip);
  const int m1 = std::min(m0 + 1, maxMip);
  const float mFrac = (m1 > m0) ? std::clamp(mipF - float(m0), 0.f, 1.f) : 0.f;
  sampleAt(su, sv, m0, m1, mFrac, outPr, outPg, outPb, outA);
  return outA > 1e-3f;
}

struct Cached3DBellyMap {
  uint64_t stamp = 0;
  int w = 0, h = 0;
  int minX = 0, maxX = -1, minY = 0, maxY = -1;
  float uvPerR = 0.08f;
  std::vector<int16_t> data; // interleaved (bx, by) quantized * 4000, -32768 = invalid
};
inline std::unordered_map<std::string, Cached3DBellyMap> gBellyMap3DCache;

inline const Cached3DBellyMap* Load3DBellyMap(const std::string& pathUtf8) noexcept {
  if (pathUtf8.empty()) return nullptr;
  try {
    int wl = MultiByteToWideChar(CP_UTF8, 0, pathUtf8.c_str(), int(pathUtf8.size()), nullptr, 0);
    if (wl <= 0) return nullptr;
    std::wstring wp(size_t(wl), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, pathUtf8.c_str(), int(pathUtf8.size()), wp.data(), wl);
    std::filesystem::path fpath(wp);
    std::error_code ec;
    if (!std::filesystem::is_regular_file(fpath, ec)) return nullptr;
    const auto fsz = std::filesystem::file_size(fpath, ec);
    const auto fwt = std::filesystem::last_write_time(fpath, ec);
    if (ec || fsz < 32) return nullptr;
    const uint64_t stamp = uint64_t(fsz) ^ (uint64_t(fwt.time_since_epoch().count()) * 1315423911ULL);
    if (auto it = gBellyMap3DCache.find(pathUtf8); it != gBellyMap3DCache.end() && it->second.stamp == stamp) {
      return &it->second;
    }
    std::ifstream in(fpath, std::ios::binary);
    if (!in) return nullptr;
    struct Header {
      uint32_t magic;
      uint32_t w, h;
      int32_t minX, maxX, minY, maxY;
      float uvPerR;
    } hdr{};
    if (!in.read(reinterpret_cast<char*>(&hdr), sizeof(hdr))) return nullptr;
    if (hdr.magic != 0x33544245u || hdr.w == 0 || hdr.h == 0 || hdr.w > 2048 || hdr.h > 2048) return nullptr;
    const size_t nShorts = size_t(hdr.w) * size_t(hdr.h) * 2;
    if (fsz < sizeof(hdr) + nShorts * sizeof(int16_t)) return nullptr;
    Cached3DBellyMap m;
    m.stamp = stamp;
    m.w = int(hdr.w);
    m.h = int(hdr.h);
    m.minX = std::clamp(int(hdr.minX), 0, m.w - 1);
    m.maxX = std::clamp(int(hdr.maxX), 0, m.w - 1);
    m.minY = std::clamp(int(hdr.minY), 0, m.h - 1);
    m.maxY = std::clamp(int(hdr.maxY), 0, m.h - 1);
    m.uvPerR = std::clamp(hdr.uvPerR, 0.01f, 0.50f);
    m.data.resize(nShorts);
    if (!in.read(reinterpret_cast<char*>(m.data.data()), std::streamsize(nShorts * sizeof(int16_t)))) return nullptr;
    if (gBellyMap3DCache.size() >= 8) gBellyMap3DCache.clear();
    auto& slot = gBellyMap3DCache[pathUtf8];
    slot = std::move(m);
    return &slot;
  } catch (...) {
    return nullptr;
  }
}

inline bool Sample3DBellyCoord(const Cached3DBellyMap* m, float u, float v, float& outBx, float& outBy,
                               float* outGradX = nullptr, float* outGradY = nullptr) noexcept {
  const float fx = std::clamp(u * float(m->w) - 0.5f, 0.f, float(m->w - 1));
  const float fy = std::clamp(v * float(m->h) - 0.5f, 0.f, float(m->h - 1));
  const int x0 = int(fx), y0 = int(fy);
  const int x1 = (x0 + 1 < m->w) ? (x0 + 1) : x0;
  const int y1 = (y0 + 1 < m->h) ? (y0 + 1) : y0;
  const float tx = fx - float(x0), ty = fy - float(y0);
  const float ws[4] = {(1.f - tx) * (1.f - ty), tx * (1.f - ty), (1.f - tx) * ty, tx * ty};
  const size_t idx[4] = {
      (size_t(y0) * size_t(m->w) + size_t(x0)) * 2,
      (size_t(y0) * size_t(m->w) + size_t(x1)) * 2,
      (size_t(y1) * size_t(m->w) + size_t(x0)) * 2,
      (size_t(y1) * size_t(m->w) + size_t(x1)) * 2};
  constexpr int16_t kInv = -32768;
  constexpr float kInvQ = 1.f / 4000.f;
  float bx[4], by[4];
  bool ok[4];
  int bestK = -1;
  float bestW = -1.f;
  for (int k = 0; k < 4; ++k) {
    const int16_t qx = m->data[idx[k]];
    const int16_t qy = m->data[idx[k] + 1];
    ok[k] = (qx != kInv && qy != kInv);
    if (ok[k]) {
      bx[k] = float(qx) * kInvQ;
      by[k] = float(qy) * kInvQ;
      if (ws[k] > bestW) { bestW = ws[k]; bestK = k; }
    }
  }
  if (bestK < 0) return false;
  // Blend only corners belonging to the same continuous 3D patch (guard against UV island jumps)
  float sumW = 0.f, sumX = 0.f, sumY = 0.f;
  const float rx = bx[bestK], ry = by[bestK];
  for (int k = 0; k < 4; ++k) {
    if (!ok[k]) continue;
    if (std::fabs(bx[k] - rx) > 0.35f || std::fabs(by[k] - ry) > 0.35f) continue;
    sumW += ws[k];
    sumX += bx[k] * ws[k];
    sumY += by[k] * ws[k];
  }
  if (sumW <= 1e-5f) {
    outBx = rx; outBy = ry;
  } else {
    outBx = sumX / sumW; outBy = sumY / sumW;
  }
  if (outGradX || outGradY) {
    bool allContinuous = true;
    for (int k = 0; k < 4; ++k) {
      if (!ok[k] || std::fabs(bx[k] - rx) > 0.35f || std::fabs(by[k] - ry) > 0.35f) { allContinuous = false; break; }
    }
    if (allContinuous) {
      const float dbxX = (bx[1] - bx[0]) * (1.f - ty) + (bx[3] - bx[2]) * ty;
      const float dbyX = (by[1] - by[0]) * (1.f - ty) + (by[3] - by[2]) * ty;
      const float dbxY = (bx[2] - bx[0]) * (1.f - tx) + (bx[3] - bx[1]) * tx;
      const float dbyY = (by[2] - by[0]) * (1.f - tx) + (by[3] - by[1]) * tx;
      if (outGradX) *outGradX = std::hypot(dbxX, dbyX);
      if (outGradY) *outGradY = std::hypot(dbxY, dbyY);
    } else {
      if (outGradX) *outGradX = 0.f;
      if (outGradY) *outGradY = 0.f;
    }
  }
  return true;
}

// Pure-CPU 1024x1024 Glow Tattoo RGBA synthesizer (shared by Unity _EmissionMap & EFMI Route 2 Bridge)
inline bool SynthesizeGlowTattooCanvas(int pat, float scale, float aspect, float ox, float oy,
                                       float rotDeg, bool flipY, bool neonCore,
                                       const std::string& customTex, int kCanvas,
                                       std::vector<unsigned char>& rgba) {
  std::filesystem::path srcPath;
  if (pat > 0) {
    srcPath = ResolveGlowTemplatePath(pat);
  } else if (!customTex.empty()) {
    int wlen = MultiByteToWideChar(CP_UTF8, 0, customTex.c_str(), -1, nullptr, 0);
    if (wlen > 1) {
      std::wstring ws(size_t(wlen - 1), L'\0');
      MultiByteToWideChar(CP_UTF8, 0, customTex.c_str(), -1, ws.data(), wlen);
      srcPath = ws;
    }
  }
  const CachedGlowSource* src = LoadGlowTattooSource(srcPath, neonCore);
  if (!src) return false;

  rgba.assign(size_t(kCanvas) * size_t(kCanvas) * 4, 0);
  const float rad = rotDeg * (3.14159265358979323846f / 180.f);
  const float cosR = std::cos(-rad), sinR = std::sin(-rad);
  const float invScaleX = 1.f / (scale * aspect);
  const float invScaleY = 1.f / scale;
  const float srcAsp = float(src->w) / float(src->h);

  const float halfSpan = std::max(scale * aspect, scale) * 1.45f;
  const int minX = std::max(0, int(std::floor((0.5f + ox - halfSpan) * kCanvas)));
  const int maxX = std::min(kCanvas - 1, int(std::ceil((0.5f + ox + halfSpan) * kCanvas)));
  const int minY = std::max(0, int(std::floor((0.5f + oy - halfSpan) * kCanvas)));
  const int maxY = std::min(kCanvas - 1, int(std::ceil((0.5f + oy + halfSpan) * kCanvas)));

  for (int py = minY; py <= maxY; ++py) {
    const float v = (float(py) + 0.5f) / float(kCanvas) * 2.f - 1.f;
    const float dy = v - oy * 2.f;
    for (int px = minX; px <= maxX; ++px) {
      const float u = (float(px) + 0.5f) / float(kCanvas) * 2.f - 1.f;
      const float dx = u - ox * 2.f;
      const float rx = (dx * cosR - dy * sinR) * invScaleX;
      const float ry = (dx * sinR + dy * cosR) * invScaleY;
      const float su = 0.5f + rx * 0.5f;
      const float sv = 0.5f - (flipY ? -ry : ry) * srcAsp * 0.5f;
      if (su < 0.f || su > 1.f || sv < 0.f || sv > 1.f) continue;
      const float stepX = float(src->w) / std::max(1.f, float(kCanvas) * scale * aspect);
      const float stepY = float(src->w) / std::max(1.f, float(kCanvas) * scale);
      float pr, pg, pb, a;
      if (!SampleGlowSourceHQ(src, su, sv, stepX, stepY, pr, pg, pb, a)) continue;
      const size_t di = (size_t(py) * size_t(kCanvas) + size_t(px)) * 4;
      rgba[di + 0] = static_cast<unsigned char>(std::lround(std::clamp(pr, 0.f, 1.f) * 255.f));
      rgba[di + 1] = static_cast<unsigned char>(std::lround(std::clamp(pg, 0.f, 1.f) * 255.f));
      rgba[di + 2] = static_cast<unsigned char>(std::lround(std::clamp(pb, 0.f, 1.f) * 255.f));
      rgba[di + 3] = static_cast<unsigned char>(std::lround(std::clamp(a, 0.f, 1.f) * 255.f));
    }
  }
  return true;
}

// Fast (<0.3 ms) tight-bbox pre-scan of a 1024x1024 3D belly map so 4K/8K rasterization only visits active tattoo pixels.
inline bool ComputeTightMap3DBBox(const Cached3DBellyMap* m, int cw, int ch,
                                  float ox, float effOy, float scale, float aspect, float srcAsp,
                                  int& outMinX, int& outMaxX, int& outMinY, int& outMaxY) noexcept {
  if (!m || m->maxX < m->minX || m->maxY < m->minY || cw <= 0 || ch <= 0) return false;
  const float maxRad = std::hypot(scale * aspect, scale / std::max(0.25f, srcAsp)) + 0.25f;
  const float cx = ox * 3.0f;
  const float cy = effOy * 5.0f;
  const int16_t loQx = static_cast<int16_t>(std::clamp(int(std::floor((cx - maxRad) * 4000.f)), -32767, 32767));
  const int16_t hiQx = static_cast<int16_t>(std::clamp(int(std::ceil((cx + maxRad) * 4000.f)), -32767, 32767));
  const int16_t loQy = static_cast<int16_t>(std::clamp(int(std::floor((cy - maxRad) * 4000.f)), -32767, 32767));
  const int16_t hiQy = static_cast<int16_t>(std::clamp(int(std::ceil((cy + maxRad) * 4000.f)), -32767, 32767));
  int tMinX = m->w, tMaxX = -1, tMinY = m->h, tMaxY = -1;
  const int16_t* data = m->data.data();
  const int mw = m->w;
  for (int y = m->minY; y <= m->maxY; ++y) {
    const int16_t* row = data + size_t(y) * size_t(mw) * 2;
    for (int x = m->minX; x <= m->maxX; ++x) {
      const int16_t qx = row[size_t(x) * 2];
      if (qx == -32768 || qx < loQx || qx > hiQx) continue;
      const int16_t qy = row[size_t(x) * 2 + 1];
      if (qy == -32768 || qy < loQy || qy > hiQy) continue;
      if (x < tMinX) tMinX = x;
      if (x > tMaxX) tMaxX = x;
      if (y < tMinY) tMinY = y;
      if (y > tMaxY) tMaxY = y;
    }
  }
  if (tMaxX < tMinX || tMaxY < tMinY) {
    outMinX = 0; outMaxX = -1; outMinY = 0; outMaxY = -1;
    return true;
  }
  const int padX = std::max(2, (cw + m->w - 1) / m->w * 2);
  const int padY = std::max(2, (ch + m->h - 1) / m->h * 2);
  outMinX = std::max(0, int(std::floor(float(tMinX) / float(m->w) * float(cw))) - padX);
  outMaxX = std::min(cw - 1, int(std::ceil(float(tMaxX + 1) / float(m->w) * float(cw))) + padX);
  outMinY = std::max(0, int(std::floor(float(tMinY) / float(m->h) * float(ch))) - padY);
  outMaxY = std::min(ch - 1, int(std::ceil(float(tMaxY + 1) / float(m->h) * float(ch))) + padY);
  return true;
}

// Composite non-glowing body tattoo layer (&btat=1) onto Unity _BaseMap and/or EFMI eff_body_overlay.dds
inline void CompositeBodyTattooLayer(const std::string& spec, int cw, int ch,
                                     std::vector<unsigned char>* baseRgba,
                                     std::vector<unsigned char>* bridgeRgba,
                                     int* outDirtyRect = nullptr) noexcept {
  if (outDirtyRect) { outDirtyRect[0] = cw; outDirtyRect[1] = -1; outDirtyRect[2] = ch; outDirtyRect[3] = -1; }
  try {
    if (spec.find("btat=1") == std::string::npos || cw <= 0 || ch <= 0) return;
    auto parseP = [&](const char* key, float fallback) {
      const std::string k = std::string(key) + "=";
      size_t pos = 0;
      while ((pos = spec.find(k, pos)) != std::string::npos) {
        if (pos == 0 || spec[pos - 1] == '?' || spec[pos - 1] == '&') {
          pos += k.size();
          auto e = spec.find('&', pos);
          return EiemGlobalMaterials::ParseFloat(spec.substr(pos, e == std::string::npos ? e : e - pos), fallback);
        }
        pos += 1;
      }
      return fallback;
    };
    auto parseStr = [&](const char* key) -> std::string {
      const std::string k = std::string(key) + "=";
      size_t pos = 0;
      while ((pos = spec.find(k, pos)) != std::string::npos) {
        if (pos == 0 || spec[pos - 1] == '?' || spec[pos - 1] == '&') {
          pos += k.size();
          auto e = spec.find('&', pos);
          return spec.substr(pos, e == std::string::npos ? e : e - pos);
        }
        pos += 1;
      }
      return {};
    };
    const int pat = std::clamp(int(std::lround(parseP("bt_pat", 1.f))), 0, 11);
    const float scale = std::clamp(parseP("bt_s", 0.22f), 0.03f, 2.5f);
    const float aspect = std::clamp(parseP("bt_asp", 1.0f), 0.35f, 2.5f);
    const float ox = std::clamp(parseP("bt_ox", 0.f), -0.50f, 0.50f);
    const float oy = std::clamp(parseP("bt_oy", 0.f), -0.50f, 0.50f);
    constexpr float kTattooBaseOY = -0.325f;
    const float effOy = oy + kTattooBaseOY;
    const float rotDeg = std::clamp(parseP("bt_r", 0.f), -180.f, 180.f);
    const bool flipY = (parseP("bt_f", 0.f) > 0.5f);
    const bool useTint = (parseP("bt_ut", 0.f) > 0.5f);
    const bool glowEmitMode = (parseP("bt_em", 0.f) > 0.5f);
    const float tr = useTint ? std::clamp(parseP("bt_cr", 1.f), 0.f, 1.f) : 1.f;
    const float tg = useTint ? std::clamp(parseP("bt_cg", 1.f), 0.f, 1.f) : 1.f;
    const float tb = useTint ? std::clamp(parseP("bt_cb", 1.f), 0.f, 1.f) : 1.f;
    const std::string customTex = parseStr("bttex");
    const Cached3DBellyMap* map3d = Load3DBellyMap(parseStr("bt_3d"));
    std::filesystem::path srcPath;
    if (pat > 0) {
      srcPath = ResolveGlowTemplatePath(pat);
    } else if (!customTex.empty()) {
      int wlen = MultiByteToWideChar(CP_UTF8, 0, customTex.c_str(), -1, nullptr, 0);
      if (wlen > 1) {
        std::wstring ws(size_t(wlen - 1), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, customTex.c_str(), -1, ws.data(), wlen);
        srcPath = ws;
      }
    }
    const CachedGlowSource* src = LoadGlowTattooSource(srcPath, false);
    if (!src) return;

    const float rad = rotDeg * (3.14159265358979323846f / 180.f);
    const float cosR = std::cos(-rad), sinR = std::sin(-rad);
    const float invScaleX = 1.f / (scale * aspect);
    const float invScaleY = 1.f / scale;
    const float srcAsp = float(src->w) / float(src->h);
    const float halfSpan = std::max(scale * aspect, scale) * 1.45f;
    int minX = std::max(0, int(std::floor((0.5f + ox - halfSpan) * cw)));
    int maxX = std::min(cw - 1, int(std::ceil((0.5f + ox + halfSpan) * cw)));
    int minY = std::max(0, int(std::floor((0.5f + effOy - halfSpan) * ch)));
    int maxY = std::min(ch - 1, int(std::ceil((0.5f + effOy + halfSpan) * ch)));
    if (map3d && map3d->maxX >= map3d->minX && map3d->maxY >= map3d->minY) {
      ComputeTightMap3DBBox(map3d, cw, ch, ox, effOy, scale, aspect, srcAsp, minX, maxX, minY, maxY);
    }
    const int sw = src->w;
    const float invCw = 1.f / float(cw), invCh = 1.f / float(ch);
    const float invCw2 = 2.f * invCw, invCh2 = 2.f * invCh;
    const float effScale3D = map3d ? (map3d->uvPerR * 2.f * scale) : scale;
    const float stepX = float(sw) / std::max(1.f, float(cw) * effScale3D * aspect);
    const float stepY = float(sw) / std::max(1.f, float(ch) * effScale3D);
    constexpr float kInv255 = 1.f / 255.f;
    size_t paintedPx = 0;

    for (int y = minY; y <= maxY; ++y) {
      const float vUv = (float(y) + 0.5f) * invCh;
      const float dy2d = (float(y) + 0.5f) * invCh2 - 1.f - effOy * 2.f;
      for (int x = minX; x <= maxX; ++x) {
        float dx, dy;
        float pxStepX = stepX, pxStepY = stepY;
        if (map3d) {
          float bx, by, gx = 0.f, gy = 0.f;
          if (!Sample3DBellyCoord(map3d, (float(x) + 0.5f) * invCw, vUv, bx, by, &gx, &gy)) continue;
          dx = bx - ox * 3.0f;
          dy = by - effOy * 5.0f;
          if (gx > 1e-4f) pxStepX = 0.5f * gx * (float(map3d->w) * invCw) * float(sw) * invScaleX;
          if (gy > 1e-4f) pxStepY = 0.5f * gy * (float(map3d->h) * invCh) * float(sw) * invScaleY;
        } else {
          dx = (float(x) + 0.5f) * invCw2 - 1.f - ox * 2.f;
          dy = dy2d;
        }
        const float rx = (dx * cosR - dy * sinR) * invScaleX;
        const float ry = (dx * sinR + dy * cosR) * invScaleY;
        const float su = 0.5f + rx * 0.5f;
        const float sv = 0.5f - (flipY ? -ry : ry) * srcAsp * 0.5f;
        if (su < 0.f || su > 1.f || sv < 0.f || sv > 1.f) continue;
        float pr, pg, pb, a;
        if (!SampleGlowSourceHQ(src, su, sv, pxStepX, pxStepY, pr, pg, pb, a)) continue;
        if (glowEmitMode) {
          if (a < 0.06f) continue;
          // Smooth quadratic falloff keeps 4K undercoat strictly inside crisp 8K neon edges without harsh black wings
          a = a * a * 0.80f;
        }
        const float invA = 1.f / std::max(a, 1e-4f);
        // In Glow mode, darken _BaseMap under the tattoo to deep obsidian-orchid ink (canceling sunlit skin without black fringe)
        const float hr = glowEmitMode ? 0.07f : std::min(pr * invA * tr, 1.f);
        const float hg = glowEmitMode ? 0.015f : std::min(pg * invA * tg, 1.f);
        const float hb = glowEmitMode ? 0.10f : std::min(pb * invA * tb, 1.f);
        const size_t di = (size_t(y) * size_t(cw) + size_t(x)) * 4;
        ++paintedPx;
        if (outDirtyRect) {
          if (x < outDirtyRect[0]) outDirtyRect[0] = x;
          if (x > outDirtyRect[1]) outDirtyRect[1] = x;
          if (y < outDirtyRect[2]) outDirtyRect[2] = y;
          if (y > outDirtyRect[3]) outDirtyRect[3] = y;
        }
        if (baseRgba && di + 3 < baseRgba->size()) {
          const float ia = 1.f - a;
          (*baseRgba)[di + 0] = static_cast<unsigned char>(int((*baseRgba)[di + 0] * ia + hr * a * 255.f + 0.5f));
          (*baseRgba)[di + 1] = static_cast<unsigned char>(int((*baseRgba)[di + 1] * ia + hg * a * 255.f + 0.5f));
          (*baseRgba)[di + 2] = static_cast<unsigned char>(int((*baseRgba)[di + 2] * ia + hb * a * 255.f + 0.5f));
        }
        if (bridgeRgba && di + 3 < bridgeRgba->size()) {
          const float da = (*bridgeRgba)[di + 3] * kInv255;
          const float outA = a + da * (1.f - a);
          if (outA > 1e-4f) {
            const float invOut = 1.f / outA;
            const float dr = (*bridgeRgba)[di + 0] * kInv255;
            const float dg = (*bridgeRgba)[di + 1] * kInv255;
            const float db = (*bridgeRgba)[di + 2] * kInv255;
            (*bridgeRgba)[di + 0] = static_cast<unsigned char>(int(std::clamp((hr * a + dr * da * (1.f - a)) * invOut, 0.f, 1.f) * 255.f + 0.5f));
            (*bridgeRgba)[di + 1] = static_cast<unsigned char>(int(std::clamp((hg * a + dg * da * (1.f - a)) * invOut, 0.f, 1.f) * 255.f + 0.5f));
            (*bridgeRgba)[di + 2] = static_cast<unsigned char>(int(std::clamp((hb * a + db * da * (1.f - a)) * invOut, 0.f, 1.f) * 255.f + 0.5f));
            (*bridgeRgba)[di + 3] = static_cast<unsigned char>(int(std::clamp(outA, 0.f, 1.f) * 255.f + 0.5f));
          }
        }
      }
    }
    Log("[TATTOO-COMPOSITE] pat=%d %dx%d scale=%.3f asp=%.2f ox=%.3f oy=%.3f painted=%zu",
        pat, cw, ch, scale, aspect, ox, oy, paintedPx);
  } catch (...) {
  }
}

struct CompositeCacheHeader {
  uint32_t magic = 0x43424645u; // 'EFBC'
  uint32_t version = 1u;
  int32_t w = 0, h = 0, mips = 0;
  uint32_t linear = 0;
};

inline std::filesystem::path CompositeCacheDir() {
  static std::filesystem::path dir;
  static std::once_flag once;
  std::call_once(once, []() {
    dir = EiemDdsMipBuilder::Detail::CacheDirectory().parent_path() / L".eff_composite_cache";
  });
  return dir;
}

inline std::string CompositeCacheKeyHex(const std::string& s) {
  uint64_t h1 = 14695981039346656037ULL;
  uint64_t h2 = 0x9E3779B97F4A7C15ULL;
  for (unsigned char c : s) {
    h1 ^= c;
    h1 *= 1099511628211ULL;
    h2 ^= uint64_t(c) + (h2 << 6) + (h2 >> 2);
    h2 *= 0xBF58476D1CE4E5B9ULL;
  }
  h1 ^= h1 >> 30; h1 *= 0xBF58476D1CE4E5B9ULL; h1 ^= h1 >> 27; h1 *= 0x94D049BB133111EBULL; h1 ^= h1 >> 31;
  h2 ^= h2 >> 30; h2 *= 0x94D049BB133111EBULL; h2 ^= h2 >> 27; h2 *= 0xBF58476D1CE4E5B9ULL; h2 ^= h2 >> 31;
  char buf[40] = {};
  std::snprintf(buf, sizeof(buf), "%016llx%016llx",
                static_cast<unsigned long long>(h1),
                static_cast<unsigned long long>(h2));
  return buf;
}

inline std::string CompositeFileStampPath(const std::filesystem::path& p) noexcept {
  if (p.empty()) return {};
  try {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(p, ec) || ec) return {};
    const auto sz = std::filesystem::file_size(p, ec);
    if (ec) return {};
    const auto mt = std::filesystem::last_write_time(p, ec);
    const int64_t ticks = ec ? 0 : int64_t(mt.time_since_epoch().count());
    return std::to_string(uint64_t(sz)) + ":" + std::to_string(ticks);
  } catch (...) { return {}; }
}

inline std::string CompositeFileStampUtf8(const std::string& utf8Path) noexcept {
  if (utf8Path.empty()) return {};
  try {
    const int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8Path.c_str(), int(utf8Path.size()), nullptr, 0);
    if (wlen <= 0) return {};
    std::wstring ws(size_t(wlen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8Path.c_str(), int(utf8Path.size()), ws.data(), wlen);
    return CompositeFileStampPath(std::filesystem::path(ws));
  } catch (...) { return {}; }
}

inline bool LoadCompositeDiskCache(const std::string& keyStr, int& outW, int& outH, int& outMips,
                                   bool& outLinear, std::vector<unsigned char>& outBc7) noexcept {
  try {
    const auto path = CompositeCacheDir() / (CompositeCacheKeyHex(keyStr) + ".bc7");
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec) || ec) return false;
    const auto fsize = std::filesystem::file_size(path, ec);
    if (ec || fsize < sizeof(CompositeCacheHeader)) return false;
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    CompositeCacheHeader hdr{};
    if (!in.read(reinterpret_cast<char*>(&hdr), sizeof(hdr))) return false;
    if (hdr.magic != 0x43424645u || hdr.version != 1u ||
        hdr.w < 64 || hdr.w > 8192 || hdr.h < 64 || hdr.h > 8192 ||
        hdr.mips < 1 || hdr.mips > 12) return false;
    const size_t expected = EiemDdsTexture::MipBytes(unsigned(hdr.w), unsigned(hdr.h), unsigned(hdr.mips), 25u);
    if (expected == 0 || uint64_t(fsize) != uint64_t(sizeof(hdr)) + uint64_t(expected)) return false;
    outBc7.resize(expected);
    if (!in.read(reinterpret_cast<char*>(outBc7.data()), std::streamsize(expected))) {
      outBc7.clear();
      return false;
    }
    outW = hdr.w;
    outH = hdr.h;
    outMips = hdr.mips;
    outLinear = (hdr.linear != 0);
    return true;
  } catch (...) {
    outBc7.clear();
    return false;
  }
}

inline void SaveCompositeDiskCache(const std::string& keyStr, int w, int h, int mips,
                                   bool linear, const std::vector<unsigned char>& bc7) noexcept {
  try {
    if (w < 64 || w > 8192 || h < 64 || h > 8192 || mips < 1 || mips > 12) return;
    const size_t expected = EiemDdsTexture::MipBytes(unsigned(w), unsigned(h), unsigned(mips), 25u);
    if (expected == 0 || bc7.size() != expected) return;
    const auto dir = CompositeCacheDir();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) return;
    const auto hex = CompositeCacheKeyHex(keyStr);
    const auto finalPath = dir / (hex + ".bc7");
    const auto tmpPath = dir / (hex + ".tmp." + std::to_string(GetCurrentProcessId()));
    CompositeCacheHeader hdr{0x43424645u, 1u, int32_t(w), int32_t(h), int32_t(mips), linear ? 1u : 0u};
    {
      std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
      if (!out) return;
      out.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
      out.write(reinterpret_cast<const char*>(bc7.data()), std::streamsize(bc7.size()));
      out.flush();
      if (!out.good()) {
        out.close();
        std::filesystem::remove(tmpPath, ec);
        return;
      }
    }
    if (!MoveFileExW(tmpPath.c_str(), finalPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
      std::filesystem::remove(tmpPath, ec);
    }
  } catch (...) {}
}

inline Ref UploadRawBc7Texture(const std::vector<unsigned char>& bc7Data, int cw, int ch,
                               int activeMips, bool linear, const char* debugName,
                               int filterMode, int wrapMode) {
  if (bc7Data.empty() || !api.textureClass || !(api.textureCtor6 || api.textureCtor) ||
      !api.textureRaw || !api.textureApply) return {};
  const size_t expectedBytes = EiemDdsTexture::MipBytes(unsigned(cw), unsigned(ch), unsigned(activeMips), 25u);
  if (bc7Data.size() != expectedBytes) return {};
  auto tex = Ref::Make(il2cpp_object_new(api.textureClass), false);
  if (!tex.Get()) return {};
  int w = cw, h = ch, fmt = 25, mips = activeMips;
  unsigned char lin = linear ? 1 : 0, uninit = 1;
  if (api.textureCtor6) {
    void* args[] = { &w, &h, &fmt, &mips, &lin, &uninit };
    Call(api.textureCtor6, tex.Get(), args);
  } else {
    void* args[] = { &w, &h, &fmt, &mips, &lin };
    Call(api.textureCtor, tex.Get(), args);
  }
  if (api.textureName && debugName) {
    auto name = Ref::Make(il2cpp_string_new(debugName), false);
    void* na[] = { name.Get() };
    Call(api.textureName, tex.Get(), na);
  }
  void* ptr = const_cast<unsigned char*>(bc7Data.data());
  int sz = int(bc7Data.size());
  void* loadArgs[] = { &ptr, &sz };
  Call(api.textureRaw, tex.Get(), loadArgs);
  if (api.textureFilter) { int flt = filterMode; void* a[] = { &flt }; Call(api.textureFilter, tex.Get(), a); }
  if (api.textureWrap) { int wr = wrapMode; void* a[] = { &wr }; Call(api.textureWrap, tex.Get(), a); }
  if (api.textureAniso && activeMips > 1) { int aniso = 8; void* a[] = { &aniso }; Call(api.textureAniso, tex.Get(), a); }
  unsigned char recalc = 0, discardCpu = 1;
  void* applyArgs[] = { &recalc, &discardCpu };
  Call(api.textureApply, tex.Get(), applyArgs);
  return tex;
}

inline bool EncodeFullBc7Mips(const unsigned char* baseRgba, int cw, int ch,
                              int activeMips, bool linear, std::vector<unsigned char>& bc7Data) {
  if (!baseRgba || cw < 64 || ch < 64 || (cw & 3) != 0 || (ch & 3) != 0) return false;
  const size_t expectedBytes = EiemDdsTexture::MipBytes(unsigned(cw), unsigned(ch), unsigned(activeMips), 25u);
  bc7Data.clear();
  bc7Data.reserve(expectedBytes);
  EiemDdsMipBuilder::Detail::EncodeBc7Level(baseRgba, unsigned(cw), unsigned(ch), bc7Data);
  if (activeMips > 1) {
    std::vector<unsigned char> curBuf, nextBuf;
    const unsigned char* curPtr = baseRgba;
    unsigned curW = unsigned(cw), curH = unsigned(ch);
    for (int m = 1; m < activeMips; ++m) {
      unsigned nextW = 0, nextH = 0;
      EiemDdsMipBuilder::Detail::DownsampleRgba2x2(curPtr, curW, curH, linear, nextBuf, nextW, nextH);
      EiemDdsMipBuilder::Detail::EncodeBc7Level(nextBuf.data(), nextW, nextH, bc7Data);
      curBuf.swap(nextBuf);
      curPtr = curBuf.data();
      curW = nextW; curH = nextH;
    }
  }
  return bc7Data.size() == expectedBytes;
}

// Fills a full BC7 mip chain buffer with exact 0-error BC7 Mode 6 pure-black (0,0,0,0) blocks ({0x40, 0, ...}).
inline void FillBlackBc7Mips(std::vector<unsigned char>& bc7Data, int cw, int ch, int activeMips) {
  const size_t totalBytes = EiemDdsTexture::MipBytes(unsigned(cw), unsigned(ch), unsigned(activeMips), 25u);
  bc7Data.assign(totalBytes, 0);
  const size_t nBlocks = totalBytes / 16u;
  unsigned char* dst = bc7Data.data();
  for (size_t i = 0; i < nBlocks; ++i) dst[i * 16u] = 0x40u;
}

// Patches a block-aligned sub-rect [bx0..bx0+rw, by0..by0+rh] across all activeMips in bc7Data.
// Alignment requirement: bx0, by0, rw, rh, cw, ch are all multiples of (4 << (activeMips - 1)).
inline bool PatchBc7SubRect(std::vector<unsigned char>& bc7Data, int cw, int ch, int activeMips, bool linear,
                            const unsigned char* rectRgba, int bx0, int by0, int rw, int rh) {
  if (!rectRgba || rw <= 0 || rh <= 0 || activeMips < 1) return false;
  const int align = 4 << (activeMips - 1);
  if ((cw % align) != 0 || (ch % align) != 0 || (bx0 % align) != 0 || (by0 % align) != 0 ||
      (rw % align) != 0 || (rh % align) != 0) return false;
  if (bx0 < 0 || by0 < 0 || bx0 + rw > cw || by0 + rh > ch) return false;
  std::vector<unsigned char> curBuf, nextBuf, subBc7;
  const unsigned char* curPtr = rectRgba;
  unsigned curRw = unsigned(rw), curRh = unsigned(rh);
  size_t levelOff = 0;
  for (int m = 0; m < activeMips; ++m) {
    const unsigned lw = std::max(1u, unsigned(cw) >> m);
    const unsigned lh = std::max(1u, unsigned(ch) >> m);
    const unsigned lBx = std::max(1u, (lw + 3u) / 4u);
    const unsigned lBy = std::max(1u, (lh + 3u) / 4u);
    const unsigned sBx = curRw / 4u;
    const unsigned sBy = curRh / 4u;
    const unsigned dstBx0 = unsigned(bx0) >> (m + 2);
    const unsigned dstBy0 = unsigned(by0) >> (m + 2);
    subBc7.clear();
    EiemDdsMipBuilder::Detail::EncodeBc7Level(curPtr, curRw, curRh, subBc7);
    const size_t rowBytes = size_t(sBx) * 16u;
    for (unsigned by = 0; by < sBy; ++by) {
      std::memcpy(bc7Data.data() + levelOff + (size_t(dstBy0 + by) * lBx + dstBx0) * 16u,
                  subBc7.data() + size_t(by) * rowBytes, rowBytes);
    }
    levelOff += size_t(lBx) * lBy * 16u;
    if (m + 1 < activeMips) {
      unsigned nextW = 0, nextH = 0;
      EiemDdsMipBuilder::Detail::DownsampleRgba2x2(curPtr, curRw, curRh, linear, nextBuf, nextW, nextH);
      curBuf.swap(nextBuf);
      curPtr = curBuf.data();
      curRw = nextW; curRh = nextH;
    }
  }
  return true;
}

// 1024x1024 pure-black-background _EmissionMap synthesizer for EFF-EX native Glow Tattoo.
// Compresses an RGBA8 base image + requested mip levels into BC7 (fmt=25) and uploads into a new Texture2D.
// Reduces VRAM footprint by 4x (e.g., 21.3 MiB -> 5.3 MiB for 2K with 4 mips) while keeping PSNR > 40 dB.
// Automatically falls back to RGBA32 (fmt=4) for non-block-aligned sizes or if BC7 upload fails.
inline Ref CreateBc7OrRgbaTexture(const unsigned char* baseRgba, int cw, int ch,
                                  int reqMips, bool linear, const char* debugName,
                                  int filterMode, int wrapMode, bool* usedBc7Out = nullptr,
                                  std::vector<unsigned char>* bc7Out = nullptr) {
  if (usedBc7Out) *usedBc7Out = false;
  if (!baseRgba || cw <= 0 || ch <= 0 || !api.textureClass || !(api.textureCtor6 || api.textureCtor) ||
      !api.textureRaw || !api.textureApply) return {};
  int maxMips = 1;
  for (int n = std::max(cw, ch); n > 1; n >>= 1) ++maxMips;
  const int activeMips = std::clamp(reqMips, 1, maxMips);

  // Fast BC7 path: both textureCtor6 (6-arg) and textureCtor (5-arg, System.Int32 mipCount)
  // allocate exact mipCount levels and accept compressed BC7 (fmt=25) via LoadRawTextureData.
  if ((api.textureCtor6 || api.textureCtor) && cw >= 64 && ch >= 64 && (cw & 3) == 0 && (ch & 3) == 0) {
    try {
      const size_t expectedBytes = EiemDdsTexture::MipBytes(unsigned(cw), unsigned(ch), unsigned(activeMips), 25u);
      std::vector<unsigned char> bc7Data;
      bc7Data.reserve(expectedBytes);
      EiemDdsMipBuilder::Detail::EncodeBc7Level(baseRgba, unsigned(cw), unsigned(ch), bc7Data);
      if (activeMips > 1) {
        std::vector<unsigned char> curBuf, nextBuf;
        const unsigned char* curPtr = baseRgba;
        unsigned curW = unsigned(cw), curH = unsigned(ch);
        for (int m = 1; m < activeMips; ++m) {
          unsigned nextW = 0, nextH = 0;
          EiemDdsMipBuilder::Detail::DownsampleRgba2x2(curPtr, curW, curH, linear, nextBuf, nextW, nextH);
          EiemDdsMipBuilder::Detail::EncodeBc7Level(nextBuf.data(), nextW, nextH, bc7Data);
          curBuf.swap(nextBuf);
          curPtr = curBuf.data();
          curW = nextW; curH = nextH;
        }
      }
      if (bc7Data.size() == expectedBytes) {
        auto tex = Ref::Make(il2cpp_object_new(api.textureClass), false);
        if (tex.Get()) {
          int w = cw, h = ch, fmt = 25, mips = activeMips;
          unsigned char lin = linear ? 1 : 0, uninit = 1;
          if (api.textureCtor6) {
            void* args[] = { &w, &h, &fmt, &mips, &lin, &uninit };
            Call(api.textureCtor6, tex.Get(), args);
          } else {
            void* args[] = { &w, &h, &fmt, &mips, &lin };
            Call(api.textureCtor, tex.Get(), args);
          }
          if (api.textureName && debugName) {
            auto name = Ref::Make(il2cpp_string_new(debugName), false);
            void* na[] = { name.Get() };
            Call(api.textureName, tex.Get(), na);
          }
          void* ptr = bc7Data.data();
          int sz = int(bc7Data.size());
          void* loadArgs[] = { &ptr, &sz };
          Call(api.textureRaw, tex.Get(), loadArgs);
          if (api.textureFilter) { int flt = filterMode; void* a[] = { &flt }; Call(api.textureFilter, tex.Get(), a); }
          if (api.textureWrap) { int wr = wrapMode; void* a[] = { &wr }; Call(api.textureWrap, tex.Get(), a); }
          if (api.textureAniso && activeMips > 1) { int aniso = 8; void* a[] = { &aniso }; Call(api.textureAniso, tex.Get(), a); }
          unsigned char recalc = 0, discardCpu = 1;
          void* applyArgs[] = { &recalc, &discardCpu };
          Call(api.textureApply, tex.Get(), applyArgs);
          if (usedBc7Out) *usedBc7Out = true;
          if (bc7Out) *bc7Out = std::move(bc7Data);
          return tex;
        }
      }
    } catch (const std::exception& e) {
      static unsigned bc7GapLogs = 0;
      if (bc7GapLogs++ < 8)
        Log("[BC7-COMPOSITE-GAP] name=%s %dx%d mips=%d ctor6=%d reason=%s",
            debugName ? debugName : "?", cw, ch, activeMips, int(api.textureCtor6 != nullptr), e.what());
    } catch (...) {}
  }

  // Fallback: uncompressed RGBA32 (fmt=4) with Unity CPU mip recalculation.
  auto tex = Ref::Make(il2cpp_object_new(api.textureClass), false);
  if (!tex.Get()) return {};
  int w = cw, h = ch, fmt = 4, mips = activeMips;
  unsigned char lin = linear ? 1 : 0, uninit = 1;
  if (api.textureCtor6) {
    void* args[] = { &w, &h, &fmt, &mips, &lin, &uninit };
    Call(api.textureCtor6, tex.Get(), args);
  } else {
    void* args[] = { &w, &h, &fmt, &mips, &lin };
    Call(api.textureCtor, tex.Get(), args);
  }
  if (api.textureName && debugName) {
    auto name = Ref::Make(il2cpp_string_new(debugName), false);
    void* na[] = { name.Get() };
    Call(api.textureName, tex.Get(), na);
  }
  const size_t mip0Bytes = size_t(cw) * size_t(ch) * 4u;
  size_t totalBytes = mip0Bytes;
  if (activeMips > 1) {
    totalBytes = 0;
    int mw = cw, mh = ch;
    for (int m = 0; m < activeMips; ++m) {
      totalBytes += size_t(mw) * size_t(mh) * 4u;
      mw = std::max(1, mw / 2);
      mh = std::max(1, mh / 2);
    }
  }
  std::vector<unsigned char> uploadBuf;
  void* ptr = const_cast<unsigned char*>(baseRgba);
  int sz = int(mip0Bytes);
  if (totalBytes > mip0Bytes) {
    uploadBuf.resize(totalBytes, 0);
    std::memcpy(uploadBuf.data(), baseRgba, mip0Bytes);
    ptr = uploadBuf.data();
    sz = int(uploadBuf.size());
  }
  void* loadArgs[] = { &ptr, &sz };
  Call(api.textureRaw, tex.Get(), loadArgs);
  if (api.textureFilter) { int flt = filterMode; void* a[] = { &flt }; Call(api.textureFilter, tex.Get(), a); }
  if (api.textureWrap) { int wr = wrapMode; void* a[] = { &wr }; Call(api.textureWrap, tex.Get(), a); }
  if (api.textureAniso && activeMips > 1) { int aniso = 8; void* a[] = { &aniso }; Call(api.textureAniso, tex.Get(), a); }
  unsigned char recalc = (activeMips > 1) ? 1 : 0, discardCpu = 1;
  void* applyArgs[] = { &recalc, &discardCpu };
  Call(api.textureApply, tex.Get(), applyArgs);
  return tex;
}

Ref CreateProceduralGlowTattooTexture(const std::string& spec){
  if(!api.textureClass||!(api.textureCtor6||api.textureCtor)||!api.textureRaw||!api.textureApply)return {};
  try{
    auto parseParam=[&](const char* key,float fallback){
      const std::string k=std::string(key)+"=";
      size_t pos=0;
      while((pos=spec.find(k,pos))!=std::string::npos){
        if(pos==0||spec[pos-1]=='?'||spec[pos-1]=='&'){
          pos+=k.size();
          auto e=spec.find('&',pos);
          return EiemGlobalMaterials::ParseFloat(spec.substr(pos,e==std::string::npos?e:e-pos),fallback);
        }
        pos+=1;
      }
      return fallback;
    };
    auto parseStrParam=[&](const char* key)->std::string{
      const std::string k=std::string(key)+"=";
      size_t pos=0;
      while((pos=spec.find(k,pos))!=std::string::npos){
        if(pos==0||spec[pos-1]=='?'||spec[pos-1]=='&'){
          pos+=k.size();
          auto e=spec.find('&',pos);
          return spec.substr(pos,e==std::string::npos?e:e-pos);
        }
        pos+=1;
      }
      return {};
    };
    const int pat=std::clamp(int(std::lround(parseParam("pat",1.f))),0,11);
    const float scale=std::clamp(parseParam("s",0.22f),0.03f,2.5f);
    const float aspect=std::clamp(parseParam("asp",1.0f),0.35f,2.5f);
    const float ox=std::clamp(parseParam("ox",0.f),-0.50f,0.50f);
    const float oy=std::clamp(parseParam("oy",0.f),-0.50f,0.50f);
    constexpr float kTattooBaseOY=-0.325f;
    const float effOy=oy+kTattooBaseOY;
    const float rotDeg=std::clamp(parseParam("r",0.f),-180.f,180.f);
    const bool flipY=(parseParam("f",0.f)>0.5f);
    const bool neonCore=(parseParam("nc",1.f)>0.5f);
    const std::string customTex=parseStrParam("tex");
    const std::string m3dParam=parseStrParam("m3d");

    std::filesystem::path srcPath;
    if(pat>0){
      srcPath=ResolveGlowTemplatePath(pat);
    }else if(!customTex.empty()){
      int wlen=MultiByteToWideChar(CP_UTF8,0,customTex.c_str(),-1,nullptr,0);
      if(wlen>1){
        std::wstring ws(size_t(wlen-1),L'\0');
        MultiByteToWideChar(CP_UTF8,0,customTex.c_str(),-1,ws.data(),wlen);
        srcPath=ws;
      }
    }
    const std::string glowDiskKey="glow_v1|"+spec+"|src="+CompositeFileStampPath(srcPath)+"|m3d="+CompositeFileStampUtf8(m3dParam);
    {
      int dcW=0,dcH=0,dcMips=0;bool dcLin=false;std::vector<unsigned char> dcBc7;
      if(LoadCompositeDiskCache(glowDiskKey,dcW,dcH,dcMips,dcLin,dcBc7)){
        auto cachedTex=UploadRawBc7Texture(dcBc7,dcW,dcH,dcMips,dcLin,"EFF_GlowTattoo",2,1);
        if(cachedTex.Get()){
          if(api.objectHideFlags){try{int hf=32;void* ha[]={&hf};Call(api.objectHideFlags,cachedTex.Get(),ha);}catch(...){}}
          Log("[GLOW-TATTOO-TEX] pat=%d %dx%d cache=disk bc7=1",pat,dcW,dcH);
          return cachedTex;
        }
      }
    }
    const Cached3DBellyMap* map3d=Load3DBellyMap(m3dParam);
    const CachedGlowSource* src=LoadGlowTattooSource(srcPath,neonCore);
    if(!src)return {};

    int kCanvas=4096;
    constexpr int kMips=4;
    const float rad=rotDeg*(3.14159265358979323846f/180.f);
    const float cosR=std::cos(-rad),sinR=std::sin(-rad);
    const float invScaleX=1.f/(scale*aspect);
    const float invScaleY=1.f/scale;
    const float srcAsp=float(src->w)/float(src->h);

    auto computeBBox=[&](int canvas,int& oMinX,int& oMaxX,int& oMinY,int& oMaxY){
      const float halfSpan=std::max(scale*aspect,scale)*1.45f;
      oMinX=std::max(0,int(std::floor((0.5f+ox-halfSpan)*canvas)));
      oMaxX=std::min(canvas-1,int(std::ceil((0.5f+ox+halfSpan)*canvas)));
      oMinY=std::max(0,int(std::floor((0.5f+effOy-halfSpan)*canvas)));
      oMaxY=std::min(canvas-1,int(std::ceil((0.5f+effOy+halfSpan)*canvas)));
      if(map3d&&map3d->maxX>=map3d->minX&&map3d->maxY>=map3d->minY){
        ComputeTightMap3DBBox(map3d,canvas,canvas,ox,effOy,scale,aspect,srcAsp,oMinX,oMaxX,oMinY,oMaxY);
      }
    };
    int minX=0,maxX=-1,minY=0,maxY=-1;
    computeBBox(kCanvas,minX,maxX,minY,maxY);
    constexpr int kAlign=4<<(kMips-1); // 32px for 4 mips
    int bx0=(maxX>=minX)?(minX&~(kAlign-1)):0;
    int bx1=(maxX>=minX)?std::min(kCanvas,((maxX+kAlign)&~(kAlign-1))):0;
    int by0=(maxY>=minY)?(minY&~(kAlign-1)):0;
    int by1=(maxY>=minY)?std::min(kCanvas,((maxY+kAlign)&~(kAlign-1))):0;
    // If an oversized 2D tattoo spans >3072x3072 on 8K, drop to 4K to keep encode instant & RAM tiny.
    if(int64_t(bx1-bx0)*int64_t(by1-by0)>3072LL*3072LL){
      kCanvas=4096;
      computeBBox(kCanvas,minX,maxX,minY,maxY);
      bx0=(maxX>=minX)?(minX&~(kAlign-1)):0;
      bx1=(maxX>=minX)?std::min(kCanvas,((maxX+kAlign)&~(kAlign-1))):0;
      by0=(maxY>=minY)?(minY&~(kAlign-1)):0;
      by1=(maxY>=minY)?std::min(kCanvas,((maxY+kAlign)&~(kAlign-1))):0;
    }

    const int rw=std::max(0,bx1-bx0);
    const int rh=std::max(0,by1-by0);
    std::vector<unsigned char> localRgba(size_t(rw)*size_t(rh)*4u,0);
    if(rw>0&&rh>0){
      const float invC=1.f/float(kCanvas);
      const float effScale3D=map3d?(map3d->uvPerR*2.f*scale):scale;
      const float stepX=float(src->w)/std::max(1.f,float(kCanvas)*effScale3D*aspect);
      const float stepY=float(src->w)/std::max(1.f,float(kCanvas)*effScale3D);
      for(int py=minY;py<=maxY;++py){
        const float vUv=(float(py)+0.5f)*invC;
        const float dy2d=vUv*2.f-1.f-effOy*2.f;
        unsigned char* dstRow=localRgba.data()+size_t(py-by0)*size_t(rw)*4u;
        for(int px=minX;px<=maxX;++px){
          float dx,dy;
          float pxStepX=stepX,pxStepY=stepY;
          if(map3d){
            float bx,by,gx=0.f,gy=0.f;
            if(!Sample3DBellyCoord(map3d,(float(px)+0.5f)*invC,vUv,bx,by,&gx,&gy))continue;
            dx=bx-ox*3.0f;
            dy=by-effOy*5.0f;
            if(gx>1e-4f)pxStepX=0.5f*gx*(float(map3d->w)*invC)*float(src->w)*invScaleX;
            if(gy>1e-4f)pxStepY=0.5f*gy*(float(map3d->h)*invC)*float(src->w)*invScaleY;
          }else{
            dx=(float(px)+0.5f)*invC*2.f-1.f-ox*2.f;
            dy=dy2d;
          }
          const float rx=(dx*cosR-dy*sinR)*invScaleX;
          const float ry=(dx*sinR+dy*cosR)*invScaleY;
          const float su=0.5f+rx*0.5f;
          const float sv=0.5f-(flipY?-ry:ry)*srcAsp*0.5f;
          if(su<0.f||su>1.f||sv<0.f||sv>1.f)continue;
          float pr,pg,pb,a;
          if(!SampleGlowSourceHQ(src,su,sv,pxStepX,pxStepY,pr,pg,pb,a))continue;
          unsigned char* dp=dstRow+size_t(px-bx0)*4u;
          // Alpha-weighted premultiplied RGB on pure black canvas (zero black-halo edge darkening)
          dp[0]=static_cast<unsigned char>(std::lround(std::clamp(pr,0.f,1.f)*255.f));
          dp[1]=static_cast<unsigned char>(std::lround(std::clamp(pg,0.f,1.f)*255.f));
          dp[2]=static_cast<unsigned char>(std::lround(std::clamp(pb,0.f,1.f)*255.f));
          dp[3]=static_cast<unsigned char>(std::lround(std::clamp(a,0.f,1.f)*255.f));
        }
      }
    }

    bool usedBc7=false;
    Ref tex;
    try{
      std::vector<unsigned char> bc7Data;
      FillBlackBc7Mips(bc7Data,kCanvas,kCanvas,kMips);
      bool patched=(rw==0||rh==0)||PatchBc7SubRect(bc7Data,kCanvas,kCanvas,kMips,neonCore,localRgba.data(),bx0,by0,rw,rh);
      if(patched){
        tex=UploadRawBc7Texture(bc7Data,kCanvas,kCanvas,kMips,neonCore,"EFF_GlowTattoo",2,1);
        if(tex.Get()){
          usedBc7=true;
          SaveCompositeDiskCache(glowDiskKey,kCanvas,kCanvas,kMips,neonCore,bc7Data);
        }
      }
    }catch(const std::exception& e){
      Log("[GLOW-TATTOO-BC7-GAP] %dx%d reason=%s",kCanvas,kCanvas,e.what());
    }
    if(!tex.Get()){
      // Fallback to 2048 RGBA32 if sparse 8K BC7 upload ever fails.
      std::vector<unsigned char> fallbackRgba;
      if(SynthesizeGlowTattooCanvas(pat,scale,aspect,ox,effOy,rotDeg,flipY,neonCore,customTex,2048,fallbackRgba)){
        tex=CreateBc7OrRgbaTexture(fallbackRgba.data(),2048,2048,kMips,neonCore,"EFF_GlowTattoo",2,1,&usedBc7);
      }
    }
    if(!tex.Get())return {};
    if(api.objectHideFlags){try{int hf=32;void* ha[]={&hf};Call(api.objectHideFlags,tex.Get(),ha);}catch(...){}}
    Log("[GLOW-TATTOO-TEX] pat=%d %dx%d bbox=%dx%d scale=%.3f asp=%.2f ox=%.3f oy=%.3f nc=%d bc7=%d",
        pat,kCanvas,kCanvas,rw,rh,scale,aspect,ox,oy,int(neonCore),int(usedBc7));
    return tex;
  }catch(const std::exception& error){
    Log("[GLOW-TATTOO-GAP] reason=%s",error.what());
    return {};
  }
}

struct CompositeApi {
  void *rtGetTemp5=nullptr,*rtGetTemp3=nullptr,*rtGetTemp2=nullptr;
  void *rtGetActive=nullptr,*rtSetActive=nullptr,*rtReleaseTemp=nullptr;
  void *gfxBlit=nullptr;
  void *texReadPixels4=nullptr,*texReadPixels3=nullptr;
  void *texGetRaw=nullptr,*texGetPixels32=nullptr;
  bool initialized=false;
  bool ready=false;
} compositeApi;

struct HeartCompositeEntry {
  Ref origWeak;
  Ref composited;
  std::string params;
  uint64_t lastUsed = 0;
};
uint64_t compositeLruTick = 0;
std::unordered_map<void*,HeartCompositeEntry> heartComposites;
struct FaceCompositeKey {
  void* origTex = nullptr;
  uint8_t variant = 0; // bit0=isLod, bit1=isWet, bit2=isHair
  bool operator==(const FaceCompositeKey& o) const noexcept { return origTex == o.origTex && variant == o.variant; }
};
struct FaceCompositeKeyHash {
  size_t operator()(const FaceCompositeKey& k) const noexcept {
    return std::hash<void*>{}(k.origTex) ^ (size_t(k.variant) * 0x9e3779b97f4a7c15ULL);
  }
};
inline FaceCompositeKey MakeFaceCompositeKey(void* origTex, const std::string& spec) noexcept {
  uint8_t v = 0;
  if (spec.find("&lod=1") != std::string::npos) v |= 1u;
  if (spec.rfind("procedural:body_wetmap", 0) == 0) v |= 2u;
  if (spec.rfind("procedural:hair_basemap", 0) == 0) v |= 4u;
  return FaceCompositeKey{origTex, v};
}
std::unordered_map<FaceCompositeKey,HeartCompositeEntry,FaceCompositeKeyHash> faceComposites;
std::unordered_map<void*,Ref> compositeToTrueOrig;

void* UnwrapOriginalBaseMap(void* tex) noexcept {
  void* cur=tex;
  for(int depth=0;depth<8&&cur;++depth){
    auto it=compositeToTrueOrig.find(cur);
    if(it==compositeToTrueOrig.end())break;
    void* orig=it->second.Get();
    if(!orig||orig==cur||!RuntimeShapes::Alive(orig))break;
    cur=orig;
  }
  return cur;
}
bool IsCompositedBaseMap(void* tex) noexcept {
  return tex&&compositeToTrueOrig.find(tex)!=compositeToTrueOrig.end();
}

bool EnsureCompositeApi() noexcept {
  if(compositeApi.initialized)return compositeApi.ready;
  compositeApi.initialized=true;
  try{
    size_t count=0;
    auto domain=il2cpp_domain_get();
    auto assemblies=domain?il2cpp_domain_get_assemblies(domain,&count):nullptr;
    if(!assemblies||!count)return false;
    if(auto rt=FindClass("UnityEngine","RenderTexture",assemblies,count)){
      compositeApi.rtGetTemp5=Exact(rt,"GetTemporary",{"System.Int32","System.Int32","System.Int32","UnityEngine.RenderTextureFormat","UnityEngine.RenderTextureReadWrite"},"UnityEngine.RenderTexture",true);
      compositeApi.rtGetTemp3=Exact(rt,"GetTemporary",{"System.Int32","System.Int32","System.Int32"},"UnityEngine.RenderTexture",true);
      compositeApi.rtGetTemp2=Exact(rt,"GetTemporary",{"System.Int32","System.Int32"},"UnityEngine.RenderTexture",true);
      compositeApi.rtGetActive=Exact(rt,"get_active",{},"UnityEngine.RenderTexture",true);
      compositeApi.rtSetActive=Exact(rt,"set_active",{"UnityEngine.RenderTexture"},"System.Void",true);
      compositeApi.rtReleaseTemp=Exact(rt,"ReleaseTemporary",{"UnityEngine.RenderTexture"},"System.Void",true);
    }
    if(auto gfx=FindClass("UnityEngine","Graphics",assemblies,count)){
      compositeApi.gfxBlit=Exact(gfx,"Blit",{"UnityEngine.Texture","UnityEngine.RenderTexture"},"System.Void",true);
    }
    if(api.textureClass){
      compositeApi.texReadPixels4=Exact(api.textureClass,"ReadPixels",{"UnityEngine.Rect","System.Int32","System.Int32","System.Boolean"},"System.Void",false);
      compositeApi.texReadPixels3=Exact(api.textureClass,"ReadPixels",{"UnityEngine.Rect","System.Int32","System.Int32"},"System.Void",false);
      compositeApi.texGetRaw=Exact(api.textureClass,"GetRawTextureData",{},"System.Byte[]",false);
      compositeApi.texGetPixels32=Exact(api.textureClass,"GetPixels32",{},"UnityEngine.Color32[]",false);
    }
    const bool hasRt=(compositeApi.rtGetTemp5||compositeApi.rtGetTemp3||compositeApi.rtGetTemp2)&&
                     compositeApi.rtGetActive&&compositeApi.rtSetActive&&compositeApi.rtReleaseTemp;
    const bool hasRead=(compositeApi.texReadPixels4||compositeApi.texReadPixels3)&&
                       (compositeApi.texGetRaw||compositeApi.texGetPixels32);
    compositeApi.ready=hasRt&&compositeApi.gfxBlit&&hasRead&&
                       api.textureClass&&(api.textureCtor6||api.textureCtor)&&api.textureRaw&&api.textureApply;
    Log("[HEART-BASEMAP-API] ready=%d rt=%d blit=%d readPixels=%d raw=%d px32=%d",
        int(compositeApi.ready),int(hasRt),int(compositeApi.gfxBlit!=nullptr),
        int(compositeApi.texReadPixels4||compositeApi.texReadPixels3),
        int(compositeApi.texGetRaw!=nullptr),int(compositeApi.texGetPixels32!=nullptr));
  }catch(const std::exception& e){
    Log("[HEART-BASEMAP-API-GAP] reason=%s",e.what());
  }
  return compositeApi.ready;
}

inline bool IsHeartOverlayCached(void* origTex,const std::string& spec) noexcept {
  origTex=UnwrapOriginalBaseMap(origTex);
  if(!RuntimeShapes::Alive(origTex))return false;
  auto found=heartComposites.find(origTex);
  return (found!=heartComposites.end()&&found->second.params==spec&&
          found->second.origWeak.Get()==origTex&&
          RuntimeShapes::Alive(found->second.composited.Get()));
}

// GPU-blits any character's native eye _BaseMap into a temporary RenderTexture, reads back RGBA8 pixels,
// alpha-blends a plump 3D-shaded anime heart right into the universal (0.50, 0.50) iris UV, and caches the result!
__declspec(noinline) void* CompositeHeartOnBaseMap(void* origTex,const std::string& spec) noexcept {
  try {
  origTex=UnwrapOriginalBaseMap(origTex);
  if(!RuntimeShapes::Alive(origTex)||!EnsureCompositeApi())return nullptr;
  // Prune dead original textures
  for(auto it=heartComposites.begin();it!=heartComposites.end();){
    if(it->second.origWeak.Get()!=it->first||!RuntimeShapes::Alive(it->first)){
      if(it->second.composited.Get()&&RuntimeShapes::Alive(it->second.composited.Get())&&api.objectHideFlags){
        try{int hf=0;void* ha[]={&hf};Call(api.objectHideFlags,it->second.composited.Get(),ha);}catch(...){}
      }
      it=heartComposites.erase(it);
    }else ++it;
  }
  auto found=heartComposites.find(origTex);
  if(found!=heartComposites.end()&&found->second.params==spec&&
     found->second.composited.Get()&&RuntimeShapes::Alive(found->second.composited.Get())){
    found->second.lastUsed=++compositeLruTick;
    return found->second.composited.Get();
  }
  // Parse size / alpha / flip / ox / oy / pat / cr,cg,cb / tex from spec
  auto parseParam=[&](const char* key,float fallback){
    const std::string k=std::string(key)+"=";
    size_t pos=0;
    while((pos=spec.find(k,pos))!=std::string::npos){
      if(pos==0||spec[pos-1]=='?'||spec[pos-1]=='&'){
        const size_t vs=pos+k.size();
        const size_t e=spec.find('&',vs);
        return EiemGlobalMaterials::ParseFloat(spec.substr(vs,e==std::string::npos?e:e-vs),fallback);
      }
      ++pos;
    }
    return fallback;
  };
  const float heartScale=std::clamp(parseParam("size",0.38f),0.15f,0.65f);
  const float alphaMul=std::clamp(parseParam("alpha",1.0f),0.1f,2.0f);
  const bool flipY=(parseParam("flip",0.f)>0.5f);
  const float ox=std::clamp(parseParam("ox",0.f),-0.35f,0.35f);
  const float oy=std::clamp(parseParam("oy",0.f),-0.35f,0.35f);
  const int pat=std::clamp(int(std::lround(parseParam("pat",0.f))),0,6);
  const float cr=std::clamp(parseParam("cr",0.96f),0.f,1.f);
  const float cg=std::clamp(parseParam("cg",0.24f),0.f,1.f);
  const float cb=std::clamp(parseParam("cb",0.54f),0.f,1.f);
  auto parseStrParam=[&](const char* key)->std::string{
    const std::string k=std::string(key)+"=";
    size_t pos=0;
    while((pos=spec.find(k,pos))!=std::string::npos){
      if(pos==0||spec[pos-1]=='?'||spec[pos-1]=='&'){
        pos+=k.size();
        auto e=spec.find('&',pos);
        return spec.substr(pos,e==std::string::npos?e:e-pos);
      }
      pos+=1;
    }
    return {};
  };
  std::string customTexPath=parseStrParam("tex");

  void* rt=nullptr;
  void* prevRt=nullptr;
  bool activeChanged=false;
  try{
    namespace R=FullResourceReload;
    int origW=512,origH=512;
    if(R::api.width&&R::api.height){
      origW=Scalar<int>(R::api.width,origTex);
      origH=Scalar<int>(R::api.height,origTex);
    }
    std::string origTexName;
    try{origTexName=String(Call(RuntimeShapes::api.name,origTex));}catch(...){}
    const bool exportEyeBridgeEarly=EiemEfmiBridge::ShouldExportEye(spec);
    const std::string heartDiskKey="heart_v1|"+origTexName+"|"+std::to_string(origW)+"x"+std::to_string(origH)+"|"+spec+"|tex="+CompositeFileStampUtf8(customTexPath);
    if(!origTexName.empty()&&!exportEyeBridgeEarly){
      int dcW=0,dcH=0,dcMips=0;bool dcLin=false;std::vector<unsigned char> dcBc7;
      if(LoadCompositeDiskCache(heartDiskKey,dcW,dcH,dcMips,dcLin,dcBc7)){
        auto cachedTex=UploadRawBc7Texture(dcBc7,dcW,dcH,dcMips,dcLin,"EFF_HeartEyeBaseMap",(dcMips>1)?2:1,1);
        if(cachedTex.Get()){
          if(api.objectHideFlags){
            try{int hf=32;void* ha[]={&hf};Call(api.objectHideFlags,cachedTex.Get(),ha);}catch(...){}
            if(RuntimeShapes::Alive(origTex)){
              try{
                int ohf=api.objectGetHideFlags?Scalar<int>(api.objectGetHideFlags,origTex):0;
                if((ohf&32)==0){int nhf=ohf|32;void* ha[]={&nhf};Call(api.objectHideFlags,origTex,ha);}
              }catch(...){}
            }
          }
          if(found!=heartComposites.end()){
            if(found->second.composited.Get()&&RuntimeShapes::Alive(found->second.composited.Get())&&api.objectHideFlags){
              try{int hf=0;void* ha[]={&hf};Call(api.objectHideFlags,found->second.composited.Get(),ha);}catch(...){}
            }
          }else if(heartComposites.size()>=128){
            auto oldest=std::min_element(heartComposites.begin(),heartComposites.end(),
              [](const auto& a,const auto& b){return a.second.lastUsed<b.second.lastUsed;});
            if(oldest->second.composited.Get()&&RuntimeShapes::Alive(oldest->second.composited.Get())&&api.objectHideFlags){
              try{int hf=0;void* ha[]={&hf};Call(api.objectHideFlags,oldest->second.composited.Get(),ha);}catch(...){}
            }
            heartComposites.erase(oldest);
          }
          void* outPtr=cachedTex.Get();
          compositeToTrueOrig.insert_or_assign(outPtr,Ref::Make(origTex,true));
          heartComposites.insert_or_assign(origTex,HeartCompositeEntry{Ref::Make(origTex,true),std::move(cachedTex),spec,++compositeLruTick});
          Log("[HEART-BASEMAP-COMPOSITE] orig=%p out=%p %dx%d cache=disk bc7=1",origTex,outPtr,dcW,dcH);
          return outPtr;
        }
      }
    }
    int cw=std::clamp(origW,128,1024);
    int ch=std::clamp(origH,128,1024);
    if(cw<1024&&ch<1024&&origW>0&&origH>0){
      const float up=1024.f/float(std::max(origW,origH));
      cw=std::clamp(int(std::lround(float(origW)*up)),128,1024);
      ch=std::clamp(int(std::lround(float(origH)*up)),128,1024);
    }

    int depth=0,rtFmt=0,rtRw=2; // ARGB32=0, sRGB=2
    if(compositeApi.rtGetTemp5){
      void* a[]={&cw,&ch,&depth,&rtFmt,&rtRw};
      rt=Call(compositeApi.rtGetTemp5,nullptr,a);
    }else if(compositeApi.rtGetTemp3){
      void* a[]={&cw,&ch,&depth};
      rt=Call(compositeApi.rtGetTemp3,nullptr,a);
    }else{
      void* a[]={&cw,&ch};
      rt=Call(compositeApi.rtGetTemp2,nullptr,a);
    }
    if(!RuntimeShapes::Alive(rt))return nullptr;

    void* blitArgs[]={origTex,rt};
    Call(compositeApi.gfxBlit,nullptr,blitArgs);

    prevRt=Call(compositeApi.rtGetActive,nullptr);
    void* setRtArgs[]={rt};
    Call(compositeApi.rtSetActive,nullptr,setRtArgs);
    activeChanged=true;

    auto tex=Ref::Make(il2cpp_object_new(api.textureClass),false);
    if(!tex.Get()){
      void* restoreArgs[]={prevRt};Call(compositeApi.rtSetActive,nullptr,restoreArgs);
      void* relArgs[]={rt};Call(compositeApi.rtReleaseTemp,nullptr,relArgs);
      return nullptr;
    }
    const int kBaseMips=(cw>=256&&ch>=256)?4:1;
    int fmt=4,mips=1; // Temporary 1-mip RGBA32 readback target; final texture is BC7-compressed
    unsigned char linear=0,uninit=0;
    if(api.textureCtor6){
      void* a[]={&cw,&ch,&fmt,&mips,&linear,&uninit};
      Call(api.textureCtor6,tex.Get(),a);
    }else{
      int mipBool=0;
      void* a[]={&cw,&ch,&fmt,&mipBool,&linear};
      Call(api.textureCtor,tex.Get(),a);
    }
    struct UnityRect { float x,y,w,h; } rect{0.f,0.f,float(cw),float(ch)};
    int dstX=0,dstY=0;
    unsigned char recalcMips=0;
    if(compositeApi.texReadPixels4){
      void* a[]={&rect,&dstX,&dstY,&recalcMips};
      Call(compositeApi.texReadPixels4,tex.Get(),a);
    }else{
      void* a[]={&rect,&dstX,&dstY};
      Call(compositeApi.texReadPixels3,tex.Get(),a);
    }
    void* restoreArgs[]={prevRt};
    Call(compositeApi.rtSetActive,nullptr,restoreArgs);
    activeChanged=false;
    void* relArgs[]={rt};
    Call(compositeApi.rtReleaseTemp,nullptr,relArgs);
    rt=nullptr;

    // Read back RGBA8 pixel buffer
    const size_t expectedBytes=size_t(cw)*size_t(ch)*4;
    std::vector<unsigned char> rgba(expectedBytes);
    bool gotPixels=false;
    if(compositeApi.texGetRaw){
      auto arr=Ref::Make(Call(compositeApi.texGetRaw,tex.Get()),false);
      size_t len=0;
      if(arr.Get()&&ArrayLength(arr.Get(),&len)&&len>=expectedBytes){
        gotPixels=CopyRaw((char*)arr.Get()+32,rgba.data(),expectedBytes);
      }
    }
    if(!gotPixels&&compositeApi.texGetPixels32){
      auto arr=Ref::Make(Call(compositeApi.texGetPixels32,tex.Get()),false);
      size_t len=0;
      if(arr.Get()&&ArrayLength(arr.Get(),&len)&&len>=size_t(cw)*size_t(ch)){
        gotPixels=CopyRaw((char*)arr.Get()+32,rgba.data(),expectedBytes);
      }
    }
    if(!gotPixels){
      if(api.objectDestroy){void* d[]={tex.Get()};Call(api.objectDestroy,nullptr,d);}
      Log("[HEART-BASEMAP-GAP] reason=readback-array-empty");
      return nullptr;
    }

    // Optional: load & cache local custom PNG/DDS overlay texture (top-down RGBA8) when pat == 5
    struct CachedCustomPupil {
      std::string path;
      uint64_t stamp=0;
      int w=0,h=0;
      std::vector<unsigned char> rgba;
    };
    static CachedCustomPupil customCache;
    const std::vector<unsigned char>* customRgba=nullptr;
    int customW=0,customH=0;
    if(pat==5&&!customTexPath.empty()){
      try{
        int wlen=MultiByteToWideChar(CP_UTF8,0,customTexPath.c_str(),int(customTexPath.size()),nullptr,0);
        std::wstring wpath(size_t(std::max(0,wlen)),L'\0');
        if(wlen>0)MultiByteToWideChar(CP_UTF8,0,customTexPath.c_str(),int(customTexPath.size()),wpath.data(),wlen);
        std::filesystem::path fpath(wpath);
        std::error_code ec;
        if(std::filesystem::is_regular_file(fpath,ec)){
          const auto fsz=std::filesystem::file_size(fpath,ec);
          const auto fwt=std::filesystem::last_write_time(fpath,ec);
          const uint64_t stamp=uint64_t(fsz)^(uint64_t(fwt.time_since_epoch().count())*1315423911ULL);
          if(customCache.path==customTexPath&&customCache.stamp==stamp&&!customCache.rgba.empty()){
            customRgba=&customCache.rgba;customW=customCache.w;customH=customCache.h;
          }else if(fsz>0&&fsz<=24*1024*1024){
            std::ifstream in(fpath,std::ios::binary);
            std::vector<unsigned char> fdata(static_cast<size_t>(fsz));
            if(in.read(reinterpret_cast<char*>(fdata.data()),std::streamsize(fsz))){
              std::vector<unsigned char> decoded;
              int dw=0,dh=0;
              if(fdata.size()>=4&&std::memcmp(fdata.data(),"DDS ",4)==0){
                // Decode any DDS (BC7/BC3/BC1/RGBA8) via temporary Unity Texture2D + GPU Blit + ReadPixels
                auto layout=EiemDdsTexture::ParseAny(fdata,fdata.size());
                if(layout.width>0&&layout.height>0&&layout.offset<fdata.size()){
                  auto ddsTex=Ref::Make(il2cpp_object_new(api.textureClass),false);
                  if(ddsTex.Get()){
                    int dfmt=layout.format,dmips=1;
                    unsigned char dlin=0,duninit=0;
                    if(api.textureCtor6){void* a[]={&layout.width,&layout.height,&dfmt,&dmips,&dlin,&duninit};Call(api.textureCtor6,ddsTex.Get(),a);}
                    else{void* a[]={&layout.width,&layout.height,&dfmt,&dmips,&dlin};Call(api.textureCtor,ddsTex.Get(),a);}
                    void* dptr=fdata.data()+layout.offset;
                    int dsz=int(fdata.size()-layout.offset);
                    void* la[]={&dptr,&dsz};Call(api.textureRaw,ddsTex.Get(),la);
                    unsigned char dr=0,dd=1;void* aa[]={&dr,&dd};Call(api.textureApply,ddsTex.Get(),aa);
                    dw=std::clamp(int(layout.width),16,512);
                    dh=std::clamp(int(layout.height),16,512);
                    int ddepth=0,drtFmt=0,drtRw=2;
                    void* drt=nullptr;
                    if(compositeApi.rtGetTemp5){void* a[]={&dw,&dh,&ddepth,&drtFmt,&drtRw};drt=Call(compositeApi.rtGetTemp5,nullptr,a);}
                    else if(compositeApi.rtGetTemp3){void* a[]={&dw,&dh,&ddepth};drt=Call(compositeApi.rtGetTemp3,nullptr,a);}
                    else{void* a[]={&dw,&dh};drt=Call(compositeApi.rtGetTemp2,nullptr,a);}
                    if(RuntimeShapes::Alive(drt)){
                      void* ba[]={ddsTex.Get(),drt};Call(compositeApi.gfxBlit,nullptr,ba);
                      void* pRt=Call(compositeApi.rtGetActive,nullptr);
                      void* sa[]={drt};Call(compositeApi.rtSetActive,nullptr,sa);
                      auto tmp=Ref::Make(il2cpp_object_new(api.textureClass),false);
                      if(tmp.Get()){
                        int tfmt=4,tmips=1;unsigned char tlin=0,tu=0;
                        if(api.textureCtor6){void* a[]={&dw,&dh,&tfmt,&tmips,&tlin,&tu};Call(api.textureCtor6,tmp.Get(),a);}
                        else{void* a[]={&dw,&dh,&tfmt,&tmips,&tlin};Call(api.textureCtor,tmp.Get(),a);}
                        struct URect{float x,y,w,h;} r2{0.f,0.f,float(dw),float(dh)};
                        int rx=0,ry=0;unsigned char rm=0;
                        if(compositeApi.texReadPixels4){void* a[]={&r2,&rx,&ry,&rm};Call(compositeApi.texReadPixels4,tmp.Get(),a);}
                        else{void* a[]={&r2,&rx,&ry};Call(compositeApi.texReadPixels3,tmp.Get(),a);}
                        std::vector<unsigned char> rawDds(size_t(dw)*size_t(dh)*4);
                        bool okDds=false;
                        if(compositeApi.texGetRaw){
                          auto arr2=Ref::Make(Call(compositeApi.texGetRaw,tmp.Get()),false);
                          size_t l2=0;
                          if(arr2.Get()&&ArrayLength(arr2.Get(),&l2)&&l2>=rawDds.size())
                            okDds=CopyRaw((char*)arr2.Get()+32,rawDds.data(),rawDds.size());
                        }
                        if(okDds){
                          // Flip bottom-up Unity ReadPixels rows into top-down order to match WIC
                          decoded.resize(rawDds.size());
                          for(int row=0;row<dh;++row)
                            std::memcpy(decoded.data()+size_t(row)*size_t(dw)*4,
                                        rawDds.data()+size_t(dh-1-row)*size_t(dw)*4,size_t(dw)*4);
                        }
                        if(api.objectDestroy){void* d[]={tmp.Get()};Call(api.objectDestroy,nullptr,d);}
                      }
                      void* ra[]={pRt};Call(compositeApi.rtSetActive,nullptr,ra);
                      void* rel[]={drt};Call(compositeApi.rtReleaseTemp,nullptr,rel);
                    }
                    if(api.objectDestroy){void* d[]={ddsTex.Get()};Call(api.objectDestroy,nullptr,d);}
                  }
                }
              }else{
                // Decode PNG/JPEG/BMP/GIF/TIFF via Win32 WIC to top-down 32bpp RGBA
                struct ComGuard{
                  HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
                  ~ComGuard(){if(SUCCEEDED(hr))CoUninitialize();}
                } com;
                Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
                if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))){
                  Microsoft::WRL::ComPtr<IWICStream> stream;
                  Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
                  Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
                  Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
                  UINT iw=0,ih=0;
                  if(SUCCEEDED(factory->CreateStream(&stream))&&
                     SUCCEEDED(stream->InitializeFromMemory(fdata.data(),DWORD(fdata.size())))&&
                     SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder))&&
                     SUCCEEDED(decoder->GetFrame(0,&frame))&&
                     SUCCEEDED(frame->GetSize(&iw,&ih))&&iw>0&&ih>0&&iw<=4096&&ih<=4096&&
                     SUCCEEDED(factory->CreateFormatConverter(&conv))&&
                     SUCCEEDED(conv->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))){
                    dw=int(iw);dh=int(ih);
                    decoded.resize(size_t(dw)*size_t(dh)*4);
                    if(FAILED(conv->CopyPixels(nullptr,UINT(dw*4),UINT(decoded.size()),decoded.data())))decoded.clear();
                  }
                }
              }
              if(!decoded.empty()&&dw>0&&dh>0){
                customCache={customTexPath,stamp,dw,dh,std::move(decoded)};
                customRgba=&customCache.rgba;customW=customCache.w;customH=customCache.h;
              }
            }
          }
        }
      }catch(...){}
    }else if(pat==6){
      static bool opaqueHeartInit=false;
      static int opaqueHeartW=0,opaqueHeartH=0;
      static std::vector<unsigned char> opaqueHeartRgba;
      if(!opaqueHeartInit){
        opaqueHeartInit=true;
        try{
          auto pngData=EiemFaceOverlayAssets::DecodeEyeHeartOpaquePng();
          if(!pngData.empty()){
            struct ComGuard{
              HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
              ~ComGuard(){if(SUCCEEDED(hr))CoUninitialize();}
            } com;
            Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
            if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))){
              Microsoft::WRL::ComPtr<IWICStream> stream;
              Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
              Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
              Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
              UINT iw=0,ih=0;
              if(SUCCEEDED(factory->CreateStream(&stream))&&
                 SUCCEEDED(stream->InitializeFromMemory(pngData.data(),DWORD(pngData.size())))&&
                 SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder))&&
                 SUCCEEDED(decoder->GetFrame(0,&frame))&&
                 SUCCEEDED(frame->GetSize(&iw,&ih))&&iw>0&&ih>0&&iw<=2048&&ih<=2048&&
                 SUCCEEDED(factory->CreateFormatConverter(&conv))&&
                 SUCCEEDED(conv->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))){
                opaqueHeartW=int(iw);opaqueHeartH=int(ih);
                opaqueHeartRgba.resize(size_t(opaqueHeartW)*size_t(opaqueHeartH)*4);
                if(FAILED(conv->CopyPixels(nullptr,UINT(opaqueHeartW*4),UINT(opaqueHeartRgba.size()),opaqueHeartRgba.data()))){
                  opaqueHeartRgba.clear();opaqueHeartW=0;opaqueHeartH=0;
                }
              }
            }
          }
        }catch(...){}
      }
      if(!opaqueHeartRgba.empty()&&opaqueHeartW>0&&opaqueHeartH>0){
        customRgba=&opaqueHeartRgba;customW=opaqueHeartW;customH=opaqueHeartH;
      }
    }

    auto evalHeartSdf=[](float hx,float hy)->float{
      const float a=hx*hx+hy*hy-1.f;
      const float f=a*a*a-hx*hx*hy*hy*hy;
      const float gx=6.f*hx*a*a-2.f*hx*hy*hy*hy;
      const float gy=6.f*hy*a*a-3.f*hx*hx*hy*hy;
      return f/(std::sqrt(gx*gx+gy*gy)+1e-4f);
    };

    const bool exportEyeBridge=EiemEfmiBridge::ShouldExportEye(spec);
    std::vector<unsigned char> eyeBridgeCanvas;
    if(exportEyeBridge)eyeBridgeCanvas.assign(size_t(cw)*size_t(ch)*4,0);
    // Alpha-blend procedural pupil pattern (0..4) or custom PNG/DDS (5) into character _BaseMap!
    for(int py=0;py<ch;++py){
      const float v=(float(py)+0.5f)/float(ch)*2.f-1.f;
      const float vy=v-oy*2.f;
      const float y=(flipY?-vy:(vy-0.02f))/heartScale;
      if(pat<=4&&std::fabs(y)>1.35f)continue;
      if(pat==5||pat==6){
        const float uvScale=(pat==6)?0.32f:0.5f;
        const float sv=0.5f-y*uvScale;
        if(!customRgba||customW<=0||customH<=0||sv<0.f||sv>1.f)continue;
      }
      for(int px=0;px<cw;++px){
        const float u=(float(px)+0.5f)/float(cw)*2.f-1.f;
        const float x=(u-ox*2.f)/heartScale;
        if(pat<=4&&std::fabs(x)>1.35f)continue;
        float blend=0.f,hr=cr,hg=cg,hb=cb;
        if(pat==5||pat==6){
          if(customRgba&&customW>0&&customH>0){
            const float uvScale=(pat==6)?0.32f:0.5f;
            const float su=0.5f+x*uvScale;
            const float sv=0.5f-y*uvScale;
            if(su>=0.f&&su<=1.f&&sv>=0.f&&sv<=1.f){
              const float fx=std::clamp(su*float(customW)-0.5f,0.f,float(customW-1));
              const float fy=std::clamp(sv*float(customH)-0.5f,0.f,float(customH-1));
              const int x0=int(fx),y0=int(fy);
              const int x1=std::min(x0+1,customW-1),y1=std::min(y0+1,customH-1);
              const float tx=fx-float(x0),ty=fy-float(y0);
              auto sampleC=[&](int chIdx)->float{
                const float c00=(*customRgba)[(size_t(y0)*size_t(customW)+size_t(x0))*4+chIdx];
                const float c10=(*customRgba)[(size_t(y0)*size_t(customW)+size_t(x1))*4+chIdx];
                const float c01=(*customRgba)[(size_t(y1)*size_t(customW)+size_t(x0))*4+chIdx];
                const float c11=(*customRgba)[(size_t(y1)*size_t(customW)+size_t(x1))*4+chIdx];
                return ((c00*(1.f-tx)+c10*tx)*(1.f-ty)+(c01*(1.f-tx)+c11*tx)*ty)/255.f;
              };
              const float ta=sampleC(3);
              if(ta>1e-3f){
                blend=std::clamp(ta*alphaMul,0.f,1.f);
                hr=std::clamp(sampleC(0)*cr,0.f,1.f);
                hg=std::clamp(sampleC(1)*cg,0.f,1.f);
                hb=std::clamp(sampleC(2)*cb,0.f,1.f);
              }
            }
          }
        }else if(pat==2){
          // 2: Hypno Swirl (double-arm smooth anime spiral)
          const float r=std::sqrt(x*x+y*y);
          if(r<1.15f){
            const float ang=std::atan2(y,x);
            const float w=std::sin(r*15.f-ang*2.f);
            const float ring=std::clamp((w+0.18f)/0.52f,0.f,1.f);
            const float mask=std::clamp((1.12f-r)/0.22f,0.f,1.f);
            const float edge=ring*mask;
            if(edge>1e-3f){
              blend=std::clamp(edge*alphaMul,0.f,1.f);
              const float core=std::pow(std::clamp((w+0.18f)/1.18f,0.f,1.f)*mask,0.75f);
              const float shade=0.74f+0.26f*core;
              const float glow=0.62f*core*core;
              hr=std::clamp(cr*shade*(1.f-glow)+glow,0.f,1.f);
              hg=std::clamp(cg*shade*(1.f-glow)+glow,0.f,1.f);
              hb=std::clamp(cb*shade*(1.f-glow)+glow,0.f,1.f);
            }
          }
        }else{
          float sd=10.f;
          if(pat==0){
            // 0: Classic Anime Heart
            sd=evalHeartSdf(x,y);
          }else if(pat==1){
            // 1: 5-Point Star (IQ exact star SDF)
            constexpr float k1x=0.809016994f,k1y=-0.587785252f;
            constexpr float k2x=-0.809016994f,k2y=-0.587785252f;
            float sx=std::fabs(x),sy=y;
            const float d1=2.f*std::max(k1x*sx+k1y*sy,0.f);
            sx-=d1*k1x;sy-=d1*k1y;
            const float d2=2.f*std::max(k2x*sx+k2y*sy,0.f);
            sx-=d2*k2x;sy-=d2*k2y;
            sx=std::fabs(sx);sy-=1.08f;
            constexpr float rf=0.46f;
            const float bax=rf*(-k1y),bay=rf*k1x-1.f;
            const float h=std::clamp((sx*bax+sy*bay)/(bax*bax+bay*bay),0.f,1.08f);
            const float dx=sx-bax*h,dy=sy-bay*h;
            sd=std::sqrt(dx*dx+dy*dy)*((sy*bax-sx*bay<0.f)?-1.f:1.f);
          }else if(pat==3){
            // 3: 4-Point Cross Sparkle
            const float ax=std::fabs(x)/1.12f,ay=std::fabs(y)/1.12f;
            sd=(std::pow(ax+1e-5f,0.58f)+std::pow(ay+1e-5f,0.58f)-1.f)*0.65f;
          }else{
            // 4: Twin Mini Hearts (two cute tilted hearts)
            constexpr float c1=0.96126f,s1=0.27564f; // +16 deg
            const float x1=((x+0.26f)*c1-(y-0.15f)*s1)/0.62f;
            const float y1=((x+0.26f)*s1+(y-0.15f)*c1)/0.62f;
            constexpr float c2=0.93969f,s2=-0.34202f; // -20 deg
            const float x2=((x-0.38f)*c2-(y+0.26f)*s2)/0.44f;
            const float y2=((x-0.38f)*s2+(y+0.26f)*c2)/0.44f;
            sd=std::min(evalHeartSdf(x1,y1)*0.62f,evalHeartSdf(x2,y2)*0.44f);
          }
          if(sd<0.04f){
            const float edge=std::clamp((0.04f-sd)/0.07f,0.f,1.f);
            blend=std::clamp(edge*alphaMul,0.f,1.f);
            const float depth=std::clamp(-sd/0.55f,0.f,1.f);
            const float core=std::pow(depth,0.72f);
            const float shade=0.74f+0.26f*core;
            const float glow=0.68f*core*core;
            hr=std::clamp(cr*shade*(1.f-glow)+glow,0.f,1.f);
            hg=std::clamp(cg*shade*(1.f-glow)+glow,0.f,1.f);
            hb=std::clamp(cb*shade*(1.f-glow)+glow,0.f,1.f);
          }
        }
        if(blend>1e-3f){
          const size_t idx=(size_t(py)*size_t(cw)+size_t(px))*4;
          const float br=rgba[idx+0]/255.f;
          const float bg=rgba[idx+1]/255.f;
          const float bb=rgba[idx+2]/255.f;
          rgba[idx+0]=static_cast<unsigned char>(std::lround((br*(1.f-blend)+hr*blend)*255.f));
          rgba[idx+1]=static_cast<unsigned char>(std::lround((bg*(1.f-blend)+hg*blend)*255.f));
          rgba[idx+2]=static_cast<unsigned char>(std::lround((bb*(1.f-blend)+hb*blend)*255.f));
          // Preserve original alpha mask untouched!
          if(exportEyeBridge){
            eyeBridgeCanvas[idx+0]=static_cast<unsigned char>(std::lround(std::clamp(hr,0.f,1.f)*255.f));
            eyeBridgeCanvas[idx+1]=static_cast<unsigned char>(std::lround(std::clamp(hg,0.f,1.f)*255.f));
            eyeBridgeCanvas[idx+2]=static_cast<unsigned char>(std::lround(std::clamp(hb,0.f,1.f)*255.f));
            eyeBridgeCanvas[idx+3]=static_cast<unsigned char>(std::lround(std::clamp(blend,0.f,1.f)*255.f));
          }
        }
      }
    }
    if(exportEyeBridge)EiemEfmiBridge::ExportEyeOverlay(spec,cw,ch,eyeBridgeCanvas.data(),true);

    bool usedBc7=false;
    std::vector<unsigned char> encodedBc7;
    auto outTex=CreateBc7OrRgbaTexture(rgba.data(),cw,ch,kBaseMips,false,"EFF_HeartEyeBaseMap",(kBaseMips>1)?2:1,1,&usedBc7,&encodedBc7);
    if(usedBc7&&!encodedBc7.empty()&&!origTexName.empty()){
      SaveCompositeDiskCache(heartDiskKey,cw,ch,kBaseMips,false,encodedBc7);
    }
    if(outTex.Get()){
      if(tex.Get()&&api.objectDestroy){try{void* d[]={tex.Get()};Call(api.objectDestroy,nullptr,d);}catch(...){}}
      tex=std::move(outTex);
    }else{
      if(api.textureName){
        auto name=Ref::Make(il2cpp_string_new("EFF_HeartEyeBaseMap"),false);
        void* a[]={name.Get()};
        Call(api.textureName,tex.Get(),a);
      }
      void* ptr=rgba.data();
      int sz=int(size_t(cw)*size_t(ch)*4u);
      void* loadArgs[]={&ptr,&sz};
      Call(api.textureRaw,tex.Get(),loadArgs);
      if(api.textureFilter){int flt=1;void* a[]={&flt};Call(api.textureFilter,tex.Get(),a);}
      if(api.textureWrap){int wr=1;void* a[]={&wr};Call(api.textureWrap,tex.Get(),a);}
      unsigned char recalc=0,discardCpu=1;
      void* applyArgs[]={&recalc,&discardCpu};
      Call(api.textureApply,tex.Get(),applyArgs);
    }

    if(api.objectHideFlags){
      try{int hf=32;void* ha[]={&hf};Call(api.objectHideFlags,tex.Get(),ha);}catch(...){}
      if(RuntimeShapes::Alive(origTex)){
        try{
          int ohf=api.objectGetHideFlags?Scalar<int>(api.objectGetHideFlags,origTex):0;
          if((ohf&32)==0){int nhf=ohf|32;void* ha[]={&nhf};Call(api.objectHideFlags,origTex,ha);}
        }catch(...){}
      }
    }

    // Replace previous cached composite for this origTex if parameters changed
    if(found!=heartComposites.end()){
      if(found->second.composited.Get()&&RuntimeShapes::Alive(found->second.composited.Get())&&api.objectHideFlags){
        try{int hf=0;void* ha[]={&hf};Call(api.objectHideFlags,found->second.composited.Get(),ha);}catch(...){}
      }
    }else if(heartComposites.size()>=128){
      auto oldest=std::min_element(heartComposites.begin(),heartComposites.end(),
        [](const auto& a,const auto& b){return a.second.lastUsed<b.second.lastUsed;});
      if(oldest->second.composited.Get()&&RuntimeShapes::Alive(oldest->second.composited.Get())&&api.objectHideFlags){
        try{int hf=0;void* ha[]={&hf};Call(api.objectHideFlags,oldest->second.composited.Get(),ha);}catch(...){}
      }
      heartComposites.erase(oldest);
    }
    void* outPtr=tex.Get();
    compositeToTrueOrig.insert_or_assign(outPtr,Ref::Make(origTex,true));
    heartComposites.insert_or_assign(origTex,HeartCompositeEntry{Ref::Make(origTex,true),std::move(tex),spec,++compositeLruTick});
    Log("[HEART-BASEMAP-COMPOSITE] orig=%p out=%p %dx%d scale=%.2f alpha=%.2f flip=%d bc7=%d",
        origTex,outPtr,cw,ch,heartScale,alphaMul,int(flipY),int(usedBc7));
    return outPtr;
  }catch(const std::exception& e){
    if(activeChanged){try{void* a[]={prevRt};Call(compositeApi.rtSetActive,nullptr,a);}catch(...){}}
    if(rt&&RuntimeShapes::Alive(rt)){try{void* a[]={rt};Call(compositeApi.rtReleaseTemp,nullptr,a);}catch(...){}}
    static unsigned failures=0;
    if(failures++<5)Log("[HEART-BASEMAP-GAP] reason=%s",e.what());
    return nullptr;
  }

  } catch (const std::exception& eexNoexceptGuard) {
    static unsigned eexGuardHits = 0;  // first 8, then every 600th: never floods eff_log.txt
    if (eexGuardHits++ < 8 || eexGuardHits % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=%s", "CompositeHeartOnBaseMap", eexGuardHits, eexNoexceptGuard.what());
    return nullptr;
  } catch (...) {
    static unsigned eexGuardUnknown = 0;
    if (eexGuardUnknown++ < 8 || eexGuardUnknown % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=unknown", "CompositeHeartOnBaseMap", eexGuardUnknown);
    return nullptr;
  }
  return nullptr;
}

// GPU-blits any character's native face _BaseMap (up to 1024x1024) into a temporary RenderTexture,
// reads back RGBA8 pixels, alpha-blends built-in (Milk / Graffiti) and/or custom PNG/DDS layers onto it, and caches the result!

// Standalone pure-CPU EFMI bridge DDS exporter (1024x1024) — completely decoupled from Unity origTex lifetime!
// Guarantees eff_{hair,face,body}_overlay.dds ALWAYS exports immediately whenever a rule is active,
// even if Unity's native _BaseMap weak ref was unloaded or no vanilla renderer matched.
__declspec(noinline) void ExportOverlayBridgeStandalone(const std::string& spec) noexcept {
  const bool isHairSpec=(spec.find("procedural:hair_basemap")==0);
  const bool isBodySpec=(spec.find("procedural:body_basemap")==0);
  const bool isFaceSpec=(spec.find("procedural:face_basemap")==0);
  if(!isHairSpec&&!isBodySpec&&!isFaceSpec)return;
  const bool needBridge=isHairSpec?EiemEfmiBridge::ShouldExportHair(spec)
                       :isBodySpec?EiemEfmiBridge::ShouldExportBody(spec)
                                  :EiemEfmiBridge::ShouldExportFace(spec);
  if(!needBridge)return;
  auto parseParam=[&](const char* key,float fallback){
    const std::string k=std::string(key)+"=";
    size_t pos=0;
    while((pos=spec.find(k,pos))!=std::string::npos){
      if(pos==0||spec[pos-1]=='?'||spec[pos-1]=='&'){
        pos+=k.size();
        auto e=spec.find('&',pos);
        return EiemGlobalMaterials::ParseFloat(spec.substr(pos,e==std::string::npos?e:e-pos),fallback);
      }
      pos+=1;
    }
    return fallback;
  };
  const float scale=std::clamp(parseParam("size",1.0f),0.05f,2.0f);
  const float alphaMul=std::clamp(parseParam("alpha",1.0f),0.05f,1.5f);
  const bool flipY=(parseParam("flip",0.f)>0.5f);
  const float ox=std::clamp(parseParam("ox",0.f),-0.50f,0.50f);
  const float oy=std::clamp(parseParam("oy",0.f),-0.50f,0.50f);
  const float rotDeg=std::clamp(parseParam("rot",0.f),-180.f,180.f);
  const bool useGraf=(parseParam("graf",0.f)>0.5f);
  const bool useMilk=(parseParam("milk",0.f)>0.5f);
  const bool useHairMilk=(parseParam("hmilk",0.f)>0.5f);
  const bool useBodyMilk=(parseParam("bmilk",0.f)>0.5f);
  const bool useBodyGraf=(parseParam("bgraf",0.f)>0.5f);
  const bool tileWrap=(parseParam("tile",0.f)>0.5f);
  auto parseStrParam=[&](const char* key)->std::string{
    const std::string k=std::string(key)+"=";
    size_t pos=0;
    while((pos=spec.find(k,pos))!=std::string::npos){
      if(pos==0||spec[pos-1]=='?'||spec[pos-1]=='&'){
        pos+=k.size();
        auto e=spec.find('&',pos);
        return spec.substr(pos,e==std::string::npos?e:e-pos);
      }
      pos+=1;
    }
    return {};
  };
  std::string customTexPath=parseStrParam("tex");
  std::string bgTexPath=parseStrParam("bg_tex");
  std::string bmTexPath=parseStrParam("bm_tex");
  const bool useBodyTattoo=(spec.find("btat=1")!=std::string::npos); if(!useGraf&&!useMilk&&!useHairMilk&&!useBodyMilk&&!useBodyGraf&&!useBodyTattoo&&customTexPath.empty())return;

  auto decodePngMem=[](const unsigned char* bytes,size_t len,int& outW,int& outH,std::vector<unsigned char>& outRgba)->bool{
    outW=0;outH=0;outRgba.clear();
    if(!bytes||len==0)return false;
    struct ComGuard{
      HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
      ~ComGuard(){if(SUCCEEDED(hr))CoUninitialize();}
    } com;
    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))))return false;
    Microsoft::WRL::ComPtr<IWICStream> stream;
    Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
    UINT iw=0,ih=0;
    if(SUCCEEDED(factory->CreateStream(&stream))&&
       SUCCEEDED(stream->InitializeFromMemory(const_cast<BYTE*>(bytes),DWORD(len)))&&
       SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder))&&
       SUCCEEDED(decoder->GetFrame(0,&frame))&&
       SUCCEEDED(frame->GetSize(&iw,&ih))&&iw>0&&ih>0&&iw<=2048&&ih<=2048&&
       SUCCEEDED(factory->CreateFormatConverter(&conv))&&
       SUCCEEDED(conv->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))){
      outW=int(iw);outH=int(ih);
      outRgba.resize(size_t(outW)*size_t(outH)*4);
      if(SUCCEEDED(conv->CopyPixels(nullptr,UINT(outW*4),UINT(outRgba.size()),outRgba.data())))return true;
      outRgba.clear();
    }
    return false;
  };

  struct LayerView {
    const std::vector<unsigned char>* rgba=nullptr;
    int w=0,h=0;
    float alphaMul=1.f,scale=1.f,ox=0.f,oy=0.f,rotDeg=0.f;
    bool flipY=false,tileWrap=false,isBaked3D=false;
  };
  auto makeLayer=[&](const std::vector<unsigned char>* buf,int lw,int lh,const char* pfx)->LayerView{
    LayerView lv{buf,lw,lh,alphaMul,scale,ox,oy,rotDeg,flipY,tileWrap,false};
    if(pfx&&*pfx){
      const std::string p(pfx);
      lv.alphaMul=std::clamp(parseParam((p+"_a").c_str(),alphaMul),0.05f,1.5f);
      lv.scale=std::clamp(parseParam((p+"_s").c_str(),scale),0.05f,2.0f);
      lv.ox=std::clamp(parseParam((p+"_ox").c_str(),ox),-0.50f,0.50f);
      lv.oy=std::clamp(parseParam((p+"_oy").c_str(),oy),-0.50f,0.50f);
      lv.rotDeg=std::clamp(parseParam((p+"_r").c_str(),rotDeg),-180.f,180.f);
      lv.flipY=(parseParam((p+"_f").c_str(),flipY?1.f:0.f)>0.5f);
      lv.tileWrap=(parseParam((p+"_t").c_str(),tileWrap?1.f:0.f)>0.5f);
    }
    return lv;
  };
  std::vector<LayerView> layers;
  if(useMilk){
    static bool loaded=false; static int lw=0,lh=0; static std::vector<unsigned char> buf;
    if(!loaded){loaded=true;auto b=EiemFaceOverlayAssets::DecodeFaceMilkPng();decodePngMem(b.data(),b.size(),lw,lh,buf);}
    if(!buf.empty()&&lw>0&&lh>0)layers.push_back(makeLayer(&buf,lw,lh,nullptr));
  }
  if(useGraf){
    static bool loaded=false; static int lw=0,lh=0; static std::vector<unsigned char> buf;
    if(!loaded){loaded=true;auto b=EiemFaceOverlayAssets::DecodeFaceGraffitiPng();decodePngMem(b.data(),b.size(),lw,lh,buf);}
    if(!buf.empty()&&lw>0&&lh>0)layers.push_back(makeLayer(&buf,lw,lh,nullptr));
  }
  if(useHairMilk){
    static bool loaded=false; static int lw=0,lh=0; static std::vector<unsigned char> buf;
    if(!loaded){loaded=true;auto b=EiemFaceOverlayAssets::DecodeHairMilkPng();decodePngMem(b.data(),b.size(),lw,lh,buf);}
    if(!buf.empty()&&lw>0&&lh>0)layers.push_back(makeLayer(&buf,lw,lh,nullptr));
  }
  auto makeBakedLayer=[&](const std::vector<unsigned char>* buf,int lw,int lh,const char* pfx)->LayerView{
    LayerView lv=makeLayer(buf,lw,lh,pfx);
    lv.scale=1.f; lv.ox=0.f; lv.oy=0.f; lv.rotDeg=0.f; lv.flipY=false; lv.tileWrap=false; lv.isBaked3D=true;
    return lv;
  };
  if(useBodyGraf){
    bool pushedBaked=false;
    if(!bgTexPath.empty()){
      static std::string lastPath; static uint64_t lastStamp=0; static int bw=0,bh=0; static std::vector<unsigned char> bbuf;
      try{
        int wlen=MultiByteToWideChar(CP_UTF8,0,bgTexPath.c_str(),int(bgTexPath.size()),nullptr,0);
        std::wstring wpath(size_t(std::max(0,wlen)),L'\0');
        if(wlen>0)MultiByteToWideChar(CP_UTF8,0,bgTexPath.c_str(),int(bgTexPath.size()),wpath.data(),wlen);
        std::filesystem::path fpath(wpath);
        std::error_code ec;
        if(std::filesystem::is_regular_file(fpath,ec)){
          const auto fsz=std::filesystem::file_size(fpath,ec);
          const auto fwt=std::filesystem::last_write_time(fpath,ec);
          const uint64_t stamp=uint64_t(fsz)^(uint64_t(fwt.time_since_epoch().count())*1315423911ULL);
          if(lastPath==bgTexPath&&lastStamp==stamp&&!bbuf.empty()){
            layers.push_back(makeLayer(&bbuf,bw,bh,"bg"));
            pushedBaked=true;
          }else if(fsz>0&&fsz<=32*1024*1024){
            std::ifstream in(fpath,std::ios::binary);
            std::vector<unsigned char> fdata(static_cast<size_t>(fsz));
            if(in.read(reinterpret_cast<char*>(fdata.data()),std::streamsize(fsz))&&decodePngMem(fdata.data(),fdata.size(),bw,bh,bbuf)){
              lastPath=bgTexPath;lastStamp=stamp;
              layers.push_back(makeLayer(&bbuf,bw,bh,"bg"));
              pushedBaked=true;
            }
          }
        }
      }catch(...){}
    }
    if(!pushedBaked){
      static bool loaded=false; static int lw=0,lh=0; static std::vector<unsigned char> buf;
      if(!loaded){loaded=true;auto b=EiemFaceOverlayAssets::DecodeBodyGraffitiPng();decodePngMem(b.data(),b.size(),lw,lh,buf);}
      if(!buf.empty()&&lw>0&&lh>0)layers.push_back(makeLayer(&buf,lw,lh,"bg"));
    }
  }
  if(useBodyMilk){
    bool pushedBaked=false;
    if(!bmTexPath.empty()){
      static std::string lastPath; static uint64_t lastStamp=0; static int bw=0,bh=0; static std::vector<unsigned char> bbuf;
      try{
        int wlen=MultiByteToWideChar(CP_UTF8,0,bmTexPath.c_str(),int(bmTexPath.size()),nullptr,0);
        std::wstring wpath(size_t(std::max(0,wlen)),L'\0');
        if(wlen>0)MultiByteToWideChar(CP_UTF8,0,bmTexPath.c_str(),int(bmTexPath.size()),wpath.data(),wlen);
        std::filesystem::path fpath(wpath);
        std::error_code ec;
        if(std::filesystem::is_regular_file(fpath,ec)){
          const auto fsz=std::filesystem::file_size(fpath,ec);
          const auto fwt=std::filesystem::last_write_time(fpath,ec);
          const uint64_t stamp=uint64_t(fsz)^(uint64_t(fwt.time_since_epoch().count())*1315423911ULL);
          if(lastPath==bmTexPath&&lastStamp==stamp&&!bbuf.empty()){
            layers.push_back(makeLayer(&bbuf,bw,bh,"bm"));
            pushedBaked=true;
          }else if(fsz>0&&fsz<=32*1024*1024){
            std::ifstream in(fpath,std::ios::binary);
            std::vector<unsigned char> fdata(static_cast<size_t>(fsz));
            if(in.read(reinterpret_cast<char*>(fdata.data()),std::streamsize(fsz))&&decodePngMem(fdata.data(),fdata.size(),bw,bh,bbuf)){
              lastPath=bmTexPath;lastStamp=stamp;
              layers.push_back(makeLayer(&bbuf,bw,bh,"bm"));
              pushedBaked=true;
            }
          }
        }
      }catch(...){}
    }
    if(!pushedBaked){
      static bool loaded=false; static int lw=0,lh=0; static std::vector<unsigned char> buf;
      if(!loaded){loaded=true;auto b=EiemFaceOverlayAssets::DecodeBodyMilkPng();decodePngMem(b.data(),b.size(),lw,lh,buf);}
      if(!buf.empty()&&lw>0&&lh>0)layers.push_back(makeLayer(&buf,lw,lh,"bm"));
    }
  }
  std::vector<unsigned char> customBuf;
  int customW=0,customH=0;
  if(!customTexPath.empty()){
    try{
      int wlen=MultiByteToWideChar(CP_UTF8,0,customTexPath.c_str(),int(customTexPath.size()),nullptr,0);
      std::wstring wpath(size_t(std::max(0,wlen)),L'\0');
      if(wlen>0)MultiByteToWideChar(CP_UTF8,0,customTexPath.c_str(),int(customTexPath.size()),wpath.data(),wlen);
      std::filesystem::path fpath(wpath);
      std::error_code ec;
      if(std::filesystem::is_regular_file(fpath,ec)){
        const auto fsz=std::filesystem::file_size(fpath,ec);
        if(fsz>0&&fsz<=32*1024*1024){
          std::ifstream in(fpath,std::ios::binary);
          std::vector<unsigned char> fdata(static_cast<size_t>(fsz));
          if(in.read(reinterpret_cast<char*>(fdata.data()),std::streamsize(fsz))){
            // Non-DDS images (PNG/JPG/etc.) decoded via pure CPU WIC; DDS falls back to Unity path
            if(fdata.size()>=4&&std::memcmp(fdata.data(),"DDS ",4)!=0){
              if(decodePngMem(fdata.data(),fdata.size(),customW,customH,customBuf)&&!customBuf.empty()){
                layers.push_back(makeLayer(&customBuf,customW,customH,isBodySpec?"bc":nullptr));
              }
            }else{
              return; // let GPU DDS decoder inside CompositeFaceOverlayOnBaseMap handle custom .dds
            }
          }
        }
      }
    }catch(...){}
  }
  const bool hasBodyTattoo=(spec.find("btat=1")!=std::string::npos);
  if(layers.empty()&&!hasBodyTattoo)return;

  constexpr int cw=1024,ch=1024;
  std::vector<unsigned char> bridgeCanvas(size_t(cw)*size_t(ch)*4,0);
  for(const auto& lv:layers){
    const float rad=lv.rotDeg*3.14159265f/180.f;
    const float cs=std::cos(rad),sn=std::sin(rad);
    const float aspect=float(lv.w)/float(std::max(1,lv.h));
    for(int y=0;y<ch;++y){
      const float vNorm=(float(y)+0.5f)/float(ch);
      const float dy=(vNorm-0.5f-lv.oy)/lv.scale;
      for(int x=0;x<cw;++x){
        const float uNorm=(float(x)+0.5f)/float(cw);
        const float dx=(uNorm-0.5f-lv.ox)/lv.scale;
        float su=dx*cs+dy*sn;
        float sv=-dx*sn+dy*cs;
        su=su/aspect+0.5f;
        sv=sv+0.5f;
        if(lv.flipY)sv=1.f-sv;
        if(lv.tileWrap){
          su=su-std::floor(su);
          sv=sv-std::floor(sv);
        }else if(su<0.f||su>=1.f||sv<0.f||sv>=1.f){
          continue;
        }
        const float fx=su*float(lv.w)-0.5f;
        const float fy=(1.f-sv)*float(lv.h)-0.5f;
        int x0=int(std::floor(fx)),y0=int(std::floor(fy));
        const float tx=fx-float(x0),ty=fy-float(y0);
        int x1=x0+1,y1=y0+1;
        if(lv.tileWrap){
          x0=(x0%lv.w+lv.w)%lv.w; x1=(x1%lv.w+lv.w)%lv.w;
          y0=(y0%lv.h+lv.h)%lv.h; y1=(y1%lv.h+lv.h)%lv.h;
        }else{
          x0=std::clamp(x0,0,lv.w-1); x1=std::clamp(x1,0,lv.w-1);
          y0=std::clamp(y0,0,lv.h-1); y1=std::clamp(y1,0,lv.h-1);
        }
        const auto& src=*lv.rgba;
        const size_t i00=(size_t(y0)*size_t(lv.w)+size_t(x0))*4;
        const size_t i10=(size_t(y0)*size_t(lv.w)+size_t(x1))*4;
        const size_t i01=(size_t(y1)*size_t(lv.w)+size_t(x0))*4;
        const size_t i11=(size_t(y1)*size_t(lv.w)+size_t(x1))*4;
        auto bilerp=[&](int chIdx){
          const float v0=src[i00+chIdx]*(1.f-tx)+src[i10+chIdx]*tx;
          const float v1=src[i01+chIdx]*(1.f-tx)+src[i11+chIdx]*tx;
          return (v0*(1.f-ty)+v1*ty)/255.f;
        };
        const float ha=bilerp(3);
        const float blend=std::clamp(ha*lv.alphaMul,0.f,1.f);
        if(blend<=1e-4f)continue;
        const float hr=bilerp(0),hg=bilerp(1),hb=bilerp(2);
        const size_t idx=(size_t(y)*size_t(cw)+size_t(x))*4;
        const float da=bridgeCanvas[idx+3]/255.f;
        const float outA=blend+da*(1.f-blend);
        if(outA>1e-4f){
          const float dr=bridgeCanvas[idx+0]/255.f;
          const float dg=bridgeCanvas[idx+1]/255.f;
          const float db=bridgeCanvas[idx+2]/255.f;
          bridgeCanvas[idx+0]=static_cast<unsigned char>(std::lround(std::clamp((hr*blend+dr*da*(1.f-blend))/outA,0.f,1.f)*255.f));
          bridgeCanvas[idx+1]=static_cast<unsigned char>(std::lround(std::clamp((hg*blend+dg*da*(1.f-blend))/outA,0.f,1.f)*255.f));
          bridgeCanvas[idx+2]=static_cast<unsigned char>(std::lround(std::clamp((hb*blend+db*da*(1.f-blend))/outA,0.f,1.f)*255.f));
          bridgeCanvas[idx+3]=static_cast<unsigned char>(std::lround(std::clamp(outA,0.f,1.f)*255.f));
        }
      }
    }
  }
  if(hasBodyTattoo)CompositeBodyTattooLayer(spec,cw,ch,nullptr,&bridgeCanvas);
  if(isHairSpec)EiemEfmiBridge::ExportHairOverlay(spec,cw,ch,bridgeCanvas.data(),true);
  else if(isBodySpec)EiemEfmiBridge::ExportBodyOverlay(spec,cw,ch,bridgeCanvas.data(),true);
  else EiemEfmiBridge::ExportFaceOverlay(spec,cw,ch,bridgeCanvas.data(),true);
}

inline bool IsFaceOverlayCached(void* origTex,const std::string& spec) noexcept {
  origTex=UnwrapOriginalBaseMap(origTex);
  if(!RuntimeShapes::Alive(origTex))return false;
  auto found=faceComposites.find(MakeFaceCompositeKey(origTex,spec));
  return (found!=faceComposites.end()&&found->second.params==spec&&
          found->second.origWeak.Get()==origTex&&
          RuntimeShapes::Alive(found->second.composited.Get()));
}

__declspec(noinline) void* CompositeFaceOverlayOnBaseMap(void* origTex,const std::string& spec) noexcept {
  try {
  origTex=UnwrapOriginalBaseMap(origTex);
  if(!RuntimeShapes::Alive(origTex)||!EnsureCompositeApi())return nullptr;
  for(auto it=faceComposites.begin();it!=faceComposites.end();){
    if(it->second.origWeak.Get()!=it->first.origTex||!RuntimeShapes::Alive(it->first.origTex)){
      // Do NOT DestroyImmediate: a live material may still bind composited after map switch!
      // Clear DontUnloadUnusedAsset so Unity reclaims it automatically once unreferenced.
      if(it->second.composited.Get()&&RuntimeShapes::Alive(it->second.composited.Get())&&api.objectHideFlags){
        try{int hf=0;void* ha[]={&hf};Call(api.objectHideFlags,it->second.composited.Get(),ha);}catch(...){}
      }
      it=faceComposites.erase(it);
    }else ++it;
  }
  const bool isHairSpecEarly=(spec.find("procedural:hair_basemap")==0);
  const bool isBodyWetSpec=(spec.find("procedural:body_wetmap")==0);
  const bool isBodySpecEarly=(spec.find("procedural:body_basemap")==0)||isBodyWetSpec;
  const bool needBridgeEarly=false; // Direction B: never bypass faceComposites cache
  const FaceCompositeKey fkey=MakeFaceCompositeKey(origTex,spec);
  auto found=faceComposites.find(fkey);
  if(!needBridgeEarly&&found!=faceComposites.end()&&found->second.params==spec&&
     found->second.composited.Get()&&RuntimeShapes::Alive(found->second.composited.Get())){
    found->second.lastUsed=++compositeLruTick;
    return found->second.composited.Get();
  }
  auto parseParam=[&](const char* key,float fallback){
    const std::string k=std::string(key)+"=";
    size_t pos=0;
    while((pos=spec.find(k,pos))!=std::string::npos){
      if(pos==0||spec[pos-1]=='?'||spec[pos-1]=='&'){
        pos+=k.size();
        auto e=spec.find('&',pos);
        return EiemGlobalMaterials::ParseFloat(spec.substr(pos,e==std::string::npos?e:e-pos),fallback);
      }
      pos+=1;
    }
    return fallback;
  };
  const float scale=std::clamp(parseParam("size",1.0f),0.05f,2.0f);
  const float alphaMul=std::clamp(parseParam("alpha",1.0f),0.05f,1.5f);
  const bool flipY=(parseParam("flip",0.f)>0.5f);
  const float ox=std::clamp(parseParam("ox",0.f),-0.50f,0.50f);
  const float oy=std::clamp(parseParam("oy",0.f),-0.50f,0.50f);
  const float rotDeg=std::clamp(parseParam("rot",0.f),-180.f,180.f);
  const bool useGraf=(parseParam("graf",0.f)>0.5f);
  const bool useMilk=(parseParam("milk",0.f)>0.5f);
  const bool useHairMilk=(parseParam("hmilk",0.f)>0.5f);
  const bool useBodyMilk=(parseParam("bmilk",0.f)>0.5f);
  const bool useBodyGraf=(parseParam("bgraf",0.f)>0.5f);
  const bool tileWrap=(parseParam("tile",0.f)>0.5f);
  auto parseStrParam=[&](const char* key)->std::string{
    const std::string k=std::string(key)+"=";
    size_t pos=0;
    while((pos=spec.find(k,pos))!=std::string::npos){
      if(pos==0||spec[pos-1]=='?'||spec[pos-1]=='&'){
        pos+=k.size();
        auto e=spec.find('&',pos);
        return spec.substr(pos,e==std::string::npos?e:e-pos);
      }
      pos+=1;
    }
    return {};
  };
  std::string customTexPath=parseStrParam("tex");
  std::string bgTexPath=parseStrParam("bg_tex");
  std::string bmTexPath=parseStrParam("bm_tex");
  std::string bcTexPath=parseStrParam("bc_tex");
  const int milkDensity=std::clamp(int(parseParam("bm_den",1.f)+0.5f),0,2);
  const int grafStyle=std::clamp(int(parseParam("bg_sty",0.f)+0.5f),0,2);
  const bool useBodyTattoo=(spec.find("btat=1")!=std::string::npos); if(!useGraf&&!useMilk&&!useHairMilk&&!useBodyMilk&&!useBodyGraf&&!useBodyTattoo&&customTexPath.empty())return nullptr;

  int origWEarly=1024,origHEarly=1024;
  std::string origTexName;
  try{
    namespace R=FullResourceReload;
    if(R::api.width&&R::api.height){
      origWEarly=Scalar<int>(R::api.width,origTex);
      origHEarly=Scalar<int>(R::api.height,origTex);
    }
    origTexName=String(Call(RuntimeShapes::api.name,origTex));
  }catch(...){}
  std::string faceDiskKey="face_v1|"+origTexName+"|"+std::to_string(origWEarly)+"x"+std::to_string(origHEarly)+"|"+spec+
                          "|tex="+CompositeFileStampUtf8(customTexPath)+
                          "|bg="+CompositeFileStampUtf8(bgTexPath)+
                          "|bm="+CompositeFileStampUtf8(bmTexPath)+
                          "|bc="+CompositeFileStampUtf8(bcTexPath)+
                          "|m3d="+CompositeFileStampUtf8(parseStrParam("m3d"))+
                          "|btat_tex="+CompositeFileStampUtf8(parseStrParam("btat_tex"));
  if(useBodyTattoo){
    const int btatPat=std::clamp(int(std::lround(parseParam("btat_pat",1.f))),0,11);
    faceDiskKey+="|btat_tpl="+CompositeFileStampPath(ResolveGlowTemplatePath(btatPat));
  }
  if(!origTexName.empty()){
    int dcW=0,dcH=0,dcMips=0;bool dcLin=false;std::vector<unsigned char> dcBc7;
    if(LoadCompositeDiskCache(faceDiskKey,dcW,dcH,dcMips,dcLin,dcBc7)){
      auto cachedTex=UploadRawBc7Texture(dcBc7,dcW,dcH,dcMips,dcLin,"EFF_FaceOverlayBaseMap",(dcMips>1)?2:1,1);
      if(cachedTex.Get()){
        if(api.objectHideFlags){
          try{int hf=32;void* ha[]={&hf};Call(api.objectHideFlags,cachedTex.Get(),ha);}catch(...){}
          if(RuntimeShapes::Alive(origTex)){
            try{
              int ohf=api.objectGetHideFlags?Scalar<int>(api.objectGetHideFlags,origTex):0;
              if((ohf&32)==0){int nhf=ohf|32;void* ha[]={&nhf};Call(api.objectHideFlags,origTex,ha);}
            }catch(...){}
          }
        }
        if(found!=faceComposites.end()){
          if(found->second.composited.Get()&&RuntimeShapes::Alive(found->second.composited.Get())&&api.objectHideFlags){
            try{int hf=0;void* ha[]={&hf};Call(api.objectHideFlags,found->second.composited.Get(),ha);}catch(...){}
          }
        }else if(faceComposites.size()>=64){
          auto oldest=std::min_element(faceComposites.begin(),faceComposites.end(),
            [](const auto& a,const auto& b){return a.second.lastUsed<b.second.lastUsed;});
          if(oldest->second.composited.Get()&&RuntimeShapes::Alive(oldest->second.composited.Get())&&api.objectHideFlags){
            try{int hf=0;void* ha[]={&hf};Call(api.objectHideFlags,oldest->second.composited.Get(),ha);}catch(...){}
          }
          faceComposites.erase(oldest);
        }
        void* outPtr=cachedTex.Get();
        compositeToTrueOrig.insert_or_assign(outPtr,Ref::Make(origTex,true));
        faceComposites.insert_or_assign(fkey,HeartCompositeEntry{Ref::Make(origTex,true),std::move(cachedTex),spec,++compositeLruTick});
        Log("[FACE-BASEMAP-COMPOSITE] orig=%p(%dx%d) out=%p %dx%d cache=disk bc7=1",
            origTex,origWEarly,origHEarly,outPtr,dcW,dcH);
        return outPtr;
      }
    }
  }

  auto decodePngMem=[](const unsigned char* bytes,size_t len,int& outW,int& outH,std::vector<unsigned char>& outRgba)->bool{
    outW=0;outH=0;outRgba.clear();
    if(!bytes||len==0)return false;
    struct ComGuard{
      HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
      ~ComGuard(){if(SUCCEEDED(hr))CoUninitialize();}
    } com;
    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))))return false;
    Microsoft::WRL::ComPtr<IWICStream> stream;
    Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
    UINT iw=0,ih=0;
    if(SUCCEEDED(factory->CreateStream(&stream))&&
       SUCCEEDED(stream->InitializeFromMemory(const_cast<BYTE*>(bytes),DWORD(len)))&&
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

  struct LayerView {
    const std::vector<unsigned char>* rgba=nullptr;
    int w=0,h=0;
    float alphaMul=1.f,scale=1.f,ox=0.f,oy=0.f,rotDeg=0.f;
    bool flipY=false,tileWrap=false,isBaked3D=false;
  };
  auto makeLayer=[&](const std::vector<unsigned char>* buf,int lw,int lh,const char* pfx)->LayerView{
    LayerView lv{buf,lw,lh,alphaMul,scale,ox,oy,rotDeg,flipY,tileWrap,false};
    if(pfx&&*pfx){
      const std::string p(pfx);
      lv.alphaMul=std::clamp(parseParam((p+"_a").c_str(),alphaMul),0.05f,1.5f);
      lv.scale=std::clamp(parseParam((p+"_s").c_str(),scale),0.05f,2.0f);
      lv.ox=std::clamp(parseParam((p+"_ox").c_str(),ox),-0.50f,0.50f);
      lv.oy=std::clamp(parseParam((p+"_oy").c_str(),oy),-0.50f,0.50f);
      lv.rotDeg=std::clamp(parseParam((p+"_r").c_str(),rotDeg),-180.f,180.f);
      lv.flipY=(parseParam((p+"_f").c_str(),flipY?1.f:0.f)>0.5f);
      lv.tileWrap=(parseParam((p+"_t").c_str(),tileWrap?1.f:0.f)>0.5f);
    }
    return lv;
  };
  std::vector<LayerView> layers;

  auto loadDiskOverlayPng=[&](const wchar_t* subDir,const wchar_t* fname,int& outW,int& outH,std::vector<unsigned char>& outRgba)->bool{
    std::error_code ec;
    std::filesystem::path cands[1]={
      RuntimeControls::panel.globalMaterials.configPath.parent_path()/subDir/fname
    };
    for(const auto& p:cands){
      if(!p.empty()&&std::filesystem::is_regular_file(p,ec)){
        const auto fsz=std::filesystem::file_size(p,ec);
        if(!ec&&fsz>0&&fsz<=32*1024*1024){
          std::ifstream in(p,std::ios::binary);
          std::vector<unsigned char> buf(static_cast<size_t>(fsz));
          if(in.read(reinterpret_cast<char*>(buf.data()),std::streamsize(fsz))&&decodePngMem(buf.data(),buf.size(),outW,outH,outRgba)){
            return true;
          }
        }
      }
    }
    return false;
  };

  if(useMilk){
    static bool milkLoaded=false;
    static int milkW=0,milkH=0;
    static std::vector<unsigned char> milkRgba;
    if(!milkLoaded){
      milkLoaded=true;
      if(!loadDiskOverlayPng(L"face_overlays",L"face_milk_2k.png",milkW,milkH,milkRgba)&&!loadDiskOverlayPng(L"face_overlays",L"face_milk_1024.png",milkW,milkH,milkRgba)){
        auto mb=EiemFaceOverlayAssets::DecodeFaceMilkPng();decodePngMem(mb.data(),mb.size(),milkW,milkH,milkRgba);
      }
    }
    if(!milkRgba.empty()&&milkW>0&&milkH>0)layers.push_back(makeLayer(&milkRgba,milkW,milkH,nullptr));
  }
  if(useGraf){
    static bool grafLoaded=false;
    static int grafW=0,grafH=0;
    static std::vector<unsigned char> grafRgba;
    if(!grafLoaded){
      grafLoaded=true;
      if(!loadDiskOverlayPng(L"face_overlays",L"face_graffiti_2k.png",grafW,grafH,grafRgba)&&!loadDiskOverlayPng(L"face_overlays",L"face_graffiti_1024.png",grafW,grafH,grafRgba)){
        auto gb=EiemFaceOverlayAssets::DecodeFaceGraffitiPng();decodePngMem(gb.data(),gb.size(),grafW,grafH,grafRgba);
      }
    }
    if(!grafRgba.empty()&&grafW>0&&grafH>0)layers.push_back(makeLayer(&grafRgba,grafW,grafH,nullptr));
  }
  if(useHairMilk){
    static bool hairMilkLoaded=false;
    static int hairMilkW=0,hairMilkH=0;
    static std::vector<unsigned char> hairMilkRgba;
    if(!hairMilkLoaded){
      hairMilkLoaded=true;
      if(!loadDiskOverlayPng(L"hair_overlays",L"hair_milk_2k.png",hairMilkW,hairMilkH,hairMilkRgba)&&!loadDiskOverlayPng(L"hair_overlays",L"hair_milk_1024.png",hairMilkW,hairMilkH,hairMilkRgba)){
        auto hmb=EiemFaceOverlayAssets::DecodeHairMilkPng();decodePngMem(hmb.data(),hmb.size(),hairMilkW,hairMilkH,hairMilkRgba);
      }
    }
    if(!hairMilkRgba.empty()&&hairMilkW>0&&hairMilkH>0)layers.push_back(makeLayer(&hairMilkRgba,hairMilkW,hairMilkH,nullptr));
  }
  auto makeBakedLayer=[&](const std::vector<unsigned char>* buf,int lw,int lh,const char* pfx)->LayerView{
    LayerView lv=makeLayer(buf,lw,lh,pfx);
    lv.scale=1.f; lv.ox=0.f; lv.oy=0.f; lv.rotDeg=0.f; lv.flipY=false; lv.tileWrap=false; lv.isBaked3D=true;
    return lv;
  };
  if(useBodyGraf){
    bool pushedBaked=false;
    if(!bgTexPath.empty()){
      struct CachedBakedBg {
        std::string path;
        uint64_t stamp=0;
        int w=0,h=0;
        std::vector<unsigned char> rgba;
      };
      static CachedBakedBg bakedBgCache;
      try{
        int wlen=MultiByteToWideChar(CP_UTF8,0,bgTexPath.c_str(),int(bgTexPath.size()),nullptr,0);
        std::wstring wpath(size_t(std::max(0,wlen)),L'\0');
        if(wlen>0)MultiByteToWideChar(CP_UTF8,0,bgTexPath.c_str(),int(bgTexPath.size()),wpath.data(),wlen);
        std::filesystem::path fpath(wpath);
        std::error_code ec;
        if(std::filesystem::is_regular_file(fpath,ec)){
          const auto fsz=std::filesystem::file_size(fpath,ec);
          const auto fwt=std::filesystem::last_write_time(fpath,ec);
          const uint64_t stamp=uint64_t(fsz)^(uint64_t(fwt.time_since_epoch().count())*1315423911ULL);
          if(bakedBgCache.path==bgTexPath&&bakedBgCache.stamp==stamp&&!bakedBgCache.rgba.empty()){
            layers.push_back(makeBakedLayer(&bakedBgCache.rgba,bakedBgCache.w,bakedBgCache.h,"bg"));
            pushedBaked=true;
          }else if(fsz>0&&fsz<=32*1024*1024){
            std::ifstream in(fpath,std::ios::binary);
            std::vector<unsigned char> fdata(static_cast<size_t>(fsz));
            if(in.read(reinterpret_cast<char*>(fdata.data()),std::streamsize(fsz))){
              int bw=0,bh=0;
              std::vector<unsigned char> brgba;
              if(decodePngMem(fdata.data(),fdata.size(),bw,bh,brgba)){
                bakedBgCache.path=bgTexPath;bakedBgCache.stamp=stamp;
                bakedBgCache.w=bw;bakedBgCache.h=bh;bakedBgCache.rgba=std::move(brgba);
                layers.push_back(makeBakedLayer(&bakedBgCache.rgba,bakedBgCache.w,bakedBgCache.h,"bg"));
                pushedBaked=true;
              }
            }
          }
        }
      }catch(...){}
    }
    if(!pushedBaked){
      static int bodyGrafLoadedSty=-1;
      static int bodyGrafW=0,bodyGrafH=0;
      static std::vector<unsigned char> bodyGrafRgba;
      if(bodyGrafLoadedSty!=grafStyle){
        bodyGrafLoadedSty=grafStyle;
        bodyGrafW=0;bodyGrafH=0;bodyGrafRgba.clear();
        const wchar_t* gf=(grafStyle==1)?L"body_graffiti_preset_4k.png":((grafStyle==2)?L"body_graffiti_qos_4k.png":L"body_graffiti_simple_4k.png");
        if(!loadDiskOverlayPng(L"body_overlays",gf,bodyGrafW,bodyGrafH,bodyGrafRgba)&&(grafStyle!=0||!loadDiskOverlayPng(L"body_overlays",L"body_graffiti_1024.png",bodyGrafW,bodyGrafH,bodyGrafRgba))){
          auto bgb=EiemFaceOverlayAssets::DecodeBodyGraffitiPng();decodePngMem(bgb.data(),bgb.size(),bodyGrafW,bodyGrafH,bodyGrafRgba);
        }
      }
      if(!bodyGrafRgba.empty()&&bodyGrafW>0&&bodyGrafH>0)layers.push_back(makeLayer(&bodyGrafRgba,bodyGrafW,bodyGrafH,"bg"));
    }
  }
  if(useBodyMilk){
    bool pushedBaked=false;
    if(!bmTexPath.empty()){
      struct CachedBakedBm {
        std::string path;
        uint64_t stamp=0;
        int w=0,h=0;
        std::vector<unsigned char> rgba;
      };
      static CachedBakedBm bakedBmCache;
      try{
        int wlen=MultiByteToWideChar(CP_UTF8,0,bmTexPath.c_str(),int(bmTexPath.size()),nullptr,0);
        std::wstring wpath(size_t(std::max(0,wlen)),L'\0');
        if(wlen>0)MultiByteToWideChar(CP_UTF8,0,bmTexPath.c_str(),int(bmTexPath.size()),wpath.data(),wlen);
        std::filesystem::path fpath(wpath);
        std::error_code ec;
        if(std::filesystem::is_regular_file(fpath,ec)){
          const auto fsz=std::filesystem::file_size(fpath,ec);
          const auto fwt=std::filesystem::last_write_time(fpath,ec);
          const uint64_t stamp=uint64_t(fsz)^(uint64_t(fwt.time_since_epoch().count())*1315423911ULL);
          if(bakedBmCache.path==bmTexPath&&bakedBmCache.stamp==stamp&&!bakedBmCache.rgba.empty()){
            layers.push_back(makeBakedLayer(&bakedBmCache.rgba,bakedBmCache.w,bakedBmCache.h,"bm"));
            pushedBaked=true;
          }else if(fsz>0&&fsz<=32*1024*1024){
            std::ifstream in(fpath,std::ios::binary);
            std::vector<unsigned char> fdata(static_cast<size_t>(fsz));
            if(in.read(reinterpret_cast<char*>(fdata.data()),std::streamsize(fsz))){
              int bw=0,bh=0;
              std::vector<unsigned char> brgba;
              if(decodePngMem(fdata.data(),fdata.size(),bw,bh,brgba)){
                bakedBmCache.path=bmTexPath;bakedBmCache.stamp=stamp;
                bakedBmCache.w=bw;bakedBmCache.h=bh;bakedBmCache.rgba=std::move(brgba);
                layers.push_back(makeBakedLayer(&bakedBmCache.rgba,bakedBmCache.w,bakedBmCache.h,"bm"));
                pushedBaked=true;
              }
            }
          }
        }
      }catch(...){}
    }
    if(!pushedBaked){
      static int bodyMilkLoadedDen=-1;
      static int bodyMilkW=0,bodyMilkH=0;
      static std::vector<unsigned char> bodyMilkRgba;
      if(bodyMilkLoadedDen!=milkDensity){
        bodyMilkLoadedDen=milkDensity;
        bodyMilkW=0;bodyMilkH=0;bodyMilkRgba.clear();
        const wchar_t* mf=(milkDensity==1)?L"body_milk_medium_4k.png":((milkDensity==2)?L"body_milk_heavy_4k.png":L"body_milk_light_4k.png");
        if(!loadDiskOverlayPng(L"body_overlays",mf,bodyMilkW,bodyMilkH,bodyMilkRgba)&&(milkDensity!=0||!loadDiskOverlayPng(L"body_overlays",L"body_milk_1024.png",bodyMilkW,bodyMilkH,bodyMilkRgba))){
          auto bmb=EiemFaceOverlayAssets::DecodeBodyMilkPng();decodePngMem(bmb.data(),bmb.size(),bodyMilkW,bodyMilkH,bodyMilkRgba);
        }
      }
      if(!bodyMilkRgba.empty()&&bodyMilkW>0&&bodyMilkH>0)layers.push_back(makeLayer(&bodyMilkRgba,bodyMilkW,bodyMilkH,"bm"));
    }
  }

  void* rt=nullptr;
  void* prevRt=nullptr;
  bool activeChanged=false;
  try{
    namespace R=FullResourceReload;
    int origW=1024,origH=1024;
    if(R::api.width&&R::api.height){
      origW=Scalar<int>(R::api.width,origTex);
      origH=Scalar<int>(R::api.height,origTex);
    }
    const bool hasBodyTattooEarly=(spec.find("btat=1")!=std::string::npos);
    int bakedMaxDim=0;
    for(const auto& lv:layers){if(lv.isBaked3D)bakedMaxDim=std::max(bakedMaxDim,std::max(lv.w,lv.h));}
    const bool isLodMat=(spec.find("&lod=1")!=std::string::npos);
    const int kMinBody=isLodMat?1024:2048;
    const int kMaxCap=isLodMat?1024:4096;
    int cw=std::clamp(origW,128,kMaxCap);
    int ch=std::clamp(origH,128,kMaxCap);
    if((hasBodyTattooEarly||isBodySpecEarly)&&cw<kMinBody&&ch<kMinBody&&origW>0&&origH>0){
      const float up=float(kMinBody)/float(std::max(origW,origH));
      cw=std::clamp(int(std::lround(float(origW)*up)),128,kMinBody);
      ch=std::clamp(int(std::lround(float(origH)*up)),128,kMinBody);
    }else if(origW>0&&origH>0&&(origW>kMaxCap||origH>kMaxCap)){
      const float sc=float(kMaxCap)/float(std::max(origW,origH));
      cw=std::clamp(int(std::lround(float(origW)*sc)),128,kMaxCap);
      ch=std::clamp(int(std::lround(float(origH)*sc)),128,kMaxCap);
    }

    bool pushedCustomBaked=false;
    if(isBodySpecEarly&&!bcTexPath.empty()){
      struct CachedBakedBc {
        std::string path;
        uint64_t stamp=0;
        int w=0,h=0;
        std::vector<unsigned char> rgba;
      };
      static CachedBakedBc bakedBcCache;
      try{
        int wlen=MultiByteToWideChar(CP_UTF8,0,bcTexPath.c_str(),int(bcTexPath.size()),nullptr,0);
        std::wstring wpath(size_t(std::max(0,wlen)),L'\0');
        if(wlen>0)MultiByteToWideChar(CP_UTF8,0,bcTexPath.c_str(),int(bcTexPath.size()),wpath.data(),wlen);
        std::filesystem::path fpath(wpath);
        std::error_code ec;
        if(std::filesystem::is_regular_file(fpath,ec)){
          const auto fsz=std::filesystem::file_size(fpath,ec);
          const auto fwt=std::filesystem::last_write_time(fpath,ec);
          const uint64_t stamp=uint64_t(fsz)^(uint64_t(fwt.time_since_epoch().count())*1315423911ULL);
          if(bakedBcCache.path==bcTexPath&&bakedBcCache.stamp==stamp&&!bakedBcCache.rgba.empty()){
            layers.push_back(makeBakedLayer(&bakedBcCache.rgba,bakedBcCache.w,bakedBcCache.h,"bc"));
            pushedCustomBaked=true;
          }else if(fsz>0&&fsz<=32*1024*1024){
            std::ifstream in(fpath,std::ios::binary);
            std::vector<unsigned char> fdata(static_cast<size_t>(fsz));
            if(in.read(reinterpret_cast<char*>(fdata.data()),std::streamsize(fsz))){
              int bw=0,bh=0;
              std::vector<unsigned char> brgba;
              if(decodePngMem(fdata.data(),fdata.size(),bw,bh,brgba)){
                bakedBcCache.path=bcTexPath;bakedBcCache.stamp=stamp;
                bakedBcCache.w=bw;bakedBcCache.h=bh;bakedBcCache.rgba=std::move(brgba);
                layers.push_back(makeBakedLayer(&bakedBcCache.rgba,bakedBcCache.w,bakedBcCache.h,"bc"));
                pushedCustomBaked=true;
              }
            }
          }
        }
      }catch(...){}
    }
    if(!pushedCustomBaked&&!customTexPath.empty()){
      struct CachedFaceOverlay {
        std::string path;
        uint64_t stamp=0;
        int w=0,h=0;
        std::vector<unsigned char> rgba;
      };
      static CachedFaceOverlay faceOverlayCache;
      try{
        int wlen=MultiByteToWideChar(CP_UTF8,0,customTexPath.c_str(),int(customTexPath.size()),nullptr,0);
        std::wstring wpath(size_t(std::max(0,wlen)),L'\0');
        if(wlen>0)MultiByteToWideChar(CP_UTF8,0,customTexPath.c_str(),int(customTexPath.size()),wpath.data(),wlen);
        std::filesystem::path fpath(wpath);
        std::error_code ec;
        if(std::filesystem::is_regular_file(fpath,ec)){
          const auto fsz=std::filesystem::file_size(fpath,ec);
          const auto fwt=std::filesystem::last_write_time(fpath,ec);
          const uint64_t stamp=uint64_t(fsz)^(uint64_t(fwt.time_since_epoch().count())*1315423911ULL);
          if(faceOverlayCache.path==customTexPath&&faceOverlayCache.stamp==stamp&&!faceOverlayCache.rgba.empty()){
            layers.push_back(makeLayer(&faceOverlayCache.rgba,faceOverlayCache.w,faceOverlayCache.h,isBodySpecEarly?"bc":nullptr));
          }else if(fsz>0&&fsz<=32*1024*1024){
            std::ifstream in(fpath,std::ios::binary);
            std::vector<unsigned char> fdata(static_cast<size_t>(fsz));
            if(in.read(reinterpret_cast<char*>(fdata.data()),std::streamsize(fsz))){
              std::vector<unsigned char> decoded;
              int dw=0,dh=0;
              if(fdata.size()>=4&&std::memcmp(fdata.data(),"DDS ",4)==0){
                auto layout=EiemDdsTexture::ParseAny(fdata,fdata.size());
                if(layout.width>0&&layout.height>0&&layout.offset<fdata.size()){
                  auto ddsTex=Ref::Make(il2cpp_object_new(api.textureClass),false);
                  if(ddsTex.Get()){
                    int dfmt=layout.format,dmips=1;
                    unsigned char dlin=0,duninit=0;
                    if(api.textureCtor6){void* a[]={&layout.width,&layout.height,&dfmt,&dmips,&dlin,&duninit};Call(api.textureCtor6,ddsTex.Get(),a);}
                    else{void* a[]={&layout.width,&layout.height,&dfmt,&dmips,&dlin};Call(api.textureCtor,ddsTex.Get(),a);}
                    void* dptr=fdata.data()+layout.offset;
                    int dsz=int(fdata.size()-layout.offset);
                    void* la[]={&dptr,&dsz};Call(api.textureRaw,ddsTex.Get(),la);
                    unsigned char dr=0,dd=1;void* aa[]={&dr,&dd};Call(api.textureApply,ddsTex.Get(),aa);
                    dw=std::clamp(int(layout.width),16,1024);
                    dh=std::clamp(int(layout.height),16,1024);
                    int ddepth=0,drtFmt=0,drtRw=2;
                    void* drt=nullptr;
                    if(compositeApi.rtGetTemp5){void* a[]={&dw,&dh,&ddepth,&drtFmt,&drtRw};drt=Call(compositeApi.rtGetTemp5,nullptr,a);}
                    else if(compositeApi.rtGetTemp3){void* a[]={&dw,&dh,&ddepth};drt=Call(compositeApi.rtGetTemp3,nullptr,a);}
                    else{void* a[]={&dw,&dh};drt=Call(compositeApi.rtGetTemp2,nullptr,a);}
                    if(RuntimeShapes::Alive(drt)){
                      void* ba[]={ddsTex.Get(),drt};Call(compositeApi.gfxBlit,nullptr,ba);
                      void* pRt=Call(compositeApi.rtGetActive,nullptr);
                      void* sa[]={drt};Call(compositeApi.rtSetActive,nullptr,sa);
                      auto tmp=Ref::Make(il2cpp_object_new(api.textureClass),false);
                      if(tmp.Get()){
                        int tfmt=4,tmips=1;unsigned char tlin=0,tu=0;
                        if(api.textureCtor6){void* a[]={&dw,&dh,&tfmt,&tmips,&tlin,&tu};Call(api.textureCtor6,tmp.Get(),a);}
                        else{void* a[]={&dw,&dh,&tfmt,&tmips,&tlin};Call(api.textureCtor,tmp.Get(),a);}
                        struct URect{float x,y,w,h;} r2{0.f,0.f,float(dw),float(dh)};
                        int rx=0,ry=0;unsigned char rm=0;
                        if(compositeApi.texReadPixels4){void* a[]={&r2,&rx,&ry,&rm};Call(compositeApi.texReadPixels4,tmp.Get(),a);}
                        else{void* a[]={&r2,&rx,&ry};Call(compositeApi.texReadPixels3,tmp.Get(),a);}
                        std::vector<unsigned char> rawDds(size_t(dw)*size_t(dh)*4);
                        bool okDds=false;
                        if(compositeApi.texGetRaw){
                          auto arr2=Ref::Make(Call(compositeApi.texGetRaw,tmp.Get()),false);
                          size_t l2=0;
                          if(arr2.Get()&&ArrayLength(arr2.Get(),&l2)&&l2>=rawDds.size())
                            okDds=CopyRaw((char*)arr2.Get()+32,rawDds.data(),rawDds.size());
                        }
                        if(okDds){
                          decoded.resize(rawDds.size());
                          for(int row=0;row<dh;++row)
                            std::memcpy(decoded.data()+size_t(row)*size_t(dw)*4,
                                        rawDds.data()+size_t(dh-1-row)*size_t(dw)*4,size_t(dw)*4);
                        }
                        if(api.objectDestroy){void* d[]={tmp.Get()};Call(api.objectDestroy,nullptr,d);}
                      }
                      void* ra[]={pRt};Call(compositeApi.rtSetActive,nullptr,ra);
                      void* rel[]={drt};Call(compositeApi.rtReleaseTemp,nullptr,rel);
                    }
                    if(api.objectDestroy){void* d[]={ddsTex.Get()};Call(api.objectDestroy,nullptr,d);}
                  }
                }
              }else{
                decodePngMem(fdata.data(),fdata.size(),dw,dh,decoded);
              }
              if(!decoded.empty()&&dw>0&&dh>0){
                faceOverlayCache={customTexPath,stamp,dw,dh,std::move(decoded)};
                layers.push_back(makeLayer(&faceOverlayCache.rgba,faceOverlayCache.w,faceOverlayCache.h,isBodySpecEarly?"bc":nullptr));
              }
            }
          }
        }
      }catch(...){}
    }
    const bool hasBodyTattoo=(spec.find("btat=1")!=std::string::npos);
    if(layers.empty()&&!hasBodyTattoo)return nullptr;

    struct CachedOrigBaseMap {
      Ref origWeak;
      int w=0,h=0;
      std::vector<unsigned char> rgba;
      std::vector<unsigned char> origBc7;
      int bc7Mips=0;
      bool bc7Linear=false;
      uint64_t lastUsed=0;
    };
    static std::unordered_map<void*,CachedOrigBaseMap> origBaseCache;
    static uint64_t origBaseLruTick=0;
    for(auto it=origBaseCache.begin();it!=origBaseCache.end();){
      if(it->second.origWeak.Get()!=it->first||!RuntimeShapes::Alive(it->first))it=origBaseCache.erase(it);
      else ++it;
    }
    const size_t expectedBytes=size_t(cw)*size_t(ch)*4;
    std::vector<unsigned char> rgba;
    Ref tex;
    auto cIt=origBaseCache.find(origTex);
    if(cIt!=origBaseCache.end()&&cIt->second.w==cw&&cIt->second.h==ch&&cIt->second.rgba.size()==expectedBytes){
      cIt->second.lastUsed=++origBaseLruTick;
      rgba=cIt->second.rgba;
    }else{
      // Guard against Unity Texture Streaming: if origTex is currently degraded to a low-res
      // streamed mipmap (loadedMipmapLevel > 1), request mip 0 and defer baking instead of
      // permanently baking blurry 8x8/16x16 mip texels into faceComposites.
      struct StreamMipApi {
        bool tried=false;
        void* getStreaming=nullptr;
        void* getLoadedMip=nullptr;
        void* setReqMip=nullptr;
        void* clearReqMip=nullptr;
      };
      static StreamMipApi smApi;
      if(!smApi.tried){
        smApi.tried=true;
        size_t ac=0;
        if(auto asms=il2cpp_domain_get_assemblies(il2cpp_domain_get(),&ac)){
          if(auto tc=FindClass("UnityEngine","Texture2D",asms,ac)){
            smApi.getStreaming=Exact(tc,"get_streamingMipmaps",{},"System.Boolean",false);
            smApi.getLoadedMip=Exact(tc,"get_loadedMipmapLevel",{},"System.Int32",false);
            smApi.setReqMip=Exact(tc,"set_requestedMipmapLevel",{"System.Int32"},"System.Void",false);
            smApi.clearReqMip=Exact(tc,"ClearRequestedMipmapLevel",{},"System.Void",false);
          }
        }
      }
      bool requestedFullMip=false;
      if(smApi.getStreaming&&smApi.getLoadedMip&&api.textureClass&&il2cpp_object_get_class&&il2cpp_object_get_class(origTex)==api.textureClass){
        try{
          if(Scalar<unsigned char>(smApi.getStreaming,origTex)){
            const int loadedMip=Scalar<int>(smApi.getLoadedMip,origTex);
            static std::unordered_map<void*,unsigned> mipWaitRetries;
            if(loadedMip>0){
              if(smApi.setReqMip){int req=0;void* ra[]={&req};Call(smApi.setReqMip,origTex,ra);}
              auto& retries=mipWaitRetries[origTex];
              if(retries<25){
                if(retries==0){
                  std::string tn;
                  try{tn=String(Call(RuntimeShapes::api.name,origTex));}catch(...){}
                  Log("[BODY-MIP-WAIT] deferring composite for %s(%p) loadedMip=%d -> requested mip 0",tn.c_str(),origTex,loadedMip);
                }
                ++retries;
                return nullptr;
              }
            }
            mipWaitRetries.erase(origTex);
            requestedFullMip=true;
          }
        }catch(...){}
      }
      int depth=0,rtFmt=0,rtRw=isBodyWetSpec?1:2;
      if(compositeApi.rtGetTemp5){
        void* a[]={&cw,&ch,&depth,&rtFmt,&rtRw};
        rt=Call(compositeApi.rtGetTemp5,nullptr,a);
      }else if(compositeApi.rtGetTemp3){
        void* a[]={&cw,&ch,&depth};
        rt=Call(compositeApi.rtGetTemp3,nullptr,a);
      }else{
        void* a[]={&cw,&ch};
        rt=Call(compositeApi.rtGetTemp2,nullptr,a);
      }
      if(!RuntimeShapes::Alive(rt))return nullptr;

      void* blitArgs[]={origTex,rt};
      Call(compositeApi.gfxBlit,nullptr,blitArgs);
      if(requestedFullMip&&smApi.clearReqMip){try{Call(smApi.clearReqMip,origTex);}catch(...){}}

      prevRt=Call(compositeApi.rtGetActive,nullptr);
      void* setRtArgs[]={rt};
      Call(compositeApi.rtSetActive,nullptr,setRtArgs);
      activeChanged=true;

      tex=Ref::Make(il2cpp_object_new(api.textureClass),false);
      if(!tex.Get()){
        void* restoreArgs[]={prevRt};Call(compositeApi.rtSetActive,nullptr,restoreArgs);
        void* relArgs[]={rt};Call(compositeApi.rtReleaseTemp,nullptr,relArgs);
        return nullptr;
      }
      int fmt=4,mips=1;
      unsigned char linear=isBodyWetSpec?1:0,uninit=0;
      if(api.textureCtor6){
        void* a[]={&cw,&ch,&fmt,&mips,&linear,&uninit};
        Call(api.textureCtor6,tex.Get(),a);
      }else{
        void* a[]={&cw,&ch,&fmt,&mips,&linear};
        Call(api.textureCtor,tex.Get(),a);
      }
      struct UnityRect { float x,y,w,h; } rect{0.f,0.f,float(cw),float(ch)};
      int dstX=0,dstY=0;
      unsigned char recalcMips=0;
      if(compositeApi.texReadPixels4){
        void* a[]={&rect,&dstX,&dstY,&recalcMips};
        Call(compositeApi.texReadPixels4,tex.Get(),a);
      }else{
        void* a[]={&rect,&dstX,&dstY};
        Call(compositeApi.texReadPixels3,tex.Get(),a);
      }
      void* restoreArgs[]={prevRt};
      Call(compositeApi.rtSetActive,nullptr,restoreArgs);
      activeChanged=false;
      void* relArgs[]={rt};
      Call(compositeApi.rtReleaseTemp,nullptr,relArgs);
      rt=nullptr;

      rgba.resize(expectedBytes);
      bool gotPixels=false;
      if(compositeApi.texGetRaw){
        auto arr=Ref::Make(Call(compositeApi.texGetRaw,tex.Get()),false);
        size_t len=0;
        if(arr.Get()&&ArrayLength(arr.Get(),&len)&&len>=expectedBytes){
          gotPixels=CopyRaw((char*)arr.Get()+32,rgba.data(),expectedBytes);
        }
      }
      if(!gotPixels&&compositeApi.texGetPixels32){
        auto arr=Ref::Make(Call(compositeApi.texGetPixels32,tex.Get()),false);
        size_t len=0;
        if(arr.Get()&&ArrayLength(arr.Get(),&len)&&len>=size_t(cw)*size_t(ch)){
          gotPixels=CopyRaw((char*)arr.Get()+32,rgba.data(),expectedBytes);
        }
      }
      if(!gotPixels){
        if(api.objectDestroy){void* d[]={tex.Get()};Call(api.objectDestroy,nullptr,d);}
        Log("[FACE-BASEMAP-GAP] reason=readback-array-empty");
        return nullptr;
      }
      if(isBodySpecEarly&&cw>=256&&ch>=256){
        bool allFlatGray=true;
        const unsigned char r0=rgba[0],g0=rgba[1],b0=rgba[2];
        for(int sy=1;sy<=8&&allFlatGray;++sy){
          for(int sx=1;sx<=8;++sx){
            const size_t idx=(size_t((ch*sy)/9)*size_t(cw)+size_t((cw*sx)/9))*4;
            if(std::abs(int(rgba[idx])-int(r0))>2||std::abs(int(rgba[idx+1])-int(g0))>2||std::abs(int(rgba[idx+2])-int(b0))>2){
              allFlatGray=false;break;
            }
          }
        }
        if(allFlatGray&&std::abs(int(r0)-int(g0))<=2&&std::abs(int(g0)-int(b0))<=2&&r0>=118&&r0<=138){
          if(api.objectDestroy){void* d[]={tex.Get()};Call(api.objectDestroy,nullptr,d);}
          Log("[BODY-ORIG-GRAY-SKIP] orig=%p %dx%d rgb=(%u,%u,%u)",origTex,cw,ch,unsigned(r0),unsigned(g0),unsigned(b0));
          return nullptr;
        }
      }
      constexpr size_t kOrigBaseBudgetBytes=256ull*1024ull*1024ull;
      auto cachedBytes=[&](){
        size_t total=0;
        for(const auto& kv:origBaseCache)total+=kv.second.rgba.size()+kv.second.origBc7.size();
        return total;
      };
      while(!origBaseCache.empty()&&(origBaseCache.size()>=16||cachedBytes()+rgba.size()>kOrigBaseBudgetBytes)){
        auto oldest=std::min_element(origBaseCache.begin(),origBaseCache.end(),
          [](const auto& a,const auto& b){return a.second.lastUsed<b.second.lastUsed;});
        origBaseCache.erase(oldest);
      }
      origBaseCache[origTex]={Ref::Make(origTex,true),cw,ch,rgba,{},0,false,++origBaseLruTick};
    }

    const bool isHairSpec=(spec.find("procedural:hair_basemap")==0);
    const bool isBodySpec=(spec.find("procedural:body_basemap")==0);
    const bool exportBridge=false; // Direction B: pure EFF-EX mode
    std::vector<unsigned char> bridgeCanvas;
    if(exportBridge)bridgeCanvas.assign(size_t(cw)*size_t(ch)*4,0);
    const float canvasAspect=float(cw)/float(ch);
    const float invCw2=2.f/float(cw),invCh2=2.f/float(ch);
    constexpr float kInv255=1.f/255.f;
    for(const auto& layer:layers){
      if(layer.isBaked3D&&layer.w==cw&&layer.h==ch){
        const unsigned char* ovData=layer.rgba->data();
        const float alphaMul=layer.alphaMul;
        for(int py=0;py<ch;++py){
          const unsigned char* srcRow=ovData+size_t(ch-1-py)*size_t(cw)*4;
          unsigned char* dstRow=rgba.data()+size_t(py)*size_t(cw)*4;
          for(int px=0;px<cw;++px,srcRow+=4,dstRow+=4){
            if(srcRow[3]==0)continue;
            const float blend=std::min(float(srcRow[3])*kInv255*alphaMul,1.f);
            if(isBodyWetSpec){
              const float wet=std::min(blend*1.65f,1.f);
              const float iw=1.f-wet;
              dstRow[2]=static_cast<unsigned char>(int(dstRow[2]*iw+26.f*wet+0.5f));
              dstRow[3]=static_cast<unsigned char>(int(dstRow[3]*iw+215.f*wet+0.5f));
            }else{
              const float ib=1.f-blend;
              dstRow[0]=static_cast<unsigned char>(int(dstRow[0]*ib+srcRow[0]*blend+0.5f));
              dstRow[1]=static_cast<unsigned char>(int(dstRow[1]*ib+srcRow[1]*blend+0.5f));
              dstRow[2]=static_cast<unsigned char>(int(dstRow[2]*ib+srcRow[2]*blend+0.5f));
            }
          }
        }
        continue;
      }
      if(layer.isBaked3D&&layer.w>0&&layer.h>0){
        // EFF-EX fix (2026-12-17): the 3D bake and the base map can differ in size (bake 4096, base map
        // 1024..4096). This used nearest-neighbour resampling, which turned every graffiti line into
        // stair-steps. Now: box filter when shrinking, bilinear when enlarging. Colours are averaged with
        // alpha weights, so transparent texels never darken the line edges.
        const unsigned char* ovData=layer.rgba->data();
        const int ovW=layer.w,ovH=layer.h;
        const float alphaMul=layer.alphaMul;
        const float sxr=float(ovW)/float(cw),syr=float(ovH)/float(ch);
        auto blendOut=[&](unsigned char* dstRow,float a01,float sr,float sg,float sb){
          const float blend=std::min(a01*alphaMul,1.f);
          if(isBodyWetSpec){
            const float wet=std::min(blend*1.65f,1.f);
            const float iw=1.f-wet;
            dstRow[2]=static_cast<unsigned char>(int(dstRow[2]*iw+26.f*wet+0.5f));
            dstRow[3]=static_cast<unsigned char>(int(dstRow[3]*iw+215.f*wet+0.5f));
          }else{
            const float ib=1.f-blend;
            dstRow[0]=static_cast<unsigned char>(std::clamp(int(dstRow[0]*ib+sr*blend+0.5f),0,255));
            dstRow[1]=static_cast<unsigned char>(std::clamp(int(dstRow[1]*ib+sg*blend+0.5f),0,255));
            dstRow[2]=static_cast<unsigned char>(std::clamp(int(dstRow[2]*ib+sb*blend+0.5f),0,255));
          }
        };
        if(sxr>=1.f&&syr>=1.f){
          std::vector<int> xa(static_cast<size_t>(cw),0),xb(static_cast<size_t>(cw),1);
          for(int px=0;px<cw;++px){
            const int a0=std::clamp(int(float(px)*sxr),0,ovW-1);
            xa[size_t(px)]=a0;
            xb[size_t(px)]=std::clamp(int(std::ceil(float(px+1)*sxr-1e-4f)),a0+1,ovW);
          }
          for(int py=0;py<ch;++py){
            const int r=ch-1-py;
            const int ya=std::clamp(int(float(r)*syr),0,ovH-1);
            const int yb=std::clamp(int(std::ceil(float(r+1)*syr-1e-4f)),ya+1,ovH);
            unsigned char* dstRow=rgba.data()+size_t(py)*size_t(cw)*4;
            for(int px=0;px<cw;++px,dstRow+=4){
              const int x0=xa[size_t(px)],x1=xb[size_t(px)];
              uint32_t sa=0,sr=0,sg=0,sb=0,n=0;
              for(int yy=ya;yy<yb;++yy){
                const unsigned char* sp=ovData+(size_t(yy)*size_t(ovW)+size_t(x0))*4;
                for(int xx=x0;xx<x1;++xx,sp+=4){
                  const uint32_t a=sp[3];
                  sa+=a;sr+=uint32_t(sp[0])*a;sg+=uint32_t(sp[1])*a;sb+=uint32_t(sp[2])*a;++n;
                }
              }
              if(sa==0||n==0)continue;
              const float inv=1.f/float(sa);
              blendOut(dstRow,float(sa)*kInv255/float(n),float(sr)*inv,float(sg)*inv,float(sb)*inv);
            }
          }
        }else{
          std::vector<int> bx0(static_cast<size_t>(cw),0),bx1(static_cast<size_t>(cw),0);
          std::vector<float> btx(static_cast<size_t>(cw),0.f);
          for(int px=0;px<cw;++px){
            const float f=std::clamp((float(px)+0.5f)*sxr-0.5f,0.f,float(ovW-1));
            const int x0=int(f);
            bx0[size_t(px)]=x0;bx1[size_t(px)]=std::min(x0+1,ovW-1);btx[size_t(px)]=f-float(x0);
          }
          for(int py=0;py<ch;++py){
            const int r=ch-1-py;
            const float fy=std::clamp((float(r)+0.5f)*syr-0.5f,0.f,float(ovH-1));
            const int y0=int(fy),y1=std::min(y0+1,ovH-1);
            const float ty=fy-float(y0);
            const unsigned char* row0=ovData+size_t(y0)*size_t(ovW)*4;
            const unsigned char* row1=ovData+size_t(y1)*size_t(ovW)*4;
            unsigned char* dstRow=rgba.data()+size_t(py)*size_t(cw)*4;
            for(int px=0;px<cw;++px,dstRow+=4){
              const unsigned char* p00=row0+size_t(bx0[size_t(px)])*4;
              const unsigned char* p10=row0+size_t(bx1[size_t(px)])*4;
              const unsigned char* p01=row1+size_t(bx0[size_t(px)])*4;
              const unsigned char* p11=row1+size_t(bx1[size_t(px)])*4;
              if((p00[3]|p10[3]|p01[3]|p11[3])==0)continue;
              const float tx=btx[size_t(px)];
              const float a00=p00[3]*(1.f-tx)*(1.f-ty),a10=p10[3]*tx*(1.f-ty),a01=p01[3]*(1.f-tx)*ty,a11=p11[3]*tx*ty;
              const float sa=a00+a10+a01+a11;
              if(sa<1e-3f)continue;
              const float inv=1.f/sa;
              blendOut(dstRow,sa*kInv255,
                       (p00[0]*a00+p10[0]*a10+p01[0]*a01+p11[0]*a11)*inv,
                       (p00[1]*a00+p10[1]*a10+p01[1]*a01+p11[1]*a11)*inv,
                       (p00[2]*a00+p10[2]*a10+p01[2]*a01+p11[2]*a11)*inv);
            }
          }
        }
        continue;
      }
      const float rad=layer.rotDeg*(3.14159265358979323846f/180.f);
      const float cosR=std::cos(-rad),sinR=std::sin(-rad);
      const float invScale=1.f/layer.scale;
      const int ovW=layer.w,ovH=layer.h;
      const float fOvW=float(ovW),fOvH=float(ovH),maxOvX=float(ovW-1),maxOvY=float(ovH-1);
      const unsigned char* ovData=layer.rgba->data();
      const float aspect=layer.isBaked3D?1.0f:((fOvW/fOvH)/canvasAspect);
      const float flipMul=(layer.flipY?-1.f:1.f)*aspect;
      const float dux=invCw2*cosR*invScale*0.5f;
      const float duy=invCw2*sinR*invScale*flipMul*(-0.5f);
      const float ox2=layer.ox*2.f,oy2=layer.oy*2.f;
      const bool wrap=layer.tileWrap;
      const float alphaMul=layer.alphaMul;
      for(int py=0;py<ch;++py){
        const float dy=(float(py)+0.5f)*invCh2-1.f-oy2;
        const float dx0=0.5f*invCw2-1.f-ox2;
        float su=0.5f+(dx0*cosR-dy*sinR)*invScale*0.5f;
        float sv=0.5f-(dx0*sinR+dy*cosR)*invScale*flipMul*0.5f;
        unsigned char* dstRow=rgba.data()+size_t(py)*size_t(cw)*4;
        for(int px=0;px<cw;++px,su+=dux,sv+=duy,dstRow+=4){
          float uS=su,vS=sv;
          if(wrap){
            uS-=std::floor(uS);
            vS-=std::floor(vS);
          }else if(uS<0.f||uS>1.f||vS<0.f||vS>1.f)continue;
          const float fx=std::clamp(uS*fOvW-0.5f,0.f,maxOvX);
          const float fy=std::clamp(vS*fOvH-0.5f,0.f,maxOvY);
          const int x0=int(fx),y0=int(fy);
          const int x1=(x0+1<ovW)?(x0+1):x0,y1=(y0+1<ovH)?(y0+1):y0;
          const size_t o00=(size_t(y0)*size_t(ovW)+size_t(x0))*4;
          const size_t o10=(size_t(y0)*size_t(ovW)+size_t(x1))*4;
          const size_t o01=(size_t(y1)*size_t(ovW)+size_t(x0))*4;
          const size_t o11=(size_t(y1)*size_t(ovW)+size_t(x1))*4;
          if((ovData[o00+3]|ovData[o10+3]|ovData[o01+3]|ovData[o11+3])==0)continue;
          const float tx=fx-float(x0),ty=fy-float(y0);
          const float w00=(1.f-tx)*(1.f-ty),w10=tx*(1.f-ty),w01=(1.f-tx)*ty,w11=tx*ty;
          const float ta=(ovData[o00+3]*w00+ovData[o10+3]*w10+ovData[o01+3]*w01+ovData[o11+3]*w11)*kInv255;
          if(ta<=1e-3f)continue;
          const float blend=std::min(ta*alphaMul,1.f);
          if(isBodyWetSpec){
            const float wet=std::min(blend*1.65f,1.f);
            const float iw=1.f-wet;
            dstRow[2]=static_cast<unsigned char>(int(dstRow[2]*iw+26.f*wet+0.5f));
            dstRow[3]=static_cast<unsigned char>(int(dstRow[3]*iw+215.f*wet+0.5f));
          }else{
            const float ib=1.f-blend;
            const float hr=(ovData[o00+0]*w00+ovData[o10+0]*w10+ovData[o01+0]*w01+ovData[o11+0]*w11);
            const float hg=(ovData[o00+1]*w00+ovData[o10+1]*w10+ovData[o01+1]*w01+ovData[o11+1]*w11);
            const float hb=(ovData[o00+2]*w00+ovData[o10+2]*w10+ovData[o01+2]*w01+ovData[o11+2]*w11);
            dstRow[0]=static_cast<unsigned char>(int(dstRow[0]*ib+hr*blend+0.5f));
            dstRow[1]=static_cast<unsigned char>(int(dstRow[1]*ib+hg*blend+0.5f));
            dstRow[2]=static_cast<unsigned char>(int(dstRow[2]*ib+hb*blend+0.5f));
          }
        }
      }
    }
    int tattooDirtyRect[4]={cw,-1,ch,-1};
    if(hasBodyTattoo)CompositeBodyTattooLayer(spec,cw,ch,&rgba,nullptr,tattooDirtyRect);
    // Global EFMI bridge export is handled strictly by ExportOverlayBridgeStandalone (global rules only)
    // so per-character compositing never leaks one character's overlay onto reset/other characters!
    (void)exportBridge;

    // Create a clean BC7-compressed Texture2D (4x smaller VRAM; auto-fallback to RGBA32).
    // Fast dirty-rect patch path: when only a localized tattoo changed on a cached baseline skin,
    // copy the cached baseline BC7 and re-encode only the dirty 32px-aligned sub-rect (~10 ms vs 700 ms!).
    const int kBaseMips=(cw>=256&&ch>=256)?4:1;
    bool usedBc7=false;
    Ref outTex;
    std::vector<unsigned char> savedBc7;
    const int kAlign=4<<(kBaseMips-1);
    if(layers.empty()&&hasBodyTattoo&&cw>=64&&ch>=64&&(cw%kAlign)==0&&(ch%kAlign)==0){
      auto bIt=origBaseCache.find(origTex);
      if(bIt!=origBaseCache.end()&&bIt->second.w==cw&&bIt->second.h==ch&&!bIt->second.rgba.empty()){
        try{
          if(bIt->second.origBc7.empty()||bIt->second.bc7Mips!=kBaseMips||bIt->second.bc7Linear!=isBodyWetSpec){
            if(EncodeFullBc7Mips(bIt->second.rgba.data(),cw,ch,kBaseMips,isBodyWetSpec,bIt->second.origBc7)){
              bIt->second.bc7Mips=kBaseMips;
              bIt->second.bc7Linear=isBodyWetSpec;
            }else{
              bIt->second.origBc7.clear();
            }
          }
          if(!bIt->second.origBc7.empty()){
            std::vector<unsigned char> bc7Data=bIt->second.origBc7;
            bool ok=true;
            if(tattooDirtyRect[1]>=tattooDirtyRect[0]&&tattooDirtyRect[3]>=tattooDirtyRect[2]){
              const int bx0=tattooDirtyRect[0]&~(kAlign-1);
              const int bx1=std::min(cw,((tattooDirtyRect[1]+kAlign)&~(kAlign-1)));
              const int by0=tattooDirtyRect[2]&~(kAlign-1);
              const int by1=std::min(ch,((tattooDirtyRect[3]+kAlign)&~(kAlign-1)));
              const int rw=bx1-bx0,rh=by1-by0;
              std::vector<unsigned char> rectRgba(size_t(rw)*size_t(rh)*4u);
              for(int row=0;row<rh;++row){
                std::memcpy(rectRgba.data()+size_t(row)*size_t(rw)*4u,
                            rgba.data()+(size_t(by0+row)*size_t(cw)+size_t(bx0))*4u,size_t(rw)*4u);
              }
              ok=PatchBc7SubRect(bc7Data,cw,ch,kBaseMips,isBodyWetSpec,rectRgba.data(),bx0,by0,rw,rh);
            }
            if(ok){
              outTex=UploadRawBc7Texture(bc7Data,cw,ch,kBaseMips,isBodyWetSpec,
                                         "EFF_FaceOverlayBaseMap",(kBaseMips>1)?2:1,1);
              if(outTex.Get()){
                usedBc7=true;
                savedBc7=std::move(bc7Data);
              }
            }
          }
        }catch(...){}
      }
    }
    if(!outTex.Get()){
      outTex=CreateBc7OrRgbaTexture(rgba.data(),cw,ch,kBaseMips,isBodyWetSpec,
                                    "EFF_FaceOverlayBaseMap",(kBaseMips>1)?2:1,1,&usedBc7,&savedBc7);
    }
    if(usedBc7&&!savedBc7.empty()&&!origTexName.empty()){
      SaveCompositeDiskCache(faceDiskKey,cw,ch,kBaseMips,isBodyWetSpec,savedBc7);
    }
    if(outTex.Get()){
      if(tex.Get()&&api.objectDestroy){try{void* d[]={tex.Get()};Call(api.objectDestroy,nullptr,d);}catch(...){}}
      tex=std::move(outTex);
    }else{
      if(api.textureName){
        auto name=Ref::Make(il2cpp_string_new("EFF_FaceOverlayBaseMap"),false);
        void* a[]={name.Get()};
        Call(api.textureName,tex.Get(),a);
      }
      void* ptr=rgba.data();
      int sz=int(size_t(cw)*size_t(ch)*4u);
      void* loadArgs[]={&ptr,&sz};
      Call(api.textureRaw,tex.Get(),loadArgs);
      if(api.textureFilter){int flt=1;void* a[]={&flt};Call(api.textureFilter,tex.Get(),a);}
      if(api.textureWrap){int wr=1;void* a[]={&wr};Call(api.textureWrap,tex.Get(),a);}
      unsigned char recalc=0,discardCpu=1;
      void* applyArgs[]={&recalc,&discardCpu};
      Call(api.textureApply,tex.Get(),applyArgs);
    }
    if(api.objectHideFlags){
      try{int hf=32;void* ha[]={&hf};Call(api.objectHideFlags,tex.Get(),ha);}catch(...){}
      // Also pin origTex against UnloadUnusedAssets while we temporarily swap it off the material
      if(RuntimeShapes::Alive(origTex)){
        try{
          int ohf=api.objectGetHideFlags?Scalar<int>(api.objectGetHideFlags,origTex):0;
          if((ohf&32)==0){int nhf=ohf|32;void* ha[]={&nhf};Call(api.objectHideFlags,origTex,ha);}
        }catch(...){}
      }
    }

    if(found!=faceComposites.end()){
      if(found->second.composited.Get()&&RuntimeShapes::Alive(found->second.composited.Get())&&api.objectHideFlags){
        try{int hf=0;void* ha[]={&hf};Call(api.objectHideFlags,found->second.composited.Get(),ha);}catch(...){}
      }
    }else if(faceComposites.size()>=64){
      auto oldest=std::min_element(faceComposites.begin(),faceComposites.end(),
        [](const auto& a,const auto& b){return a.second.lastUsed<b.second.lastUsed;});
      if(oldest->second.composited.Get()&&RuntimeShapes::Alive(oldest->second.composited.Get())&&api.objectHideFlags){
        try{int hf=0;void* ha[]={&hf};Call(api.objectHideFlags,oldest->second.composited.Get(),ha);}catch(...){}
      }
      faceComposites.erase(oldest);
    }
    void* outPtr=tex.Get();
    compositeToTrueOrig.insert_or_assign(outPtr,Ref::Make(origTex,true));
    faceComposites.insert_or_assign(fkey,HeartCompositeEntry{Ref::Make(origTex,true),std::move(tex),spec,++compositeLruTick});
    Log("[FACE-BASEMAP-COMPOSITE] orig=%p(%dx%d) out=%p %dx%d layers=%zu graf=%d milk=%d hmilk=%d bgraf=%d bmilk=%d bake3d=%d scale=%.2f alpha=%.2f bc7=%d",
        origTex,origW,origH,outPtr,cw,ch,layers.size(),int(useGraf),int(useMilk),int(useHairMilk),int(useBodyGraf),int(useBodyMilk),bakedMaxDim,scale,alphaMul,int(usedBc7));
    return outPtr;
  }catch(const std::exception& e){
    if(activeChanged){try{void* a[]={prevRt};Call(compositeApi.rtSetActive,nullptr,a);}catch(...){}}
    if(rt&&RuntimeShapes::Alive(rt)){try{void* a[]={rt};Call(compositeApi.rtReleaseTemp,nullptr,a);}catch(...){}}
    static unsigned failures=0;
    if(failures++<5)Log("[FACE-BASEMAP-GAP] reason=%s",e.what());
    return nullptr;
  }

  } catch (const std::exception& eexNoexceptGuard) {
    static unsigned eexGuardHits = 0;  // first 8, then every 600th: never floods eff_log.txt
    if (eexGuardHits++ < 8 || eexGuardHits % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=%s", "CompositeFaceOverlayOnBaseMap", eexGuardHits, eexNoexceptGuard.what());
    return nullptr;
  } catch (...) {
    static unsigned eexGuardUnknown = 0;
    if (eexGuardUnknown++ < 8 || eexGuardUnknown % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=unknown", "CompositeFaceOverlayOnBaseMap", eexGuardUnknown);
    return nullptr;
  }
  return nullptr;
}

bool IsDissolveTextureCached(const std::string& path) noexcept {
 auto found=dissolveTextures.find(path);
 return found!=dissolveTextures.end()&&
        (!found->second.lease.done||(found->second.lease.source.Get()&&RuntimeShapes::Alive(found->second.lease.source.Get())));
}

// Local DDS / procedural textures share the dissolve-texture cache with upstream's native masks
// (DissolveTextureLease::isLocal). Returns nullptr when the path is not an EFF-EX local source.
const FullResourceReload::Lease* RequestLocalDissolveTexture(const std::string& path,ULONGLONG now){
 if(path=="procedural:heart_eye_uv"){
  FullResourceReload::Lease lease;
  lease.done=true;
  lease.source=CreateProceduralHeartUvTexture();
  return &dissolveTextures.emplace(path,DissolveTextureLease{std::move(lease),RuntimeControls::revision,now,true}).first->second.lease;
 }
 if(path=="procedural:heart_matcap"){
  FullResourceReload::Lease lease;
  lease.done=true;
  lease.source=CreateProceduralHeartMatcapTexture();
  return &dissolveTextures.emplace(path,DissolveTextureLease{std::move(lease),RuntimeControls::revision,now,true}).first->second.lease;
 }
 if(path=="procedural:glow_test"){
  FullResourceReload::Lease lease;
  lease.done=true;
  lease.source=CreateProceduralGlowTestTexture();
  return &dissolveTextures.emplace(path,DissolveTextureLease{std::move(lease),RuntimeControls::revision,now,true}).first->second.lease;
 }
 if(path.rfind("procedural:glow_tattoo",0)==0){
  // Aggressively evict stale unused 8K glow_tattoo textures when dragging sliders so VRAM stays bounded.
  std::vector<std::string> evictKeys;
  for(const auto& [k,v]:dissolveTextures){
   if(k.rfind("procedural:glow_tattoo",0)==0){
    if(now-v.lastUsed<400)continue;
    bool inUse=false;
    for(const auto& r:RuntimeControls::materialOverrides){
     if(r.texturePath==k||(r.texturePath+"&half=1")==k){inUse=true;break;}
    }
    if(!inUse)evictKeys.push_back(k);
   }
  }
  for(const auto& ek:evictKeys){
   auto oit=dissolveTextures.find(ek);
   if(oit!=dissolveTextures.end()){
    if(oit->second.lease.source.Get()&&RuntimeShapes::Alive(oit->second.lease.source.Get())&&api.objectHideFlags){
     try{int hf=0;void* ha[]={&hf};Call(api.objectHideFlags,oit->second.lease.source.Get(),ha);}catch(...){}
    }
    dissolveTextures.erase(oit);
   }
  }
  FullResourceReload::Lease lease;
  lease.done=true;
  lease.source=CreateProceduralGlowTattooTexture(path);
  if(!lease.source.Get())return nullptr;
  return &dissolveTextures.emplace(path,DissolveTextureLease{std::move(lease),RuntimeControls::revision,now,true}).first->second.lease;
 }
 if(path.rfind("local:",0)==0){
  FullResourceReload::Lease lease;
  lease.done=true;
  lease.source=CreateLocalDdsTexture(path.substr(6));
  return &dissolveTextures.emplace(path,DissolveTextureLease{std::move(lease),RuntimeControls::revision,now,true}).first->second.lease;
 }
 return nullptr;
}
bool IsLocalDissolveTexturePath(const std::string& path) noexcept {
 return path.rfind("procedural:",0)==0||path.rfind("local:",0)==0;
}

bool LocalDissolveTextureInUse(const std::string& path) noexcept {
 for(const auto& r:RuntimeControls::materialOverrides)
  if(r.texturePath==path||(r.texturePath+"&half=1")==path)return true;
 if(RuntimeControls::renderRules.activeDissolves)
  for(const auto& prof:*RuntimeControls::renderRules.activeDissolves)
   if(prof&&prof->texture==path)return true;
 return false;
}
void DestroyLocalDissolveTexture(DissolveTextureLease& entry) noexcept {
 auto* tex=entry.lease.source.Get();
 if(!tex||!api.objectDestroy)return;
 try{
  if(!RuntimeShapes::Alive(tex))return;
  void* args[]={tex};
  Call(api.objectDestroy,nullptr,args);
 }catch(...){}
}
// Resolve the Unity bindings used above. Pure lookups: no InstallAddress / hooks here.
void InstallEx(void** assemblies,size_t count) noexcept {
 try{
  auto method=FullResourceReload::Method;
  auto renderer=FindClass("UnityEngine","Renderer",assemblies,count),material=FindClass("UnityEngine","Material",assemblies,count);
  api.blockClass=FindClass("UnityEngine","MaterialPropertyBlock",assemblies,count);
  Require(renderer&&material&&api.blockClass&&il2cpp_object_new,"EFF-EX material types missing");
  api.arraySet=Exact(FindClass("System","Array",assemblies,count),"SetValue",{"System.Object","System.Int32"},"System.Void",false);
  api.ctor=method(api.blockClass,".ctor",{},"System.Void",false);
  api.empty=Exact(api.blockClass,"get_isEmpty",{},"System.Boolean",false);
  api.copy=method(api.blockClass,"CopyFrom",{"UnityEngine.MaterialPropertyBlock"},"System.Void",false);
  api.clear=Exact(api.blockClass,"Clear",{},"System.Void",false);
  api.emptyIcall=(decltype(api.emptyIcall))il2cpp_resolve_icall("UnityEngine.MaterialPropertyBlock::get_isEmpty()");
  if(!api.emptyIcall)api.emptyIcall=(decltype(api.emptyIcall))il2cpp_resolve_icall("UnityEngine.MaterialPropertyBlock::get_isEmpty");
  api.getSlot=method(renderer,"GetPropertyBlock",{"UnityEngine.MaterialPropertyBlock","System.Int32"},"System.Void",false);
  api.getGlobal=method(renderer,"GetPropertyBlock",{"UnityEngine.MaterialPropertyBlock"},"System.Void",false);
  api.materials=method(renderer,"get_sharedMaterials",{},"UnityEngine.Material[]",false);
  api.has=method(material,"HasProperty",{"System.String"},"System.Boolean",false);
  api.hasFloat=Exact(material,"HasFloat",{"System.Int32"},"System.Boolean",false);
  api.hasColor=Exact(material,"HasColor",{"System.Int32"},"System.Boolean",false);
  api.hasVector=Exact(material,"HasVector",{"System.Int32"},"System.Boolean",false);
  api.keywordOn=Exact(material,"EnableKeyword",{"System.String"},"System.Void",false);
  api.keywordOff=Exact(material,"DisableKeyword",{"System.String"},"System.Void",false);
  api.keywordEnabled=Exact(material,"IsKeywordEnabled",{"System.String"},"System.Boolean",false);
  auto shader=FindClass("UnityEngine","Shader",assemblies,count);
  if(auto keyword=FindClass("UnityEngine.Rendering","LocalKeyword",assemblies,count)){
   api.keywordIndex=Exact(keyword,"GetShaderKeywordIndex",{"UnityEngine.Shader","System.String"},"System.UInt32",true);
   api.keywordCount=Exact(keyword,"GetShaderKeywordCount",{"UnityEngine.Shader"},"System.UInt32",true);
  }
  api.shadowMode=Exact(renderer,"get_shadowCastingMode",{},"UnityEngine.Rendering.ShadowCastingMode",false);
  api.rendererBounds=Exact(renderer,"get_bounds",{},"UnityEngine.Bounds",false);
  auto go=FindClass("UnityEngine","GameObject",assemblies,count);
  api.setActive=Exact(go,"SetActive",{"System.Boolean"},"System.Void",false);
  api.getLayer=Exact(go,"get_layer",{},"System.Int32",false);
  api.setLayer=Exact(go,"set_layer",{"System.Int32"},"System.Void",false);
  api.texture=Exact(material,"SetTexture",{"System.Int32","UnityEngine.Texture"},"System.Void",false);
  api.getMaterialTexture=Exact(material,"GetTexture",{"System.Int32"},"UnityEngine.Texture",false);
  api.blockTexture=Exact(api.blockClass,"SetTexture",{"System.Int32","UnityEngine.Texture"},"System.Void",false);
  if(auto texture=FindClass("UnityEngine","Texture2D",assemblies,count)){
   api.textureClass=texture;
   api.textureCtor=Exact(texture,".ctor",{"System.Int32","System.Int32","UnityEngine.TextureFormat","System.Int32","System.Boolean"},"System.Void",false);
   api.textureCtor6=Exact(texture,".ctor",{"System.Int32","System.Int32","UnityEngine.TextureFormat","System.Int32","System.Boolean","System.Boolean"},"System.Void",false);
   api.textureRaw=Exact(texture,"LoadRawTextureData",{"System.IntPtr","System.Int32"},"System.Void",false);
   api.textureApply=Exact(texture,"Apply",{"System.Boolean","System.Boolean"},"System.Void",false);
   if(auto baseTex=FindClass("UnityEngine","Texture",assemblies,count)){
    api.textureFilter=Exact(baseTex,"set_filterMode",{"UnityEngine.FilterMode"},"System.Void",false);
    api.textureWrap=Exact(baseTex,"set_wrapMode",{"UnityEngine.TextureWrapMode"},"System.Void",false);
    api.textureAniso=Exact(baseTex,"set_anisoLevel",{"System.Int32"},"System.Void",false);
   }
  }
  auto unityObj=FindClass("UnityEngine","Object",assemblies,count);
  api.textureName=Exact(unityObj,"set_name",{"System.String"},"System.Void",false);
  api.objectDestroy=Exact(unityObj,"DestroyImmediate",{"UnityEngine.Object"},"System.Void",true);
  api.objectHideFlags=Exact(unityObj,"set_hideFlags",{"UnityEngine.HideFlags"},"System.Void",false);
  api.objectGetHideFlags=Exact(unityObj,"get_hideFlags",{},"UnityEngine.HideFlags",false);
  api.getHideFlags=api.objectGetHideFlags;api.setHideFlags=api.objectHideFlags;
  api.shaderPropCount=Exact(shader,"GetPropertyCount",{},"System.Int32",false);
  api.shaderPropName=Exact(shader,"GetPropertyName",{"System.Int32"},"System.String",false);
  api.shaderPropType=Exact(shader,"GetPropertyType",{"System.Int32"},"UnityEngine.Rendering.ShaderPropertyType",false);
  api.shaderPropRange=Exact(shader,"GetPropertyRangeLimits",{"System.Int32"},"UnityEngine.Vector2",false);
  const auto resolveAny=[](std::initializer_list<const char*> names)->void*{
   if(!il2cpp_resolve_icall)return nullptr;
   for(const char* n:names)if(auto fn=il2cpp_resolve_icall(n))return fn;
   return nullptr;
  };
  api.shaderPropCountIcall=(decltype(api.shaderPropCountIcall))resolveAny({
   "UnityEngine.Shader::GetPropertyCount(UnityEngine.Shader)","UnityEngine.Shader::GetPropertyCount"});
  api.shaderPropNameIcall=(decltype(api.shaderPropNameIcall))resolveAny({
   "UnityEngine.Shader::GetPropertyName(UnityEngine.Shader,System.Int32)","UnityEngine.Shader::GetPropertyName"});
  api.shaderPropTypeIcall=(decltype(api.shaderPropTypeIcall))resolveAny({
   "UnityEngine.Shader::GetPropertyType(UnityEngine.Shader,System.Int32)","UnityEngine.Shader::GetPropertyType"});
  api.shaderPropRangeIcall=(decltype(api.shaderPropRangeIcall))resolveAny({
   "UnityEngine.Shader::GetPropertyRangeLimits_Injected(UnityEngine.Shader,System.Int32,UnityEngine.Vector2&)","UnityEngine.Shader::GetPropertyRangeLimits_Injected"});
  api.materialPropNamesIcall=(decltype(api.materialPropNamesIcall))resolveAny({
   "UnityEngine.Material::GetPropertyNamesImpl(System.Int32)","UnityEngine.Material::GetPropertyNamesImpl"});
  api.getMaterialFloatIcall=(decltype(api.getMaterialFloatIcall))resolveAny({
   "UnityEngine.Material::GetFloatImpl(System.Int32)","UnityEngine.Material::GetFloatImpl"});
  api.getMaterialColorIcall=(decltype(api.getMaterialColorIcall))resolveAny({
   "UnityEngine.Material::GetColorImpl_Injected(System.Int32,UnityEngine.Color&)","UnityEngine.Material::GetColorImpl_Injected"});
  api.getMaterialVectorIcall=(decltype(api.getMaterialVectorIcall))resolveAny({
   "UnityEngine.Material::GetVectorImpl_Injected(System.Int32,UnityEngine.Vector4&)","UnityEngine.Material::GetVectorImpl_Injected"});
  api.sharedMaterial=method(renderer,"get_sharedMaterial",{},"UnityEngine.Material",false);
  api.setSharedMaterial=method(renderer,"set_sharedMaterial",{"UnityEngine.Material"},"System.Void",false);
  api.clone=method(unityObj,"Instantiate",{"UnityEngine.Object"},"UnityEngine.Object",true);
  api.copyMaterial=method(material,"CopyPropertiesFromMaterial",{"UnityEngine.Material"},"System.Void",false);
  api.materialFloat=method(material,"SetFloat",{"System.Int32","System.Single"},"System.Void",false);
  api.materialVector=method(material,"SetVector",{"System.Int32","UnityEngine.Vector4"},"System.Void",false);
  api.materialColor=method(material,"SetColor",{"System.Int32","UnityEngine.Color"},"System.Void",false);
  api.getMaterialFloat=Exact(material,"GetFloat",{"System.Int32"},"System.Single",false);
  if(!api.getMaterialFloat)api.getMaterialFloat=Exact(material,"GetFloatImpl",{"System.Int32"},"System.Single",false);
  api.getMaterialVector=Exact(material,"GetVector",{"System.Int32"},"UnityEngine.Vector4",false);
  if(!api.getMaterialVector)api.getMaterialVector=Exact(material,"GetColorImpl",{"System.Int32"},"UnityEngine.Color",false);
  api.getMaterialColor=Exact(material,"GetColor",{"System.Int32"},"UnityEngine.Color",false);
  if(!api.getMaterialColor)api.getMaterialColor=Exact(material,"GetColorImpl",{"System.Int32"},"UnityEngine.Color",false);
  api.propertyId=method(shader,"PropertyToID",{"System.String"},"System.Int32",true);
  api.setFloat=method(api.blockClass,"SetFloat",{"System.Int32","System.Single"},"System.Void",false);
  api.setVector=method(api.blockClass,"SetVector",{"System.Int32","UnityEngine.Vector4"},"System.Void",false);
  api.setColor=method(api.blockClass,"SetColor",{"System.Int32","UnityEngine.Color"},"System.Void",false);
  api.getVector=Exact(api.blockClass,"GetVector",{"System.Int32"},"UnityEngine.Vector4",false);
  if(!api.getVector)api.getVector=Exact(api.blockClass,"GetVectorImpl",{"System.Int32"},"UnityEngine.Vector4",false);
  api.hasBlockVector=Exact(api.blockClass,"HasVector",{"System.Int32"},"System.Boolean",false);
  if(!api.hasBlockVector)api.hasBlockVector=Exact(api.blockClass,"HasVectorImpl",{"System.Int32"},"System.Boolean",false);
  api.hasBlockVectorIcall=(decltype(api.hasBlockVectorIcall))il2cpp_resolve_icall("UnityEngine.MaterialPropertyBlock::HasVectorImpl(System.Int32)");
  if(!api.hasBlockVectorIcall)api.hasBlockVectorIcall=(decltype(api.hasBlockVectorIcall))il2cpp_resolve_icall("UnityEngine.MaterialPropertyBlock::HasVectorImpl");
  api.ready=true;
  Log("[GLOBAL-MATERIAL-API] shaderIcall=%d matNamesIcall=%d getF=%d getC=%d getV=%d texCtor=%d",
      int(api.shaderPropCountIcall&&api.shaderPropNameIcall&&api.shaderPropTypeIcall),
      int(api.materialPropNamesIcall!=nullptr),
      int(api.getMaterialFloat||api.getMaterialFloatIcall),
      int(api.getMaterialColor||api.getMaterialColorIcall),
      int(api.getMaterialVector||api.getMaterialVectorIcall),
      int(api.textureCtor6||api.textureCtor));
 }catch(const std::exception& e){api.ready=false;Log("[GLOBAL-MATERIAL-GAP] install=%s studioDisabled=1",e.what());}
}
}  // namespace RuntimeMaterials
}  // namespace Entry
