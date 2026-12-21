// Writing screenshots.

// a PNG without compression: enough for screenshots, and no library
static void writePng(const std::wstring& path, const uint8_t* px, uint32_t w, uint32_t h) {
  static uint32_t T[256];
  if (!T[1])
    for (uint32_t i = 0; i < 256; i++) {
      uint32_t c = i;
      for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      T[i] = c;
    }
  FILE* f = _wfopen(path.c_str(), L"wb");
  if (!f) return;
  auto be = [](std::vector<uint8_t>& v, uint32_t x) {
    for (int s = 24; s >= 0; s -= 8) v.push_back(uint8_t(x >> s));
  };
  auto chunk = [&](const char* id, const std::vector<uint8_t>& d) {
    std::vector<uint8_t> o;
    be(o, (uint32_t)d.size());
    o.insert(o.end(), id, id + 4);
    o.insert(o.end(), d.begin(), d.end());
    uint32_t c = ~0u;
    for (size_t i = 4; i < o.size(); i++) c = T[(c ^ o[i]) & 255] ^ (c >> 8);
    be(o, ~c);
    fwrite(o.data(), 1, o.size(), f);
  };
  const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
  fwrite(sig, 1, 8, f);
  std::vector<uint8_t> hd;
  be(hd, w);
  be(hd, h);
  hd.insert(hd.end(), { 8, 2, 0, 0, 0 });
  chunk("IHDR", hd);
  std::vector<uint8_t> z = { 0x78, 1 };
  uint32_t a = 1, b = 0;
  for (uint32_t y = 0; y < h; y++) {
    uint32_t n = w * 3 + 1;
    z.push_back(y + 1 == h);
    z.insert(z.end(), { uint8_t(n), uint8_t(n >> 8), uint8_t(~n), uint8_t(~n >> 8) });
    size_t s = z.size();
    z.push_back(0);
    for (uint32_t x = 0; x < w; x++) {
      const uint8_t* p = px + 4 * (x + (size_t)w * y);
      z.insert(z.end(), { p[0], p[1], p[2] });
    }
    for (size_t i = s; i < z.size(); i++) {
      a = (a + z[i]) % 65521;
      b = (b + a) % 65521;
    }
  }
  be(z, b << 16 | a);
  chunk("IDAT", z);
  chunk("IEND", {});
  fclose(f);
}
