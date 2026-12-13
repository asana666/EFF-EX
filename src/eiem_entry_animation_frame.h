#pragma once

namespace RuntimeAnimations {
// RuntimeShapes::Update owns the Unity-frame guard. All target adapters observe
// this one clock, after input and generation publication. Binding attachments
// can create author nodes; sample those nodes in the same frame before render.
void Frame(double elapsed,int frame,bool focused) {
  static LARGE_INTEGER qFreq{}; if(!qFreq.QuadPart)QueryPerformanceFrequency(&qFreq);
  const double qk = 1000.0 / double(qFreq.QuadPart);
  LARGE_INTEGER t0{},t1{},t2{},t3{},t4{},t5{},t6{};
  QueryPerformanceCounter(&t0);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  DemandLoadingProbe::MaterialSwitchFrame();
#endif
  RuntimeGameBones::SyncRigProfiles();
  RuntimeStage::SyncSlotsAndProfiles();
  RuntimeAudio::SyncMasterClocks();
  {EiemLoadPerformance::Scope animation(EiemLoadPerformance::ShapeAnimation);
    RuntimeControls::AdvanceAnimations(elapsed);
    RuntimeStage::AdvanceExtraGroups(elapsed);}
  QueryPerformanceCounter(&t1);
  RuntimeMaterials::DissolveFrame(elapsed);
  RuntimeMaterials::Frame();
  RuntimeControls::AdvanceMaterialTweens(elapsed);
  QueryPerformanceCounter(&t2);
  RuntimeShapes::ApplyOutputs(frame);
  QueryPerformanceCounter(&t3);
  RuntimeBones::Frame();
  RuntimeAttachments::Frame();
  RuntimeAuthorTransforms::Frame();
  QueryPerformanceCounter(&t4);
  RuntimeStage::ApplyStagePosesAndContacts(frame);
  RuntimeStage::UpdateFreeMove(elapsed,focused);
  QueryPerformanceCounter(&t5);
  RuntimeAudio::Frame(focused);
  RuntimeCamera::Frame();
  QueryPerformanceCounter(&t6);
  EffDiag::cur.animSync  = (t1.QuadPart - t0.QuadPart) * qk;
  EffDiag::cur.matAnim   = (t2.QuadPart - t1.QuadPart) * qk;
  EffDiag::cur.applyOut  = (t3.QuadPart - t2.QuadPart) * qk;
  EffDiag::cur.bonesAnim = (t4.QuadPart - t3.QuadPart) * qk;
  EffDiag::cur.stage     = (t5.QuadPart - t4.QuadPart) * qk;
  EffDiag::cur.audioCam  = (t6.QuadPart - t5.QuadPart) * qk;
}
}

namespace EffDiag {
inline void RecordFrame(double origMs, double updMs, double postBonesMs, double clothMs, double sculptMs, double faceMs, double gAttachMs) noexcept {
  struct Stat {
    double sum=0, maxv=0;
    void Add(double v){ sum+=v; if(v>maxv)maxv=v; }
    void Reset(){ sum=0; maxv=0; }
  };
  static LARGE_INTEGER qFreq{}, lastTick{}, winStart{};
  if(!qFreq.QuadPart){ QueryPerformanceFrequency(&qFreq); QueryPerformanceCounter(&lastTick); winStart=lastTick; }
  LARGE_INTEGER now{}; QueryPerformanceCounter(&now);
  const double qk = 1000.0 / double(qFreq.QuadPart);
  const double frameDt = (now.QuadPart - lastTick.QuadPart) * qk;
  lastTick = now;

  const double effTotal = updMs + postBonesMs + clothMs + sculptMs + faceMs + gAttachMs;

  static Stat stFrame, stOrig, stEff, stIn, stSync, stMatA, stApply, stBoneA, stStg, stAud, stSurf, stMatOv, stPostB, stCloth, stSclp, stFace, stGAtt;
  static unsigned frames=0, sumChk=0, sumDir=0, sumSRd=0, sumSWr=0, sumOvFull=0;
  static ULONGLONG lastSpikeLog=0;

  if(frameDt > 0.0 && frameDt < 5000.0) stFrame.Add(frameDt);
  stOrig.Add(origMs); stEff.Add(effTotal);
  stIn.Add(cur.input); stSync.Add(cur.animSync); stMatA.Add(cur.matAnim); stApply.Add(cur.applyOut);
  stBoneA.Add(cur.bonesAnim); stStg.Add(cur.stage); stAud.Add(cur.audioCam); stSurf.Add(cur.charSurf);
  stMatOv.Add(cur.matOv); stPostB.Add(postBonesMs); stCloth.Add(clothMs); stSclp.Add(sculptMs);
  stFace.Add(faceMs); stGAtt.Add(gAttachMs);
  sumChk += cur.applyChecked; sumDir += cur.applyVisDirty;
  sumSRd += cur.applyShapeReads; sumSWr += cur.applyShapeWrites; sumOvFull += cur.matOvFullScans;
  ++frames;

  const ULONGLONG nowTick = GetTickCount64();
  if(effTotal >= 15.0 && nowTick - lastSpikeLog >= 500){
    lastSpikeLog = nowTick;
    Log("[EFF-DIAG-SPIKE] eff=%.2fms orig=%.2fms | in=%.2f sync=%.2f matA=%.2f apply=%.2f boneA=%.2f stg=%.2f surf=%.2f matOv=%.2f postB=%.2f cloth=%.2f sclp=%.2f face=%.2f gAtt=%.2f | ovFull=%u visDir=%u sWr=%u",
        effTotal, origMs, cur.input, cur.animSync, cur.matAnim, cur.applyOut, cur.bonesAnim, cur.stage,
        cur.charSurf, cur.matOv, postBonesMs, clothMs, sculptMs, faceMs, gAttachMs,
        cur.matOvFullScans, cur.applyVisDirty, cur.applyShapeWrites);
  }
  cur = {};

  const double winMs = (now.QuadPart - winStart.QuadPart) * qk;
  if(winMs < 3000.0 || frames == 0) return;

  const double inv = 1.0 / double(frames);
  const double fps = (winMs > 1.0) ? (double(frames) * 1000.0 / winMs) : 0.0;
  double wsMB = 0.0, privMB = 0.0;
  PROCESS_MEMORY_COUNTERS_EX pmc{};
  if(GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc))){
    wsMB = double(pmc.WorkingSetSize) / (1024.0 * 1024.0);
    privMB = double(pmc.PrivateUsage) / (1024.0 * 1024.0);
  }

  Log("[EFF-DIAG-FRAME] win=%.1fs frames=%u fps=%.1f frameMs=%.2f/%.2f origTick=%.2f/%.2f effTotal=%.2f/%.2f ramMB=%.0f/%.0f",
      winMs/1000.0, frames, fps, stFrame.sum*inv, stFrame.maxv, stOrig.sum*inv, stOrig.maxv, stEff.sum*inv, stEff.maxv, wsMB, privMB);
  Log("[EFF-DIAG-SUB] in=%.2f/%.2f sync=%.2f/%.2f matA=%.2f/%.2f apply=%.2f/%.2f boneA=%.2f/%.2f stg=%.2f/%.2f aud=%.2f/%.2f surf=%.2f/%.2f matOv=%.2f/%.2f postB=%.2f/%.2f cloth=%.2f/%.2f sclp=%.2f/%.2f face=%.2f/%.2f gAtt=%.2f/%.2f",
      stIn.sum*inv, stIn.maxv, stSync.sum*inv, stSync.maxv, stMatA.sum*inv, stMatA.maxv,
      stApply.sum*inv, stApply.maxv, stBoneA.sum*inv, stBoneA.maxv, stStg.sum*inv, stStg.maxv,
      stAud.sum*inv, stAud.maxv, stSurf.sum*inv, stSurf.maxv, stMatOv.sum*inv, stMatOv.maxv,
      stPostB.sum*inv, stPostB.maxv, stCloth.sum*inv, stCloth.maxv, stSclp.sum*inv, stSclp.maxv,
      stFace.sum*inv, stFace.maxv, stGAtt.sum*inv, stGAtt.maxv);

  try {
    size_t bTotal=RuntimeShapes::bound.size(), bReady=0, bHid=0, bVis=0, bShp=0, bMsw=0;
    for(const auto& [rp, b] : RuntimeShapes::bound){
      if(b.modelReady) ++bReady;
      if(b.authorSuppressed) ++bHid;
      if(b.modelVisibility && b.modelVisibility->visible) ++bVis;
      if(b.materialSwitch) ++bMsw;
      auto sp = RuntimeShapes::specs.find(b.marker);
      if(sp != RuntimeShapes::specs.end() && !sp->second.controls.empty()) ++bShp;
    }
    size_t ovRoots=RuntimeMaterialOverrides::roots.size(), ovAct=0, ovUi=0, ovOff=0, ovRend=0;
    std::string chars;
    for(const auto& [rp, rt] : RuntimeMaterialOverrides::roots){
      ovRend += rt.renderers.size();
      bool act = false;
      try { act = RuntimeShapes::Alive(rp) && RuntimeCharacterScanner::IsRootActive(rp); } catch(...) {}
      if(rt.isUiModel) ++ovUi;
      else if(act) ++ovAct;
      else ++ovOff;
      if(chars.size() < 260){
        if(!chars.empty()) chars += ' ';
        chars += rt.character.empty() ? "?" : rt.character;
        chars += '(' + std::to_string(rt.renderers.size()) + 'r';
        if(rt.isUiModel) chars += ",ui)";
        else chars += act ? ",act)" : ",off)";
      }
    }
    Log("[EFF-DIAG-SCENE] bound=%zu(rdy=%zu hid=%zu vis=%zu shp=%zu msw=%zu) apply(chk=%u dir=%u sRd=%u sWr=%u) ov(roots=%zu act=%zu ui=%zu off=%zu rend=%zu mats=%zu rules=%zu full=%u) scn(own=%zu parts=%zu clones=%zu) chars=[%s]",
        bTotal, bReady, bHid, bVis, bShp, bMsw,
        sumChk, sumDir, sumSRd, sumSWr,
        ovRoots, ovAct, ovUi, ovOff, ovRend,
        RuntimeMaterialOverrides::tracked.size(), RuntimeMaterialOverrides::appliedRules.size(), sumOvFull,
        RuntimeCharacterScanner::sceneOwners.size(),
        FullResourceReload::liveParts.size(),
        FullResourceReload::liveControlledClones.size() + FullResourceReload::liveMaterialClones.size(),
        chars.c_str());
  } catch(...) {}

  winStart = now; frames = 0;
  stFrame.Reset(); stOrig.Reset(); stEff.Reset(); stIn.Reset(); stSync.Reset(); stMatA.Reset();
  stApply.Reset(); stBoneA.Reset(); stStg.Reset(); stAud.Reset(); stSurf.Reset(); stMatOv.Reset();
  stPostB.Reset(); stCloth.Reset(); stSclp.Reset(); stFace.Reset(); stGAtt.Reset();
  sumChk = sumDir = sumSRd = sumSWr = sumOvFull = 0;
}
}