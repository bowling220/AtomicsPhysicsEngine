// How the picture is made, compared: each mode at the same places, standing still and turning, with its frame rate and how far it
// is from the same scene drawn at full size. Included by beachmap.cpp.
std::string testPicture(void (*pump)()) {
  std::string log;
  char b[300];
  Game& G = *game;
  G.hint = -1;
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  const planet::D3 start = G.home[1], sea = G.home[0], side = planet::cross(start, sea);
  auto off = [&](planet::D3 n, double ahead, double right) {
    const planet::D3 f = planet::unit(sea - n * planet::dot(sea, n)), r = planet::cross(f, n);
    return planet::unit(n + f * (ahead / planet::R) + r * (right / planet::R));
  };
  planet::D3 in = off(start, -900, 0);
  for (double d = 600; d < 30000 && planet::height(in, true) < 6; d += 200) in = off(start, -d, d * 0.3);
  vk::Buffer hold = ctx.readback((VkDeviceSize)ctx.size.width * ctx.size.height * 4);
  const size_t n = (size_t)ctx.size.width * ctx.size.height * 4;
  auto grab = [&] {
    G.film = &hold;
    G.frame(0);
    vkDeviceWaitIdle(ctx.dev);
    G.film = nullptr;
    std::vector<uint8_t> v(n);
    memcpy(v.data(), hold.map, n);
    return v;
  };

  struct Place {
    const wchar_t* name;
    planet::D3 n, look;
    double above;
    float pitch;
  };

  const Place P[] = { { L"shore", start, side + sea * 0.35, 1.7, -0.16f },
                      { L"inland", in, sea * -1.0, 1.6, -0.18f },
                      { L"air", off(start, -120, 0), sea + side, 120, -0.45f } };
  const int order[] = { 1, 2, 3, 4 };
  for (auto& p : P) {
    G.placeOn(p.n, p.look, p.above);
    G.pitch = p.pitch;
    G.fly = true;
    run(300);
    const float yaw = G.yaw;
    std::vector<uint8_t> whole;
    for (int m : order) {
      picture.mode = m;
      G.yaw = yaw;
      run(50);
      vkDeviceWaitIdle(ctx.dev);
      const auto t0 = std::chrono::steady_clock::now();
      run(90);
      vkDeviceWaitIdle(ctx.dev);
      const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 90;
      // time stands still: what is left is the picture itself
      for (int i = 0; i < 40; i++) {
        pump();
        G.control(0);
        G.frame(0);
      }
      const auto a = grab();
      if (m == 1) whole = a;
      double d = 0;
      if (!whole.empty())
        for (size_t i = 0; i < n; i++)
          if ((i & 3) != 3) {
            const double q = double(a[i]) - whole[i];
            d += q * q;
          }
      const double psnr = whole.empty() || m == 1 ? 0 : 10 * std::log10(255.0 * 255 / std::max(1e-9, d / (n * 0.75)));
      snprintf(b, sizeof b,
               "%-7ls %-9s %4u x %-4u %6.2f ms %4.0f fps   simulation %.2f, scene %.2f, putting together %.2f ms   %.1f dB\n",
               p.name, Picture::NAME[m], ctx.low.width, ctx.low.height, ms, 1000 / ms, ctx.ms[1], ctx.ms[3], ctx.ms[4], psnr);
      log += b;
      writePng(docs + L"\\picture_" + p.name + L"_" + std::to_wstring(m) + L".png", a.data(), ctx.size.width, ctx.size.height);
      {
        const char* D[] = { "bodies", "plants", "land and water", "sky", "particles" };
        G.beach.profile = true;
        run(60);
        const size_t q = G.beach.names.size();
        log += "          drawing:";
        for (int i = 0; i < 5; i++) {
          snprintf(b, sizeof b, " %s %.2f", D[i], ctx.ms[q + i]);
          log += b;
        }
        log += "\n";
        G.beach.profile = false;
        run(5);
      }
      for (int i = 0; i < 30; i++) {
        G.yaw += 0.02f;
        run(1);
      }
      G.shot = docs + L"\\picture_" + p.name + L"_" + std::to_wstring(m) + L"_turning.png";
      G.yaw += 0.02f;
      run(1);
      G.yaw = yaw;
    }
  }
  ctx.destroy(hold);
  picture.mode = 3;
  return log;
}
