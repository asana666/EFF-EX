#pragma once
// EFF-EX: persistent on-disk cache for BC7 overlay composites (face / body / heart-eye / glow tattoo).
// Pure C++17 + filesystem (no Unity, no Log), so it is unit-tested on the host.
//
//  - Load() runs on the game thread; Save() only queues, a low-priority worker thread does the writing.
//  - Every save names a "slot" (one target texture). A newer save for the same slot replaces the queued
//    one, and a slot is written only after it stayed unchanged for Limits::settle: dragging a slider
//    therefore writes the final value once instead of one ~21 MiB file per intermediate value.
//  - Total size is bounded (Limits::maxDiskBytes); the least recently used files go first.
//  - Files are "<key hash>.v2.bc7". Bump kSuffix whenever the composite output changes or older files
//    may be wrong (v1 could hold composites baked from low-resolution streamed mips): the worker deletes
//    files of any other version at startup.
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

namespace EiemCompositeDiskCache {

struct Image {
  int w = 0, h = 0, mips = 0;
  bool linear = false;
  std::vector<unsigned char> bc7;
};

struct Limits {
  uint64_t maxDiskBytes = 2ull << 30;
  uint64_t minFreeBytes = 1ull << 30;  // never fill the player's drive
  size_t maxPendingBytes = size_t(192) << 20;
  std::chrono::milliseconds settle{3000};
};

struct Header {
  uint32_t magic = 0x43424645u;  // 'EFBC'
  uint32_t version = 2u;
  int32_t w = 0, h = 0, mips = 0;
  uint32_t linear = 0;
};

constexpr char kSuffix[] = ".v2.bc7";

inline uint64_t Bc7Bytes(int w, int h, int mips) noexcept {
  if (w < 64 || w > 8192 || h < 64 || h > 8192 || mips < 1 || mips > 12) return 0;
  uint64_t total = 0;
  for (int i = 0; i < mips; ++i) {
    const uint64_t mw = uint64_t((std::max)(1, w >> i)), mh = uint64_t((std::max)(1, h >> i));
    total += ((mw + 3) / 4) * ((mh + 3) / 4) * 16;
  }
  return total;
}

inline std::string KeyHex(const std::string& s) {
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
  std::snprintf(buf, sizeof(buf), "%016llx%016llx", static_cast<unsigned long long>(h1),
                static_cast<unsigned long long>(h2));
  return buf;
}

inline bool EndsWith(const std::string& s, const std::string& tail) noexcept {
  return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

class Cache {
 public:
  using Report = void (*)(size_t removedFiles, uint64_t totalBytes);

  explicit Cache(std::filesystem::path dir, Limits limits = {}, Report report = nullptr)
      : dir_(std::move(dir)), limits_(limits), report_(report) {}

  std::filesystem::path PathFor(const std::string& key) const { return dir_ / (KeyHex(key) + kSuffix); }

  bool Load(const std::string& key, Image& out) noexcept {
    try {
      StartWorker();
      const auto path = PathFor(key);
      std::error_code ec;
      if (!std::filesystem::is_regular_file(path, ec) || ec) return false;
      const auto size = std::filesystem::file_size(path, ec);
      if (ec || size < sizeof(Header)) return false;
      std::ifstream in(path, std::ios::binary);
      Header hdr{};
      if (!in || !in.read(reinterpret_cast<char*>(&hdr), sizeof(hdr))) return false;
      if (hdr.magic != Header{}.magic || hdr.version != Header{}.version) return false;
      const uint64_t expected = Bc7Bytes(hdr.w, hdr.h, hdr.mips);
      if (expected == 0 || uint64_t(size) != sizeof(hdr) + expected) return false;
      Image img;
      img.w = hdr.w; img.h = hdr.h; img.mips = hdr.mips; img.linear = hdr.linear != 0;
      img.bc7.resize(size_t(expected));
      if (!in.read(reinterpret_cast<char*>(img.bc7.data()), std::streamsize(expected))) return false;
      out = std::move(img);
      {
        std::lock_guard<std::mutex> lock(mutex_);
        touches_.insert(path);  // the worker refreshes its LRU timestamp
      }
      wake_.notify_one();
      return true;
    } catch (...) { return false; }
  }

  void Save(const std::string& slot, const std::string& key, Image&& image) noexcept {
    try {
      const uint64_t expected = Bc7Bytes(image.w, image.h, image.mips);
      if (expected == 0 || image.bc7.size() != expected) return;
      if (!StartWorker()) return;
      {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = pending_.find(slot);
        if (it != pending_.end()) {
          pendingBytes_ -= it->second.image.bc7.size();
          pending_.erase(it);
        }
        if (pendingBytes_ + image.bc7.size() > limits_.maxPendingBytes * 2) return;  // disk cannot keep up
        pendingBytes_ += image.bc7.size();
        pending_.emplace(slot, Job{key, std::move(image), Clock::now() + limits_.settle});
      }
      wake_.notify_one();
    } catch (...) {}
  }

  // Test support: true once nothing is queued or being written.
  bool Idle() {
    std::lock_guard<std::mutex> lock(mutex_);
    return started_ && ready_ && pending_.empty() && touches_.empty() && !busy_;
  }

 private:
  using Clock = std::chrono::steady_clock;
  struct Job {
    std::string key;
    Image image;
    Clock::time_point readyAt;
  };

  bool StartWorker() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (started_) return true;
    if (startFailed_) return false;
    try {
      // Detached on purpose: the owner leaks this object, and process exit simply ends the thread. A half
      // written file only ever exists under its .tmp name and is deleted by the next startup prune.
      std::thread([this] { Run(); }).detach();
      started_ = true;
    } catch (...) { startFailed_ = true; }
    return started_;
  }

  void Run() noexcept {
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    Prune(true);
    std::unique_lock<std::mutex> lock(mutex_);
    ready_ = true;
    for (;;) {
      try {
        if (!touches_.empty()) {
          std::set<std::filesystem::path> touched;
          touched.swap(touches_);
          busy_ = true;
          lock.unlock();
          for (const auto& p : touched) {
            std::error_code ec;
            std::filesystem::last_write_time(p, std::filesystem::file_time_type::clock::now(), ec);
          }
          lock.lock();
          busy_ = false;
          continue;
        }
        if (pending_.empty()) {
          wake_.wait(lock, [this] { return !pending_.empty() || !touches_.empty(); });
          continue;
        }
        auto next = std::min_element(pending_.begin(), pending_.end(),
                                     [](const auto& a, const auto& b) { return a.second.readyAt < b.second.readyAt; });
        if (next->second.readyAt > Clock::now() && pendingBytes_ <= limits_.maxPendingBytes) {
          const auto until = next->second.readyAt;
          wake_.wait_until(lock, until);
          continue;
        }
        Job job = std::move(next->second);
        pendingBytes_ -= job.image.bc7.size();
        pending_.erase(next);
        busy_ = true;
        lock.unlock();
        Write(job);
        lock.lock();
        busy_ = false;
      } catch (...) {
        if (!lock.owns_lock()) lock.lock();
        busy_ = false;
      }
    }
  }

  void Write(const Job& job) noexcept {
    try {
      std::error_code ec;
      std::filesystem::create_directories(dir_, ec);
      if (ec) return;
      const auto space = std::filesystem::space(dir_, ec);
      const uint64_t bytes = sizeof(Header) + job.image.bc7.size();
      if (!ec && uint64_t(space.available) < limits_.minFreeBytes + bytes) return;
      const auto finalPath = PathFor(job.key);
      auto tmpPath = finalPath;
      tmpPath += ".tmp";
      Header hdr;
      hdr.w = job.image.w; hdr.h = job.image.h; hdr.mips = job.image.mips; hdr.linear = job.image.linear ? 1u : 0u;
      bool ok = false;
      {
        std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
        if (out) {
          out.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
          out.write(reinterpret_cast<const char*>(job.image.bc7.data()), std::streamsize(job.image.bc7.size()));
          out.flush();
          ok = out.good();
        }
      }
      const auto replaced = std::filesystem::file_size(finalPath, ec);
      const uint64_t oldBytes = ec ? 0 : uint64_t(replaced);
      if (ok) {
        std::filesystem::rename(tmpPath, finalPath, ec);
        ok = !ec;
      }
      if (!ok) {
        std::filesystem::remove(tmpPath, ec);
        return;
      }
      diskBytes_ += bytes - (std::min)(oldBytes, bytes);
      if (diskBytes_ > limits_.maxDiskBytes) Prune(false);
    } catch (...) {}
  }

  // Worker thread only.
  void Prune(bool startup) noexcept {
    try {
      struct File { std::filesystem::path path; uint64_t size; std::filesystem::file_time_type used; };
      std::vector<File> files;
      std::vector<std::filesystem::path> stale;
      uint64_t total = 0;
      std::error_code ec;
      for (std::filesystem::directory_iterator it(dir_, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code fe;
        if (!it->is_regular_file(fe) || fe) continue;
        const auto name = it->path().filename().u8string();
        const std::string n(name.begin(), name.end());
        if (EndsWith(n, kSuffix)) {
          const auto size = it->file_size(fe);
          if (fe) continue;
          const auto used = it->last_write_time(fe);
          files.push_back({it->path(), uint64_t(size), fe ? (std::filesystem::file_time_type::min)() : used});
          total += uint64_t(size);
        } else if (startup && (EndsWith(n, ".bc7") || n.find(".tmp") != std::string::npos)) {
          stale.push_back(it->path());
        }
      }
      size_t removed = 0;
      for (const auto& p : stale) {
        std::error_code re;
        if (std::filesystem::remove(p, re) && !re) ++removed;
      }
      if (total > limits_.maxDiskBytes) {
        const uint64_t target = limits_.maxDiskBytes / 10 * 9;
        std::sort(files.begin(), files.end(), [](const File& a, const File& b) { return a.used < b.used; });
        for (const auto& f : files) {
          if (total <= target) break;
          std::error_code re;
          if (std::filesystem::remove(f.path, re) && !re) {
            total -= f.size;
            ++removed;
          }
        }
      }
      diskBytes_ = total;
      if (report_ && removed != 0) report_(removed, total);
    } catch (...) {}
  }

  const std::filesystem::path dir_;
  const Limits limits_;
  const Report report_;
  std::mutex mutex_;
  std::condition_variable wake_;
  std::map<std::string, Job> pending_;
  std::set<std::filesystem::path> touches_;
  size_t pendingBytes_ = 0;
  uint64_t diskBytes_ = 0;  // worker thread only
  bool started_ = false, startFailed_ = false, ready_ = false, busy_ = false;
};

}  // namespace EiemCompositeDiskCache
