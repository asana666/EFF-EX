#pragma once
// EFF-EX: search boxes match Simplified and Traditional spellings alike ("伊冯" finds "伊馮" and the other way
// round), in every panel language. Windows maps Traditional characters to Simplified one by one, so names written
// by Mod authors or read from the game work too, without a table.
#include "eiem_string_util.h"
#include <string>
#include <string_view>
#include <windows.h>

namespace EiemZhSearch {

inline bool IsAscii(std::string_view text) noexcept {
  for (const char c : text) if (static_cast<unsigned char>(c) >= 0x80) return false;
  return true;
}

// Lower-case ASCII, Traditional characters as Simplified. Text Windows cannot convert is only lower-cased.
inline std::string Fold(std::string_view text) {
  std::string low = EiemStringUtil::LowerAscii(text);
  if (IsAscii(low)) return low;
  const int bytes = int(low.size());
  const int units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, low.data(), bytes, nullptr, 0);
  if (units <= 0) return low;
  std::wstring wide(size_t(units), L'\0'), mapped(size_t(units), L'\0');
  MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, low.data(), bytes, wide.data(), units);
  if (LCMapStringEx(L"zh-CN", LCMAP_SIMPLIFIED_CHINESE, wide.data(), units, mapped.data(), units,
                    nullptr, nullptr, 0) != units) return low;
  const int size = WideCharToMultiByte(CP_UTF8, 0, mapped.data(), units, nullptr, 0, nullptr, nullptr);
  if (size <= 0) return low;
  std::string out(size_t(size), '\0');
  WideCharToMultiByte(CP_UTF8, 0, mapped.data(), units, out.data(), size, nullptr, nullptr);
  return out;
}

// Case-insensitive search. An ASCII query (character codes, bone names) never needs the conversion.
inline bool Contains(std::string_view haystack, std::string_view needle) {
  if (needle.empty()) return true;
  if (EiemStringUtil::LowerAscii(haystack).find(EiemStringUtil::LowerAscii(needle)) != std::string::npos) return true;
  if (IsAscii(needle) || IsAscii(haystack)) return false;
  return Fold(haystack).find(Fold(needle)) != std::string::npos;
}

}  // namespace EiemZhSearch
