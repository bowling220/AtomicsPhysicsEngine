// Records the trailer: every picture is drawn and simulated in steps of 1/60 s however long it takes, and piped to ffmpeg, with
// the engine's own sound beside it.
// --beach-shot trailer [numbers]: writes trailer\NN.mp4 and NN.pcm. Included by beachmap.cpp. Not used by the game.
struct Film {
  Game& G;
  void (*pump)();
  std::wstring dir;
  FILE* v = nullptr;
  FILE* a = nullptr;
  vk::Buffer frame;
  bool on = false;
  int W = 2560, H = 1440;
  std::function<void(float)> cam;
  float t = 0, step = 1 / 60.f;

  Film(Game& g, void (*p)()) : G(g), pump(p) {
    dir = docs + L"\\..\\trailer";
    CreateDirectoryW(dir.c_str(), nullptr);
    SetWindowPos(hwnd, nullptr, 0, 0, W, H, SWP_NOZORDER | SWP_NOACTIVATE);
    ctx.resized = true;
    G.cine = true;
    G.hint = 0;
    G.fly = true;
    tick(4);
    W = ctx.size.width;
    H = ctx.size.height;
    frame = ctx.readback((VkDeviceSize)W * H * 4);
  }

  ~Film() {
    stop();
    vkDeviceWaitIdle(ctx.dev);
    ctx.destroy(frame);
    G.cine = false;
    G.speedOfTime = 1;
    fit();
    ctx.resized = true;
    tick(2);
  }

  void tick(int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(step);
      if (cam) cam(t);
      G.film = on ? &frame : nullptr;
      G.frame(step);
      G.film = nullptr;
      float s[1470];
      G.sound.fill(s, 735);
      if (on) {
        vkDeviceWaitIdle(ctx.dev);
        fwrite(frame.map, 1, (size_t)W * H * 4, v);
        int16_t q[1470];
        for (int k = 0; k < 1470; k++) q[k] = (int16_t)(std::clamp(s[k], -1.f, 1.f) * 32000);
        fwrite(q, 2, 1470, a);
        t += step;
      }
    }
  }

  void start(int n) {
    stop();
    wchar_t b[900];
    swprintf(b, 900,
             L"ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt rgba -s %dx%d -r 60 -i - -c:v h264_nvenc -preset p6 "
             L"-rc vbr -cq 15 -b:v 0 -maxrate 120M -bufsize 240M -pix_fmt yuv420p \"%s\\%02d.mp4\"",
             W, H, dir.c_str(), n);
    v = _wpopen(b, L"wb");
    swprintf(b, 900, L"%s\\%02d.pcm", dir.c_str(), n);
    a = _wfopen(b, L"wb");
    t = 0;
    on = v && a;
  }

  void stop() {
    on = false;
    if (v) _pclose(v);
    if (a) fclose(a);
    v = a = nullptr;
  }

  void roll(float seconds) { tick((int)std::lround(seconds * 60)); }
};

static float ease(float a, float b, float x) {
  x = std::clamp((x - a) / (b - a), 0.f, 1.f);
  return x * x * x * (x * (x * 6 - 15) + 10);
}

static Vec3 mixv(Vec3 a, Vec3 b, float k) { return { a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k, a.z + (b.z - a.z) * k }; }

// a smooth path through points (Catmull-Rom), u from 0 to 1
static Vec3 along(const std::vector<Vec3>& p, float u) {
  const int n = (int)p.size() - 1;
  const float s = std::clamp(u, 0.f, 1.f) * n;
  const int i = std::min((int)s, n - 1);
  const float f = s - i;
  auto P = [&](int k) { return p[std::clamp(k, 0, n)]; };
  const Vec3 a = P(i - 1), b = P(i), c = P(i + 1), d = P(i + 2);
  auto h = [&](float A, float B, float C, float D) {
    return 0.5f * (2 * B + (C - A) * f + (2 * A - 5 * B + 4 * C - D) * f * f + (3 * B - A - 3 * C + D) * f * f * f);
  };
  return { h(a.x, b.x, c.x, d.x), h(a.y, b.y, c.y, d.y), h(a.z, b.z, c.z, d.z) };
}

std::string filmTrailer(void (*pump)(), const wchar_t* only) {
  std::string log;
  char b[300];
  Game& G = *game;
  Film F(G, pump);
  auto want = [&](int n) {
    wchar_t s[8];
    swprintf(s, 8, L" %d ", n);
    return !only || !*only || wcsstr(only, s);
  };
  auto done = [&](int n) {
    F.stop();
    F.cam = nullptr;
    G.speedOfTime = 1;
    in = {};
    F.tick(3);
    G.clickHold = false;
    snprintf(b, sizeof b, "shot %d: %.2f s\n", n, F.t);
    log += b;
  };
  auto fling = [&](int type, Vec3 p, Vec3 v, float size = 0) {
    G.put(type, p);
    G.spawnV[0] = v.x;
    G.spawnV[1] = v.y;
    G.spawnV[2] = v.z;
    if (size > 0) G.spawnV[3] = size;
  };
  auto sway = [&](float t, float k) {
    G.yaw += k * (0.010f * std::sin(t * 1.3f) + 0.005f * std::sin(t * 2.9f + 1));
    G.pitch += k * (0.007f * std::sin(t * 1.7f + 2) + 0.004f * std::sin(t * 3.3f));
  };

  // behind something in flight, gently; it keeps looking where it came down
  struct Chase {
    int id = -1;
    Vec3 e, l, at;
    bool gone = false;
    float back, up, side;
  };

  auto chase = [&](Chase& c, float t) {
    (void)t;
    const auto B = ctx.read(G.beach.B[G.beach.b]);
    const float* q = &B[size_t(c.id) * 20];
    if (!c.gone && (int)q[3] != 0) {
      const float jump = std::fabs(q[0] - c.at.x) + std::fabs(q[2] - c.at.z);
      if (jump < 3) c.at = { q[0], q[1], q[2] };
      else c.gone = true;
    } else c.gone = true;
    const Vec3 w{ c.at.x + c.back, c.at.y + c.up, c.at.z + c.side };
    c.e = mixv(c.e, w, c.gone ? 0.006f : 0.045f);
    c.l = mixv(c.l, c.at, 0.10f);
    c.e.y = std::max(c.e.y, G.beach.stateAt(1)[0] + 0.45f);
    G.lookAt(c.e, c.l);
  };

  {
    using planet::D3;
    const D3 start = G.home[1], sea = G.home[0], side = planet::cross(start, sea);
    const double R = planet::R;
    auto off = [&](D3 n, D3 dir, double m) { return planet::unit(n + dir * (m / R)); };
    auto put = [&](D3 n, double h, D3 look, float pitch, D3 speed = {}) {
      double x, z;
      G.W.chart.at(n, x, z);
      D3 cx, cz;
      G.W.chart.axes(n, cx, cz);
      G.eye = { (float)x, float(h - G.W.datum), (float)z };
      G.yaw = (float)std::atan2(planet::dot(look, cx), planet::dot(look, cz));
      G.pitch = pitch;
      G.vel = { (float)planet::dot(speed, cx), 0, (float)planet::dot(speed, cz) };
    };
    auto dip = [&](double h) { return std::acos(R / (R + std::max(h, 0.0))); };
    if (want(1)) {  // from space down to the sand
      G.sunAngle = 0.50f;
      D3 last = start;
      F.cam = [&](float t) {
        const double u = std::clamp(t / 14.0, 0.0, 1.0), k = 1 - std::pow(1 - u, 1.22),
                     h = 1.8 * std::exp(std::log(400000 / 1.8) * (1 - k));
        const D3 look = planet::unit(side * 0.95 + sea * (0.34 + 0.25 * (1 - u))),
                 n = off(off(start, sea, 1.2), look, -std::min(h * 1.1, 70000.0) + 0.35 * std::max(0.0, t - 12.0));
        const double p = -std::min(1.53, dip(h) * 1.15 + 0.07 + 0.16 * std::exp(-std::pow(std::log(h / 60.0) / 2.2, 2)));
        const D3 v = (n - last) * (R * 60);
        last = n;
        put(n, std::max(h, planet::height(n) + 1.8), look, (float)p, v);
      };
      F.cam(0);
      F.tick(30);
      F.start(1);
      F.roll(15);
      done(1);
    }
    if (want(11)) {  // up a river, close over the water
      double best = -1;
      std::vector<D3> line;
      for (int i = 0; i < 40000; i++) {
        D3 q = off(off(start, sea, -400 - (i % 200) * 14), side, (i / 200 - 100) * 16);
        D3 g;
        double v = planet::noise(21, q, &g);
        const double l0 = std::sqrt(planet::dot(g, g));
        if (std::fabs(v) * R / l0 > 8 || l0 < 0.6 * planet::FREQ[21] || planet::height(q, true) > 0.5) continue;
        for (int way = 0; way < 2; way++) {
          D3 p = q, dir{};
          std::vector<D3> path;
          double worst = 1e9;
          for (int k = 0; k < 70; k++) {
            v = planet::noise(21, p, &g);
            const double l = std::sqrt(planet::dot(g, g));
            p = planet::unit(p - g * (v / std::max(l * l, 1e-9) * 0.8));
            D3 d = planet::unit(planet::cross(p, g));
            if (k == 0) dir = way ? d * -1.0 : d;
            if (planet::dot(d, dir) < 0) d = d * -1.0;
            if (planet::dot(d, dir) < 0.9) {
              worst = -1;
              break;
            }
            dir = d;
            path.push_back(p);
            const D3 s = planet::unit(g);
            if (k % 3 == 0)
              worst = std::min({ worst, planet::height(off(p, s, 26), true), planet::height(off(p, s, -26), true),
                                 0.2 - planet::height(p, true) > 0 ? 9.0 : -1.0 });
            if (worst < 0.8) break;
            p = off(p, d, 3.0);
          }
          if (path.size() == 70) {
            double green = 0;
            for (int k = 0; k < 70; k += 5) {
              const D3 s = planet::unit(planet::cross(path[k], path[std::min(k + 1, 69)] - path[std::max(k - 1, 0)]));
              for (int j = -6; j <= 6; j++)
                if (j) {
                  const D3 w = off(path[k], s, j * 11.0);
                  green += planet::Wood::density(w, planet::height(w));
                }
            }
            const double score = std::min(worst, 3.0) + green;
            if (score > best) {
              best = score;
              line = path;
            }
          }
        }
      }
      if (line.empty()) {
        log += "shot 11: no river found FAILED\n";
        return log;
      }
      const D3 dir = line[1] - line[0];
      (void)dir;
      auto at = [&](double s) {
        s = std::clamp(s, 0.0, line.size() - 2.0);
        D3 sum{};
        for (int k = -4; k <= 4; k++) {
          const double c = std::clamp(s + k, 0.0, line.size() - 2.0);
          const int i = (int)c;
          sum = sum + (line[i] * (1 - (c - i)) + line[i + 1] * (c - i)) * (5.0 - std::abs(k));
        }
        return planet::unit(sum);
      };
      G.sunAngle = 0.42f;
      F.cam = [&](float t) {
        const double s = 2 + t * 5.2;
        const D3 n = at(s), a = at(s + 7);
        const float h = 1.9f + 12.0f * ease(6.0f, 10.5f, t);
        put(n, h, a - n * planet::dot(a, n), -0.09f - 0.30f * ease(6.0f, 10.5f, t));
      };
      F.cam(0);
      F.tick(240);
      F.start(11);
      F.roll(10);
      done(11);
      snprintf(b, sizeof b, "  river: %.3f, land beside %.1f m\n", best, best);
      log += b;
    }
    if (want(12)) {  // over the coast
      G.sunAngle = 0.60f;
      F.cam = [&](float t) {
        const double s = t / 5;
        const D3 n = off(off(start, side, -500 + 900 * s), sea, -160 + 130 * s);
        const double h = 190 - 150 * ease(0, 5, t);
        const D3 look = side * 1.0 + sea * (0.55 - 0.45 * s);
        put(n, h, look, float(-0.42 + 0.20 * s), side * 180.0);
      };
      F.cam(0);
      F.tick(200);
      F.start(12);
      F.roll(5);
      done(12);
    }
    if (want(13)) {  // a day goes by
      F.cam = [&](float t) {
        G.sunAngle = 0.75f + 2.56f * std::pow(std::clamp(t / 10, 0.f, 1.f), 0.85f);
        const D3 n = off(off(start, sea, 0.5), side, 0.6 * t);
        put(n, 1.75, side * 0.75 + sea * -0.2 + sea * 0.9, 0.06f + 0.10f * ease(6, 10, t));
      };
      F.cam(0);
      F.tick(500);
      F.start(13);
      F.roll(10);
      done(13);
      G.sunAngle = 0.75f;
    }
    if (want(15)) {  // and back up
      G.sunAngle = 0.30f;
      D3 last = start;
      F.cam = [&](float t) {
        const double k = std::pow(std::clamp(t / 12.5, 0.0, 1.0), 1.35), h = 1.7 * std::exp(std::log(360000 / 1.7) * k);
        const D3 look = planet::unit(side * -0.85 + sea * 0.60), n = off(off(start, sea, 0.5), look, -std::min(h * 1.0, 60000.0)),
                 v = (n - last) * (R * 60);
        last = n;
        put(n, std::max(h, planet::height(n) + 1.7), look,
            (float)-std::min(1.50, dip(h) * 1.10 + 0.04 + 0.16 * std::exp(-std::pow(std::log(h / 100.0) / 2.2, 2))), v);
      };
      F.cam(0);
      F.tick(300);
      F.start(15);
      F.roll(12.5f);
      done(15);
      G.sunAngle = 0.75f;
    }
  }
  return log;
}
