#pragma once
// 自定义图标在进程间传递用的辅助函数。
//
// TSF 文本服务会加载进 Text Services 宿主进程，Windows 11 的开始菜单、
// 搜索框等宿主是 AppContainer，无法读取用户目录（%APPDATA%\Rime）下的
// 自定义 ico 文件，语言栏图标只能回落到 DLL 内置资源。这里由 server 端
// 把图标内容随 UIStyle 一起下发，TSF 端在内存中重建 HICON，绕开文件权限。

#include <windows.h>

#include <algorithm>
#include <array>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace weasel {

#pragma pack(push, 1)
struct IconDirHeader {
  WORD reserved;
  WORD type;
  WORD count;
};

struct IconDirEntry {
  BYTE width;
  BYTE height;
  BYTE color_count;
  BYTE reserved;
  WORD planes;
  WORD bit_count;
  DWORD bytes_in_res;
  DWORD image_offset;
};
#pragma pack(pop)

inline bool IsPngImage(const unsigned char* image, size_t len) {
  static const unsigned char kSignature[8] = {0x89, 'P',  'N',  'G',
                                              0x0D, 0x0A, 0x1A, 0x0A};
  return len >= sizeof(kSignature) &&
         std::memcmp(image, kSignature, sizeof(kSignature)) == 0;
}

inline std::string Base64Encode(const unsigned char* data, size_t len) {
  static const char kTable[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve((len + 2) / 3 * 4);
  size_t i = 0;
  for (; i + 2 < len; i += 3) {
    const unsigned int v =
        (static_cast<unsigned int>(data[i]) << 16) |
        (static_cast<unsigned int>(data[i + 1]) << 8) | data[i + 2];
    out += kTable[(v >> 18) & 0x3F];
    out += kTable[(v >> 12) & 0x3F];
    out += kTable[(v >> 6) & 0x3F];
    out += kTable[v & 0x3F];
  }
  if (i + 1 == len) {
    const unsigned int v = static_cast<unsigned int>(data[i]) << 16;
    out += kTable[(v >> 18) & 0x3F];
    out += kTable[(v >> 12) & 0x3F];
    out += "==";
  } else if (i + 2 == len) {
    const unsigned int v = (static_cast<unsigned int>(data[i]) << 16) |
                           (static_cast<unsigned int>(data[i + 1]) << 8);
    out += kTable[(v >> 18) & 0x3F];
    out += kTable[(v >> 12) & 0x3F];
    out += kTable[(v >> 6) & 0x3F];
    out += '=';
  }
  return out;
}

inline std::vector<unsigned char> Base64Decode(const std::string& text) {
  static const std::array<int8_t, 256> table = [] {
    std::array<int8_t, 256> t;
    t.fill(-1);
    const char* alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (int i = 0; alphabet[i]; ++i)
      t[static_cast<unsigned char>(alphabet[i])] = static_cast<int8_t>(i);
    return t;
  }();
  std::vector<unsigned char> out;
  out.reserve(text.size() / 4 * 3);
  unsigned int buffer = 0;
  int bits = 0;
  for (const char ch : text) {
    if (ch == '=')
      break;
    const int value = table[static_cast<unsigned char>(ch)];
    if (value < 0)
      continue;  // 跳过空白与非法字符
    buffer = (buffer << 6) | static_cast<unsigned int>(value);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push_back(static_cast<unsigned char>((buffer >> bits) & 0xFF));
    }
  }
  return out;
}

// 只保留不超过 max_size 的图像再传到 TSF：语言栏只显示 16~32 px 的小图标，
// 没必要每次都把几百 KB 的全尺寸 ico 塞进 IPC 样式包。
inline std::vector<unsigned char> TrimIcoForIpc(
    const std::vector<unsigned char>& ico,
    int max_size = 48,
    size_t max_bytes = 8 * 1024) {
  std::vector<unsigned char> result;
  if (ico.size() < sizeof(IconDirHeader))
    return result;
  const auto header = *reinterpret_cast<const IconDirHeader*>(ico.data());
  if (header.type != 1 || header.count == 0)
    return result;
  const size_t dir_size =
      sizeof(IconDirHeader) +
      static_cast<size_t>(header.count) * sizeof(IconDirEntry);
  if (ico.size() < dir_size)
    return result;

  std::vector<const IconDirEntry*> usable;
  std::vector<const IconDirEntry*> picked;
  for (size_t i = 0; i < header.count; ++i) {
    const auto* entry = reinterpret_cast<const IconDirEntry*>(
        ico.data() + sizeof(IconDirHeader) + i * sizeof(IconDirEntry));
    const size_t image_end =
        static_cast<size_t>(entry->image_offset) + entry->bytes_in_res;
    if (image_end > ico.size())
      return std::vector<unsigned char>();  // 文件损坏，宁可不传
    if (IsPngImage(ico.data() + entry->image_offset, entry->bytes_in_res))
      continue;  // PNG 压缩的条目无法用 CreateIconFromResourceEx 构造
    usable.push_back(entry);
    const int width = entry->width ? entry->width : 256;
    if (max_size <= 0 || width <= max_size)
      picked.push_back(entry);
  }
  if (picked.empty()) {
    // 没有小尺寸图像时退回最小的一张，宁可缩放也不要丢图标
    const IconDirEntry* smallest = nullptr;
    int smallest_width = INT_MAX;
    for (const auto* entry : usable) {
      const int width = entry->width ? entry->width : 256;
      if (width < smallest_width) {
        smallest = entry;
        smallest_width = width;
      }
    }
    if (!smallest)
      return result;
    picked.push_back(smallest);
  }

  // 按尺寸从小到大累加，超过 max_bytes 就截断：IPC 响应有 64KB 的管道
  // 缓冲上限，且语言栏优先使用小尺寸图像
  std::sort(picked.begin(), picked.end(),
            [](const IconDirEntry* a, const IconDirEntry* b) {
              return (a->width ? a->width : 256) <
                     (b->width ? b->width : 256);
            });
  size_t total_bytes = 0;
  std::vector<const IconDirEntry*> limited;
  for (const auto* entry : picked) {
    if (total_bytes + entry->bytes_in_res > max_bytes)
      break;
    limited.push_back(entry);
    total_bytes += entry->bytes_in_res;
  }
  if (limited.empty())
    return result;
  picked.swap(limited);

  IconDirHeader out_header = {0, 1, static_cast<WORD>(picked.size())};
  result.insert(result.end(),
                reinterpret_cast<const unsigned char*>(&out_header),
                reinterpret_cast<const unsigned char*>(&out_header) +
                    sizeof(out_header));
  size_t image_offset =
      sizeof(IconDirHeader) + picked.size() * sizeof(IconDirEntry);
  std::vector<unsigned char> images;
  for (const auto* entry : picked) {
    IconDirEntry out_entry = *entry;
    out_entry.image_offset = static_cast<DWORD>(image_offset + images.size());
    result.insert(result.end(),
                  reinterpret_cast<const unsigned char*>(&out_entry),
                  reinterpret_cast<const unsigned char*>(&out_entry) +
                      sizeof(out_entry));
    images.insert(images.end(), ico.data() + entry->image_offset,
                  ico.data() + entry->image_offset + entry->bytes_in_res);
  }
  result.insert(result.end(), images.begin(), images.end());
  return result;
}

// 从 ico 内容中挑出最接近目标尺寸的图像构造 HICON；返回的句柄由调用方
// 负责 DestroyIcon。cx <= 0 时按系统小图标尺寸处理。
inline HICON CreateIconFromIcoMemory(const std::vector<unsigned char>& ico,
                                     int cx,
                                     int cy) {
  if (ico.size() < sizeof(IconDirHeader))
    return nullptr;
  const auto header = *reinterpret_cast<const IconDirHeader*>(ico.data());
  if (header.type != 1 || header.count == 0)
    return nullptr;
  if (ico.size() < sizeof(IconDirHeader) +
                       static_cast<size_t>(header.count) * sizeof(IconDirEntry))
    return nullptr;

  const int target = cx > 0 ? cx : ::GetSystemMetrics(SM_CXSMICON);
  const IconDirEntry* best = nullptr;
  int best_width = 0;
  int best_delta = INT_MAX;
  for (size_t i = 0; i < header.count; ++i) {
    const auto* entry = reinterpret_cast<const IconDirEntry*>(
        ico.data() + sizeof(IconDirHeader) + i * sizeof(IconDirEntry));
    if (static_cast<size_t>(entry->image_offset) + entry->bytes_in_res >
        ico.size())
      continue;
    if (IsPngImage(ico.data() + entry->image_offset, entry->bytes_in_res))
      continue;
    const int width = entry->width ? entry->width : 256;
    const int delta = std::abs(width - target);
    // 距离相同时取更大的图，缩小后更清晰
    if (!best || delta < best_delta ||
        (delta == best_delta && width > best_width)) {
      best = entry;
      best_width = width;
      best_delta = delta;
    }
  }
  if (!best)
    return nullptr;
  return static_cast<HICON>(::CreateIconFromResourceEx(
      const_cast<BYTE*>(ico.data() + best->image_offset), best->bytes_in_res,
      TRUE, 0x00030000, cx, cy, LR_DEFAULTCOLOR));
}

}  // namespace weasel
