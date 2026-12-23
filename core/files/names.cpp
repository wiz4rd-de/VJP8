#include "files/names.h"

#include <algorithm>
#include <cctype>
#include <cstring>

#include "files/nfc_tables.h"

namespace vsx8 {

namespace {
constexpr uint32_t SBase = 0xAC00, LBase = 0x1100, VBase = 0x1161, TBase = 0x11A7;
constexpr uint32_t LCount = 19, VCount = 21, TCount = 28, NCount = VCount * TCount, SCount = LCount * NCount;

int ccc(uint32_t cp) {
  int lo = 0, hi = nfc::kCccCount - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    if (nfc::kCcc[mid].cp == cp) return nfc::kCcc[mid].ccc;
    if (nfc::kCcc[mid].cp < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return 0;
}

void decompose(uint32_t cp, std::vector<uint32_t>& out) {
  if (cp >= SBase && cp < SBase + SCount) {
    const uint32_t s = cp - SBase;
    out.push_back(LBase + s / NCount);
    out.push_back(VBase + (s % NCount) / TCount);
    if (s % TCount) out.push_back(TBase + s % TCount);
    return;
  }
  int lo = 0, hi = nfc::kDecompCount - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    const nfc::Decomp& d = nfc::kDecomp[mid];
    if (d.cp == cp) {
      for (int i = 0; i < d.len; ++i) out.push_back(nfc::kDecompData[d.offset + i]);
      return;
    }
    if (d.cp < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  out.push_back(cp);
}

uint32_t compose(uint32_t a, uint32_t b) {
  // Hangul LV and LV + T
  if (a >= LBase && a < LBase + LCount && b >= VBase && b < VBase + VCount)
    return SBase + ((a - LBase) * VCount + (b - VBase)) * TCount;
  if (a >= SBase && a < SBase + SCount && (a - SBase) % TCount == 0 && b > TBase && b < TBase + TCount)
    return a + (b - TBase);
  int lo = 0, hi = nfc::kCompCount - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    const nfc::Comp& c = nfc::kComp[mid];
    if (c.first == a && c.second == b) return c.composite;
    if (c.first < a || (c.first == a && c.second < b)) lo = mid + 1;
    else hi = mid - 1;
  }
  return 0;
}
}  // namespace

std::vector<uint32_t> utf8Decode(const std::string& s) {
  std::vector<uint32_t> out;
  size_t i = 0;
  while (i < s.size()) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    size_t n;
    uint32_t cp;
    if (c < 0x80) {
      out.push_back(c);
      ++i;
      continue;
    } else if ((c & 0xE0) == 0xC0) {
      cp = c & 0x1F;
      n = 1;
    } else if ((c & 0xF0) == 0xE0) {
      cp = c & 0x0F;
      n = 2;
    } else if ((c & 0xF8) == 0xF0) {
      cp = c & 0x07;
      n = 3;
    } else {
      out.push_back(0xFFFD);
      ++i;
      continue;
    }
    bool ok = i + n < s.size();
    for (size_t k = 1; ok && k <= n; ++k) {
      const unsigned char cc = static_cast<unsigned char>(s[i + k]);
      if ((cc & 0xC0) != 0x80) ok = false;
      else cp = (cp << 6) | (cc & 0x3F);
    }
    if (!ok) {
      out.push_back(0xFFFD);
      ++i;
      continue;
    }
    out.push_back(cp);
    i += n + 1;
  }
  return out;
}

std::vector<uint32_t> toNfc(const std::vector<uint32_t>& cps) {
  std::vector<uint32_t> d;
  d.reserve(cps.size() * 2);
  for (uint32_t cp : cps) decompose(cp, d);
  // canonical ordering: stable sort of each run of non-starters by combining class
  for (size_t i = 0; i < d.size();) {
    if (ccc(d[i]) == 0) { ++i; continue; }
    size_t j = i;
    while (j < d.size() && ccc(d[j]) != 0) ++j;
    std::stable_sort(d.begin() + static_cast<long>(i), d.begin() + static_cast<long>(j),
                     [](uint32_t a, uint32_t b) { return ccc(a) < ccc(b); });
    i = j;
  }
  // canonical composition
  std::vector<uint32_t> out;
  out.reserve(d.size());
  long starter = -1;
  int lastClass = -1;
  for (uint32_t cp : d) {
    const int cc = ccc(cp);
    if (starter >= 0) {
      const bool blocked = !(lastClass < cc || (lastClass == 0 && static_cast<long>(out.size()) - 1 == starter));
      if (!blocked) {
        const uint32_t c = compose(out[static_cast<size_t>(starter)], cp);
        if (c) {
          out[static_cast<size_t>(starter)] = c;
          continue;
        }
      }
    }
    if (cc == 0) starter = static_cast<long>(out.size());
    lastClass = cc;
    out.push_back(cp);
  }
  return out;
}

std::string normalizeText(const std::string& utf8, int max) {
  std::string s;
  for (uint32_t cp : toNfc(utf8Decode(utf8))) {
    if (static_cast<int>(s.size()) == max) break;
    s.push_back((cp >= 0x20 && cp <= 0x7E) ? static_cast<char>(cp) : '?');
  }
  while (!s.empty() && s.back() == ' ') s.pop_back();
  return s;
}

Name normalizeName(const std::string& utf8) {
  const std::string s = normalizeText(utf8, kNameMax);
  Name n;
  std::memset(n.c, 0, sizeof n.c);
  std::memcpy(n.c, s.data(), s.size());
  return n;
}

std::string patchExportName(const Name& name) { return exportName(name.c, "patch"); }

std::string exportName(const std::string& name, const char* fallback) {
  std::string s;
  for (const char c : name) {
    const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
                    c == '_' || c == ' ';
    s.push_back(ok ? c : '_');
  }
  if (s.find_first_not_of('_') == std::string::npos) return fallback;
  std::string up;
  for (char c : s) up.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
  static const char* reserved[] = {"CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6",
                                   "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7",
                                   "LPT8", "LPT9"};
  for (const char* r : reserved)
    if (up == r) return s + "_";
  return s;
}

}  // namespace vsx8
