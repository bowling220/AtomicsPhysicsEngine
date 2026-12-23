// --beach-shot terrain moon [far near bang earth calm]: the moon from its own sky down to the dust, and the moon and the planet
// blown up, second by second. Writes docs\moon_*.png. Included by beachmap.cpp.
std::string testMoon(void (*pump)()) {
  using S = Settings;
  using planet::D3;
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = -1;
  const Settings keep = set_;
  set_.file.clear();
  set_.preset(3);
  set_.v[S::WEATHER] = 1;
  G.give();
  const wchar_t* line = wcsstr(GetCommandLineW(), L" terrain moon") + 13;
  const bool all = !wcsstr(line, L"far") && !wcsstr(line, L"near") && !wcsstr(line, L"bang") && !wcsstr(line, L"earth") &&
                   !wcsstr(line, L"calm");
  auto want = [&](const wchar_t* n) { return all || wcsstr(line, n); };
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const std::wstring& n) {
    G.shot = docs + L"\\moon_" + n + L".png";
    run(1);
  };
  auto note = [&](auto... a) {
    snprintf(b, sizeof b, a...);
    log += b;
  };
  auto say = [&](const char* what, bool good) { note("%-60s %s\n", what, good ? "ok" : "FAILED"); };
  auto speed = [&](const char* n) {
    vkDeviceWaitIdle(ctx.dev);
    const auto t0 = std::chrono::steady_clock::now();
    run(40);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 40;
    note("  %s: %.1f ms a frame, %.0f fps\n", n, ms, 1000 / ms);
  };
  auto lookTo = [&](D3 o) {
    D3 cx, cz;
    G.W.chart.axes(G.under(), cx, cz);
    const D3 u = planet::unit(o);
    G.yaw = (float)std::atan2(planet::dot(u, cx), planet::dot(u, cz));
    G.pitch = (float)std::asin(std::clamp(planet::dot(u, G.under()), -1.0, 1.0));
  };
  auto sunDir = [&] {
    const float a = G.sunAngle, t = 0.45f;
    return planet::unit(G.home[0] * (-std::cos(a) * std::cos(t)) + G.home[1] * std::sin(a) +
                        G.home[2] * (std::cos(a) * std::sin(t)));
  };
  // blown up: a picture at each of these seconds after the key
  auto bang = [&](const wchar_t* n) {
    const float T[] = { 0.8f, 1.5f, 1.8f, 2.4f, 3.5f, 5.5f, 9, 15, 30, 55 };
    in.hit['J'] = true;
    run(2);
    const auto& L = G.lost[planet::partner()];
    say("J blows it up", L.on);
    if (!L.on) return;
    const float y0 = G.yaw, p0 = G.pitch;
    for (float t : T) {
      while (L.age < t) run(1);
      G.yaw = y0;
      G.pitch = p0;
      run(1);
      wchar_t f[60];
      swprintf(f, 60, L"%s_%04.1f", n, t);
      pic(f);
      if (t == 3.5f || t == 30) speed(t < 4 ? "in the fire" : "pieces and ring");
    }
    G.use(Game::PUTBACK, true, 1 / 60.f);
    run(500);
    say("and it can be put back", !G.gone());
    pic(std::wstring(n) + L"_back");
  };
  const D3 start = G.home[1], sea = G.home[0];
  const float fov = set_.v[S::FOV];
  if (want(L"bang")) {  // the moon, from the planet at night and from close by in space
    G.sunAngle = 3.5f;
    G.placeOn(start, sea, 1.7);
    G.fly = true;
    for (int i = 0; i < 60 && planet::dot(planet::unit(G.other()), G.under()) < 0.35; i++) G.sunAngle += 0.1f;
    run(60);
    lookTo(G.other());
    run(4);
    pic(L"sky");
    set_.v[S::FOV] = 12;
    run(4);
    pic(L"sky_zoom");
    bang(L"bang");
    set_.v[S::FOV] = fov;
    run(2);
  }
  if (want(L"calm")) {  // without the moon the sea comes to rest
    G.placeOn(start, sea, 1.7);
    G.fly = true;
    G.pitch = -0.1f;
    run(200);
    for (int i = 0; i < 400 && G.beach.stateAt(1)[1] < G.beach.stateAt(1)[0] + 0.7f; i++) {  // out to where it is deep enough
      G.eye.x += 0.05f * std::sin(G.yaw);
      G.eye.z += 0.05f * std::cos(G.yaw);
      run(1);
    }
    auto swell = [&] {
      float lo = 1e9f, hi = -1e9f;
      for (int i = 0; i < 420; i++) {
        run(1);
        lo = std::min(lo, G.beach.stateAt(1)[1]);
        hi = std::max(hi, G.beach.stateAt(1)[1]);
      }
      return hi - lo;
    };
    const float was = swell();
    pic(L"calm_before");
    G.lost[1] = { true, false, 40.f, 0.5f, 0 };
    run(500);
    const float calm = swell();
    pic(L"calm_after");
    G.use(Game::PUTBACK, true, 1 / 60.f);
    run(900);
    const float again = swell();
    pic(L"calm_back");
    note("  the sea goes up and down by %.0f cm, without the moon by %.0f cm, with it back by %.0f cm\n", 100 * was, 100 * calm,
         100 * again);
    say("without a moon the waves stop", calm < 0.25f * was);
    say("they come back with it", again > 0.5f * was && !G.gone());
  }
  if (want(L"far") || want(L"near") || want(L"earth")) {
    G.goTo(1);
    const D3 s = sunDir(), Q = G.moonWay() * -1.0, p = planet::unit(Q + s * -planet::dot(Q, s)), c = planet::cross(s, p);
    auto at = [&](double sun, double turn) {
      return planet::unit(s * sun + (p * std::cos(turn) + c * std::sin(turn)) * std::sqrt(1 - sun * sun));
    };
    if (want(L"far")) {
      const double A[][2] = { { 0.85, 0.3 }, { 0.35, 1.6 }, { 0.30, 3.4 }, { 0.5, 4.9 } };
      int i = 0;
      for (auto& a : A) {
        const D3 q = at(a[0], a[1]);
        G.placeOn(q, Q, 62000);
        G.fly = true;
        G.pitch = -1.5f;
        run(12);
        wchar_t f[30];
        swprintf(f, 30, L"far_%d", ++i);
        pic(f);
      }
      speed("the whole moon");
      for (int k : { 0, 1, 4 }) {
        const double* g = planet::GREATS[k];
        const D3 n{ g[0], g[1], g[2] };
        D3 e = planet::unit(n + planet::cross(n, planet::unit(D3{ 0.3, 1, 0.2 })) * 0.25);
        G.placeOn(e, n, 5200);
        G.fly = true;
        G.pitch = -0.55f;
        run(12);
        note("  great crater %d: sun %.2f above it, floor %.0f m, rim %.0f m\n", k, planet::dot(n, s), planet::height(n),
             planet::height(planet::unit(n + planet::cross(n, planet::unit(D3{ 0.3, 1, 0.2 })) * g[3])));
        wchar_t f[30];
        swprintf(f, 30, L"great_%d", k);
        pic(f);
      }
    }
    const D3 spot = at(0.30, 0.9);
    if (want(L"near")) {
      G.placeOn(spot, Q, 3000);
      G.fly = true;
      G.pitch = -0.35f;
      run(12);
      pic(L"near_3km");
      G.placeOn(spot, Q, 300);
      G.fly = true;
      G.pitch = -0.3f;
      run(12);
      pic(L"near_300m");
      speed("300 m up");
      G.placeOn(spot, s, 1.7);
      G.pitch = -0.12f;
      run(160);
      pic(L"near_to_sun");
      G.yaw += 3.14159f;
      run(20);
      pic(L"near_from_sun");
      G.yaw += 1.57f;
      G.pitch = -0.5f;
      run(20);
      pic(L"near_dust");
      speed("on the moon");
      const auto M = ctx.read(G.beach.M[G.beach.s]);
      const int32_t* w = G.beach.pg.win;
      int bad = 0;
      double worst = 0;
      for (int z = 4; z < 768; z += 8)
        for (int x = 4; x < 768; x += 8) {
          const int cx = w[0] + x, cz = w[1] + z;
          const double y = planet::height(G.W.chart.dir((cx + 0.5) * planet::DX, (cz + 0.5) * planet::DX)),
                       d = std::fabs(M[size_t((((cz % 768) + 768) % 768) * 768 + ((cx % 768) + 768) % 768) * 4 + 3] + G.W.datum -
                                     y);
          bad += d > 0.02;
          worst = std::max(worst, d);
        }
      note("  ground on the card against the processor: at most %.4f m apart, %d places off\n", worst, bad);
      say("card and processor agree about the moon", bad == 0);
      const double* g = planet::GREATS[1];
      const D3 n{ g[0], g[1], g[2] }, rim = planet::unit(n + planet::cross(n, planet::unit(D3{ 0.3, 1, 0.2 })) * (g[3] * 0.97));
      G.placeOn(rim, n, 1.7);
      run(120);
      note("  on the rim of a great crater\n");
      {
        const auto M2 = ctx.read(G.beach.M[G.beach.s]);
        int off = 0;
        for (int z = 4; z < 768; z += 8)
          for (int x = 4; x < 768; x += 8) {
            const int cx = G.beach.pg.win[0] + x, cz = G.beach.pg.win[1] + z;
            off += std::fabs(M2[size_t((((cz % 768) + 768) % 768) * 768 + ((cx % 768) + 768) % 768) * 4 + 3] + G.W.datum -
                             planet::height(G.W.chart.dir((cx + 0.5) * planet::DX, (cz + 0.5) * planet::DX))) > 0.02;
          }
        note("  %d places off there\n", off);
        say("and about the wall of a great crater", off == 0);
      }
      pic(L"near_rim");
    }
    if (want(L"earth")) {
      G.placeOn(spot, Q, 1.7);
      run(60);
      lookTo(G.other());
      G.pitch -= 0.1f;
      run(4);
      pic(L"earth");
      bang(L"earth");
    }
  }
  set_ = keep;
  G.give();
  return log;
}
