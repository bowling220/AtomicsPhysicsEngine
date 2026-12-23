// A shader pack's files: a folder, or a zip that is read here without help. Also the PNG pictures packs carry.
#pragma once
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace pack {

using Bytes = std::vector<uint8_t>;

// raw deflate (RFC 1951). Throws at anything that does not fit, so a broken file cannot do harm
struct Inflate {
  const uint8_t* in;
  size_t n, at = 0, most;
  uint32_t held = 0;
  int bits = 0;
  Bytes out;

  Inflate(const uint8_t* d, size_t size, size_t limit) : in(d), n(size), most(limit) {}

  uint32_t take(int k) {
    while (bits < k) {
      if (at >= n) throw std::runtime_error("the packed data ends too early");
      held |= (uint32_t)in[at++] << bits;
      bits += 8;
    }
    const uint32_t v = held & ((1u << k) - 1);
    held >>= k;
    bits -= k;
    return v;
  }

  struct Codes {
    uint16_t count[16] = {}, symbol[320] = {};

    void set(const uint8_t* length, int k) {
      memset(count, 0, sizeof count);
      for (int i = 0; i < k; i++) count[length[i]]++;
      count[0] = 0;
      uint16_t from[16] = {};
      for (int i = 1; i < 15; i++) from[i + 1] = from[i] + count[i];
      for (int i = 0; i < k; i++)
        if (length[i]) symbol[from[length[i]]++] = (uint16_t)i;
    }
  };

  int symbol(const Codes& c) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
      code |= (int)take(1);
      if (code - c.count[len] < first) return c.symbol[index + code - first];
      index += c.count[len];
      first = (first + c.count[len]) << 1;
      code <<= 1;
    }
    throw std::runtime_error("the packed data is damaged");
  }

  void put(uint8_t b) {
    if (out.size() >= most) throw std::runtime_error("the packed data is larger than it says");
    out.push_back(b);
  }

  void block(const Codes& literal, const Codes& distance) {
    static const uint16_t L[] = { 3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                  31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const uint16_t D[] = { 1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                  193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    for (;;) {
      int s = symbol(literal);
      if (s < 256) {
        put((uint8_t)s);
        continue;
      }
      if (s == 256) return;
      s -= 257;
      if (s > 28) throw std::runtime_error("the packed data is damaged");
      size_t length = L[s] + take(s < 8 || s == 28 ? 0 : s / 4 - 1);
      const int d = symbol(distance);
      if (d > 29) throw std::runtime_error("the packed data is damaged");
      const size_t back = D[d] + take(d < 4 ? 0 : d / 2 - 1);
      if (back > out.size()) throw std::runtime_error("the packed data is damaged");
      while (length--) put(out[out.size() - back]);
    }
  }

  Bytes run() {
    for (bool last = false; !last;) {
      last = take(1);
      const uint32_t kind = take(2);
      if (kind == 0) {
        held = 0;
        bits = 0;
        if (at + 4 > n) throw std::runtime_error("the packed data ends too early");
        const size_t k = in[at] | in[at + 1] << 8;
        at += 4;
        if (at + k > n) throw std::runtime_error("the packed data ends too early");
        for (size_t i = 0; i < k; i++) put(in[at++]);
        continue;
      }
      uint8_t length[320] = {};
      Codes literal, distance;
      if (kind == 1) {
        for (int i = 0; i < 288; i++) length[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
        literal.set(length, 288);
        for (int i = 0; i < 30; i++) length[i] = 5;
        distance.set(length, 30);
      } else if (kind == 2) {
        static const uint8_t ORDER[] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
        const int lits = take(5) + 257, dists = take(5) + 1, many = take(4) + 4;
        for (int i = 0; i < many; i++) length[ORDER[i]] = (uint8_t)take(3);
        Codes lengths;
        lengths.set(length, 19);
        memset(length, 0, sizeof length);
        for (int i = 0; i < lits + dists;) {
          const int s = symbol(lengths);
          if (s < 16) {
            length[i++] = (uint8_t)s;
            continue;
          }
          if (s == 16 && !i) throw std::runtime_error("the packed data is damaged");
          const uint8_t v = s == 16 ? length[i - 1] : 0;
          int k = s == 16 ? 3 + take(2) : s == 17 ? 3 + take(3) : 11 + take(7);
          if (i + k > lits + dists) throw std::runtime_error("the packed data is damaged");
          while (k--) length[i++] = v;
        }
        literal.set(length, lits);
        distance.set(length + lits, dists);
      } else throw std::runtime_error("the packed data is damaged");
      block(literal, distance);
    }
    return std::move(out);
  }
};

// everything under shaders/ of a pack, by its path from there
struct Files {
  std::map<std::string, Bytes> all;

  bool has(const std::string& f) const { return all.count(f) != 0; }

  std::string text(const std::string& f) const {
    auto i = all.find(f);
    if (i == all.end()) return "";
    std::string s(i->second.begin(), i->second.end()), t;
    if (s.rfind("\xEF\xBB\xBF", 0) == 0) s.erase(0, 3);
    for (char c : s)
      if (c != '\r') t += c;
    return t;
  }

  static Files open(const std::filesystem::path& p) {
    Files f;
    if (std::filesystem::is_directory(p)) {
      const auto root = p / "shaders";
      if (std::filesystem::is_directory(root))
        for (auto& e : std::filesystem::recursive_directory_iterator(root))
          if (e.is_regular_file() && e.file_size() < LARGEST)
            f.all[std::filesystem::relative(e.path(), root).generic_string()] = whole(e.path());
    } else f.unzip(whole(p));
    if (f.all.empty()) throw std::runtime_error("it has no folder named shaders");
    return f;
  }

private:
  static constexpr size_t LARGEST = 64 << 20;

  static Bytes whole(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) throw std::runtime_error("it cannot be read");
    return Bytes(std::istreambuf_iterator<char>(f), {});
  }

  void unzip(const Bytes& z) {
    auto u16 = [&](size_t i) { return i + 2 <= z.size() ? uint32_t(z[i] | z[i + 1] << 8) : 0u; };
    auto u32 = [&](size_t i) { return u16(i) | u16(i + 2) << 16; };
    if (z.size() < 22) throw std::runtime_error("it is not a zip");
    size_t end = z.size() - 22;
    while (u32(end) != 0x06054b50) {
      if (!end || z.size() - end > 66000) throw std::runtime_error("it is not a zip");
      end--;
    }
    size_t at = u32(end + 16), total = 0;
    for (uint32_t i = u16(end + 10); i--;) {
      if (u32(at) != 0x02014b50 || at + 46 > z.size()) throw std::runtime_error("the zip is damaged");
      const uint32_t how = u16(at + 10), packed = u32(at + 20), size = u32(at + 24), name = u16(at + 28), from = u32(at + 42);
      if (at + 46 + name > z.size()) throw std::runtime_error("the zip is damaged");
      std::string path((const char*)&z[at + 46], name);
      at += 46 + name + u16(at + 30) + u16(at + 32);
      const size_t cut = path.rfind("shaders/", 0) == 0 ? 0 : path.find("/shaders/");
      if (cut == std::string::npos || path.back() == '/') continue;
      path = path.substr(cut ? cut + 9 : 8);
      const size_t data = (size_t)from + 30 + u16(from + 26) + u16(from + 28);
      if (data + packed > z.size() || size > LARGEST || (total += size) > 4 * LARGEST)
        throw std::runtime_error("the zip is damaged");
      if (how == 0) all[path] = Bytes(z.begin() + data, z.begin() + data + packed);
      else if (how == 8) all[path] = Inflate(z.data() + data, packed, size).run();
      else throw std::runtime_error("the zip is packed in a way that is not known here");
    }
  }
};

struct Bitmap {
  uint32_t w = 0, h = 0;
  Bytes rgba;
};

// PNG with 8 bits a channel, not interlaced: what packs use
inline Bitmap png(const Bytes& f) {
  auto u32 = [&](size_t i) { return (uint32_t)f[i] << 24 | f[i + 1] << 16 | f[i + 2] << 8 | f[i + 3]; };
  if (f.size() < 33 || memcmp(f.data(), "\x89PNG\r\n\x1a\n", 8)) throw std::runtime_error("a picture is not a PNG");
  Bitmap b;
  Bytes packed, colours, clear;
  int kind = 0;
  for (size_t at = 8; at + 12 <= f.size();) {
    const size_t n = u32(at), d = at + 8;
    if (d + n + 4 > f.size()) break;
    if (!memcmp(&f[at + 4], "IHDR", 4) && n >= 13) {
      b.w = u32(d);
      b.h = u32(d + 4);
      kind = f[d + 9];
      if (f[d + 8] != 8 || f[d + 12] || !b.w || !b.h || b.w > 8192 || b.h > 8192)
        throw std::runtime_error("a picture is of a kind that is not known here");
    } else if (!memcmp(&f[at + 4], "PLTE", 4)) colours.assign(&f[d], &f[d] + n);
    else if (!memcmp(&f[at + 4], "tRNS", 4)) clear.assign(&f[d], &f[d] + n);
    else if (!memcmp(&f[at + 4], "IDAT", 4)) packed.insert(packed.end(), &f[d], &f[d] + n);
    at = d + n + 4;
  }
  const size_t ch = kind == 0 || kind == 3 ? 1 : kind == 4 ? 2 : kind == 2 ? 3 : 4, row = b.w * ch;
  if (packed.size() < 6) throw std::runtime_error("a picture is damaged");
  Bytes raw = Inflate(packed.data() + 2, packed.size() - 2, (row + 1) * b.h).run();
  if (raw.size() < (row + 1) * b.h) throw std::runtime_error("a picture is damaged");
  b.rgba.resize((size_t)b.w * b.h * 4);
  for (size_t y = 0; y < b.h; y++) {
    uint8_t* r = &raw[y * (row + 1) + 1];
    const uint8_t* over = y ? r - row - 1 : nullptr;
    const int how = r[-1];
    for (size_t i = 0; i < row; i++) {
      const int l = i >= ch ? r[i - ch] : 0, u = over ? over[i] : 0, c = over && i >= ch ? over[i - ch] : 0;
      const int p = l + u - c, a = abs(p - l), bb = abs(p - u), cc = abs(p - c);
      r[i] = uint8_t(r[i] + (how == 1   ? l
                             : how == 2 ? u
                             : how == 3 ? (l + u) / 2
                             : how == 4 ? (a <= bb && a <= cc ? l
                                           : bb <= cc         ? u
                                                              : c)
                                        : 0));
    }
    for (size_t x = 0; x < b.w; x++) {
      const uint8_t* s = r + x * ch;
      uint8_t* t = &b.rgba[(y * b.w + x) * 4];
      if (kind == 3) {
        for (int k = 0; k < 3; k++) t[k] = s[0] * 3u + k < colours.size() ? colours[s[0] * 3 + k] : 0;
        t[3] = s[0] < clear.size() ? clear[s[0]] : 255;
      } else {
        for (int k = 0; k < 3; k++) t[k] = s[ch >= 3 ? k : 0];
        t[3] = ch == 4 ? s[3] : ch == 2 ? s[1] : 255;
      }
    }
  }
  return b;
}

}  // namespace pack
