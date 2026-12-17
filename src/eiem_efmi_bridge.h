#pragma once
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>
#include <windows.h>

namespace EiemEfmiBridge {

inline std::mutex& BridgeMutex() {
  static std::mutex m;
  return m;
}

inline std::string& LastHairSpec() {
  static std::string s;
  return s;
}

inline std::string& LastFaceSpec() {
  static std::string s;
  return s;
}

inline std::string& LastEyeSpec() {
  static std::string s;
  return s;
}

inline std::string& LastBodySpec() {
  static std::string s;
  return s;
}

// Returns the bridge texture folder only when EFMI is actually installed (its Mods folder exists).
// Without this check every user got %APPDATA%\XXMI Launcher\... created by the placeholder writes.
// The existence probe is cached for 10 s so per-frame callers never hit the filesystem repeatedly.
inline std::filesystem::path GetBridgeTexturesDir() {
  static std::mutex cacheMutex;
  static std::filesystem::path cached;
  static ULONGLONG checkedAt = 0;
  static bool available = false;
  std::lock_guard<std::mutex> lock(cacheMutex);
  const ULONGLONG now = GetTickCount64();
  if (checkedAt && now - checkedAt < 10000) return available ? cached : std::filesystem::path{};
  checkedAt = now;
  available = false;
  wchar_t appData[MAX_PATH] = {};
  DWORD n = GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
  if (n == 0 || n >= MAX_PATH) return {};
  const auto mods = std::filesystem::path(appData) / L"XXMI Launcher" / L"EFMI" / L"Mods";
  std::error_code ec;
  if (!std::filesystem::is_directory(mods, ec)) return {};
  cached = mods / L"\u529f\u80fd" / L"EFF_Overlay_Bridge" / L"Textures";
  available = true;
  return cached;
}

inline bool WriteRgba8SrgbDds(const std::filesystem::path& outPath, int w, int h,
                              const unsigned char* rgba, bool flipVertical) {
  if (outPath.empty() || w <= 0 || h <= 0 || !rgba) return false;
  std::error_code ec;
  std::filesystem::create_directories(outPath.parent_path(), ec);

  struct DdsPixelFormat {
    uint32_t size = 32;
    uint32_t flags = 0x4; // DDPF_FOURCC
    uint32_t fourCC = 0x30315844; // "DX10"
    uint32_t rgbBitCount = 0;
    uint32_t rMask = 0, gMask = 0, bMask = 0, aMask = 0;
  };
  struct DdsHeader {
    uint32_t size = 124;
    uint32_t flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x8; // CAPS|HEIGHT|WIDTH|PIXELFORMAT|PITCH
    uint32_t height = 0;
    uint32_t width = 0;
    uint32_t pitchOrLinearSize = 0;
    uint32_t depth = 0;
    uint32_t mipMapCount = 1;
    uint32_t reserved1[11] = {};
    DdsPixelFormat ddspf{};
    uint32_t caps = 0x1000; // DDSCAPS_TEXTURE
    uint32_t caps2 = 0, caps3 = 0, caps4 = 0, reserved2 = 0;
  };
  struct DdsHeaderDx10 {
    uint32_t dxgiFormat = 29; // DXGI_FORMAT_R8G8B8A8_UNORM_SRGB
    uint32_t resourceDimension = 3; // D3D11_RESOURCE_DIMENSION_TEXTURE2D
    uint32_t miscFlag = 0;
    uint32_t arraySize = 1;
    uint32_t miscFlags2 = 1; // DDS_ALPHA_MODE_STRAIGHT
  };

  DdsHeader hdr{};
  hdr.width = static_cast<uint32_t>(w);
  hdr.height = static_cast<uint32_t>(h);
  hdr.pitchOrLinearSize = static_cast<uint32_t>(w * 4);
  DdsHeaderDx10 dx10{};

  const auto tmpPath = outPath.wstring() + L".tmp";
  {
    std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    const uint32_t magic = 0x20534444; // "DDS "
    ofs.write(reinterpret_cast<const char*>(&magic), 4);
    ofs.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
    ofs.write(reinterpret_cast<const char*>(&dx10), sizeof(dx10));
    const size_t rowBytes = static_cast<size_t>(w) * 4;
    if (flipVertical) {
      for (int y = h - 1; y >= 0; --y) {
        ofs.write(reinterpret_cast<const char*>(rgba + static_cast<size_t>(y) * rowBytes),
                  static_cast<std::streamsize>(rowBytes));
      }
    } else {
      ofs.write(reinterpret_cast<const char*>(rgba),
                static_cast<std::streamsize>(rowBytes * static_cast<size_t>(h)));
    }
    if (!ofs.good()) return false;
  }
  return MoveFileExW(tmpPath.c_str(), outPath.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

inline bool WriteTransparentPlaceholder(const wchar_t* filename) {
  auto dir = GetBridgeTexturesDir();
  if (dir.empty()) return false;
  std::vector<unsigned char> empty4x4(4 * 4 * 4, 0);
  return WriteRgba8SrgbDds(dir / filename, 4, 4, empty4x4.data(), false);
}

inline bool ShouldExportHair(const std::string& spec) {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  return LastHairSpec() != spec;
}

inline bool ShouldExportFace(const std::string& spec) {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  return LastFaceSpec() != spec;
}

inline bool ShouldExportEye(const std::string& spec) {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  return LastEyeSpec() != spec;
}

inline bool ShouldExportBody(const std::string& spec) {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  return LastBodySpec() != spec;
}

inline void ExportHairOverlay(const std::string& spec, int w, int h,
                              const unsigned char* rgba, bool flipUnityY = true) {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  auto dir = GetBridgeTexturesDir();
  if (dir.empty()) return;
  if (WriteRgba8SrgbDds(dir / L"eff_hair_overlay.dds", w, h, rgba, flipUnityY)) {
    LastHairSpec() = spec;
  }
}

inline void ExportFaceOverlay(const std::string& spec, int w, int h,
                              const unsigned char* rgba, bool flipUnityY = true) {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  auto dir = GetBridgeTexturesDir();
  if (dir.empty()) return;
  if (WriteRgba8SrgbDds(dir / L"eff_face_overlay.dds", w, h, rgba, flipUnityY)) {
    LastFaceSpec() = spec;
  }
}

inline void ExportEyeOverlay(const std::string& spec, int w, int h,
                             const unsigned char* rgba, bool flipUnityY = true) {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  auto dir = GetBridgeTexturesDir();
  if (dir.empty()) return;
  if (WriteRgba8SrgbDds(dir / L"eff_eye_overlay.dds", w, h, rgba, flipUnityY)) {
    LastEyeSpec() = spec;
  }
}

inline void ExportBodyOverlay(const std::string& spec, int w, int h,
                              const unsigned char* rgba, bool flipUnityY = true) {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  auto dir = GetBridgeTexturesDir();
  if (dir.empty()) return;
  if (WriteRgba8SrgbDds(dir / L"eff_body_overlay.dds", w, h, rgba, flipUnityY)) {
    LastBodySpec() = spec;
  }
}

inline void ClearHairOverlay() {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  if (LastHairSpec() == "__OFF__") return;
  if (WriteTransparentPlaceholder(L"eff_hair_overlay.dds")) LastHairSpec() = "__OFF__";
}

inline void ClearFaceOverlay() {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  if (LastFaceSpec() == "__OFF__") return;
  if (WriteTransparentPlaceholder(L"eff_face_overlay.dds")) LastFaceSpec() = "__OFF__";
}

inline void ClearEyeOverlay() {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  if (LastEyeSpec() == "__OFF__") return;
  if (WriteTransparentPlaceholder(L"eff_eye_overlay.dds")) LastEyeSpec() = "__OFF__";
}

inline void ClearBodyOverlay() {
  std::lock_guard<std::mutex> lk(BridgeMutex());
  if (LastBodySpec() == "__OFF__") return;
  if (WriteTransparentPlaceholder(L"eff_body_overlay.dds")) LastBodySpec() = "__OFF__";
}

} // namespace EiemEfmiBridge
