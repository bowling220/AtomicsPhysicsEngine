// --beach-shot tour [draft [wide]] [numbers]: films a round of the whole game with the recorder, everything at its highest, scene
// by scene, into recordings\tour\NN.mp4. draft: small, quick pictures, to see whether the scenes are right, wide: on as much
// ground as the film has. tools/tour_join.py puts the scenes together. Included by beachmap.cpp.
// tour still [numbers]: no film but three pictures out of every scene, docs\still_NN_K.png: the start menu shows the best of them
// (native\menu, made with tools/menu_shots.py).
struct Tour {
  using D3 = planet::D3;
  using S = Settings;
  using Act = std::function<void(float)>;
  Game& G;
  void (*pump)();
  bool draft = false, still = false;
  float rate = 60, dt = 1 / 60.f, t = 0, length = 0, fadeIn = 0.45f, fadeOut = 0.45f;
  std::string log;
  std::wstring dir;
  Settings keep;
  Act act, cam;
  D3 start, sea, side;

  // ---- the camera man
  void tick() {  // one picture: first what the hands do, then where the camera is
    pump();
    if (act && filmer.on) act(t);
    G.control(dt);
    if (cam) cam(t);
    if (filmer.on) {
      filmer.fade = std::clamp(std::min(fadeIn > 0 ? t / fadeIn : 1, fadeOut > 0 ? (length - t) / fadeOut : 1), 0.f, 1.f);
      filmNext = 0;
      filmFrame();
      t += dt;
    } else G.frame(dt);
  }

  void wait(double seconds) {
    for (int i = 0, n = (int)std::ceil(seconds * rate); i < n; i++) tick();
  }

  // true once, when the film gets there
  bool at(float when) const { return t >= when && t - dt < when; }

  static bool during(float t, float a, float b) { return t >= a && t < b; }

  static float any(float a, float b) { return Game::any(a, b); }

  bool wants(int n) const {  // the numbers on the command line, or all
    const std::wstring line = std::wstring(wcsstr(GetCommandLineW(), L" tour") + 5) + L" ";
    const bool some = line.find_first_of(L"0123456789") != std::wstring::npos;
    return !some || line.find(L" " + std::to_wstring(n) + L" ") != std::wstring::npos;
  }

  // settle: seconds of the world before the film starts, so that water runs, trees stand and things have come to rest
  void scene(int n, const char* what, float seconds, float settle, Act camera, Act hands = {}) {
    cam = camera;
    act = {};
    t = 0;
    length = seconds;
    wait(settle);
    if (still) {
      for (int k = 0; k < 3; k++) {
        t = seconds * (0.15f + 0.35f * k);
        // the ground comes with the camera, and the picture settles
        wait(1);
        G.shot = docs + L"\\still_" + std::to_wstring(n) + L"_" + std::to_wstring(k) + L".png";
        tick();
      }
      log += std::to_string(n) + " " + what + " ok\n";
      cam = {};
      weather(1);
      return;
    }
    const double t0 = now();
    wchar_t name[40];
    swprintf(name, 40, L"\\%02d", n);
    if (!filmer.start(ctx, dir, ctx.forced.width, ctx.forced.height, (int)rate)) {
      log += "  " + filmer.said() + " FAILED\n";
      return;
    }
    act = hands;
    filmClock = 0;
    const int all = (int)std::lround(seconds * rate);
    for (int i = 0; i < all; i++) tick();
    const std::wstring made = filmer.folder + L"\\" + filmer.name + L".mp4", to = dir + name + L".mp4";
    filmer.finish();
    filmer.close();
    filmClock = -1;
    const bool good = MoveFileExW(made.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING);
    char b[200];
    snprintf(b, sizeof b, "%02d %-42s %5.1f s, %4.0f ms a picture  %s\n", n, what, seconds, (now() - t0) * 1000 / all,
             good ? "ok" : "FAILED");
    log += b;
    if (FILE* f = _wfopen((dir + L"\\log.txt").c_str(), L"a")) {
      fputs(b, f);
      fclose(f);
    }
    act = cam = {};
    in = {};
    G.speedOfTime = 1;
    G.slowTo = 1;
    G.clickHold = G.using_ = G.cutOnce = false;
    G.stuff = 0;
    G.brush = 0.35f;
    G.fx.clear();
    G.jobs.clear();
    G.fuses.clear();
    G.bigWave = -100;
    G.jolt = 0;
    set_.v[S::FOV] = 60;
    weather(1);
  }

  // ---- places
  static D3 off(D3 n, D3 way, double m) { return planet::unit(n + way * (m / planet::R)); }

  static D3 level(D3 v, D3 n) { return planet::unit(v - n * planet::dot(v, n)); }

  static D3 turned(D3 f, D3 n, double a) { return f * std::cos(a) + planet::cross(n, f) * std::sin(a); }

  static double H(D3 p) { return planet::height(p, true); }

  static double apart(D3 p, D3 q) {
    const D3 d = p - q;
    return std::sqrt(planet::dot(d, d)) * planet::R;
  }

  static double steep(D3 n, double w = 2) {
    D3 x, z;
    planet::Chart::of(n).axes(n, x, z);
    return std::hypot(H(off(n, x, w)) - H(off(n, x, -w)), H(off(n, z, w)) - H(off(n, z, -w))) / (2 * w);
  }

  static bool mild(D3 p) {
    const auto c = planet::clime(p);
    return c.desert + c.jungle + c.blossom + c.cold < 0.03;
  }

  // the nearest place to the first beach that fits, in rings so many metres apart
  template <class F>
  D3 find(F fits, double step_, int most) const {
    for (int r = 1; r <= most; r++)
      for (int i = 0, n = 8 * r; i < n; i++) {
        const double a = 2 * planet::PI * i / n;
        const D3 p =
            planet::unit(start + sea * (std::cos(a) * r * step_ / planet::R) + side * (std::sin(a) * r * step_ / planet::R));
        if (fits(p)) return p;
      }
    return start;
  }

  D3 sunDir(float a) const {
    const double k = 0.45;
    return planet::unit(G.home[0] * (-std::cos(a) * std::cos(k)) + G.home[1] * std::sin(a) +
                        G.home[2] * (std::cos(a) * std::sin(k)));
  }

  // the time of day at which the sun stands so high over n (degrees), going up or, late, going down
  void sun(D3 n, double degrees, bool late) {
    double best = 9;
    const double want = std::sin(degrees * planet::PI / 180);
    float got = G.sunAngle;
    for (int i = 0; i < 720; i++) {
      const float a = i * 6.2831853f / 720;
      const double h = planet::dot(sunDir(a), n), up = planet::dot(sunDir(a + 0.02f), n) - h;
      if (late == (up > 0)) continue;
      if (std::fabs(h - want) < best) {
        best = std::fabs(h - want);
        got = a;
      }
    }
    G.sunAngle = got;
  }

  void weather(int kind) {
    set_.v[S::WEATHER] = (float)kind;
    G.kind = kind;
    G.sky = Game::SKIES[kind];
    G.damp = kind > 2 ? 1.f : 0.f;
  }

  // ---- the camera on the globe: over n, so many metres above the sea, looking along a direction
  void stand(D3 n, double h, D3 look, double pitch, D3 speed = {}) {
    double x, z;
    G.W.chart.at(n, x, z);
    D3 cx, cz;
    G.W.chart.axes(n, cx, cz);
    G.eye = { (float)x, float(h - G.W.datum), (float)z };
    G.yaw = (float)std::atan2(planet::dot(look, cx), planet::dot(look, cz));
    G.pitch = (float)pitch;
    G.roll = 0;
    G.vel = { (float)planet::dot(speed, cx), 0, (float)planet::dot(speed, cz) };
  }

  void watch(D3 n, double h, D3 to, double hTo, D3 speed = {}) {
    const D3 d = to * (planet::R + hTo) - n * (planet::R + h);
    const double up = planet::dot(d, n);
    const D3 l = d - n * up;
    stand(n, h, l, std::atan2(up, std::sqrt(planet::dot(l, l))), speed);
  }

  void go(D3 n, D3 look, double above) {
    G.placeOn(n, look, above);
    G.fly = true;
  }

  static double smooth(double a, double b, double x) {
    x = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return x * x * x * (x * (x * 6 - 15) + 10);
  }

  // a straight way over the land that keeps its height above it without bobbing
  struct Way {
    D3 from, to;
    std::vector<double> h;
  };

  static Way way(D3 from, D3 along, double len, double above, double soft = 8) {
    Way w;
    w.from = from;
    w.to = along;
    const int n = (int)len + 41, r = (int)soft;
    std::vector<double> g(n), m(n);
    w.h.resize(n);
    for (int i = 0; i < n; i++) g[i] = std::max(planet::height(off(from, along, i - 20.0)), 0.0);
    for (int i = 0; i < n; i++) {
      m[i] = -1e9;
      for (int k = -r / 2; k <= r / 2; k++) m[i] = std::max(m[i], g[std::clamp(i + k, 0, n - 1)]);
    }
    for (int i = 0; i < n; i++) {
      double s = 0, a = 0;
      for (int k = -2 * r; k <= 2 * r; k++) {
        const double q = std::exp(-0.5 * k * k / double(r * r));
        s += q * m[std::clamp(i + k, 0, n - 1)];
        a += q;
      }
      w.h[i] = s / a + above;
    }
    return w;
  }

  static double over(const Way& w, double s) {
    const double x = std::clamp(s + 20, 0.0, w.h.size() - 1.001);
    const int i = (int)x;
    return w.h[i] * (1 - (x - i)) + w.h[i + 1] * (x - i);
  }

  // the direction in which nothing stands in the way. room: metres to a trunk at least. low: prefer a valley. face: prefer this
  // side
  D3 clear(D3 from, double len, double room, double low = 0, D3 face = {}, double liking = 0) {
    go(from, sea, 2);
    cam = {};
    act = {};
    wait(1.2);
    D3 x, z;
    planet::Chart::of(from).axes(from, x, z);

    struct Trunk {
      double a, b, r;
    };

    std::vector<Trunk> trees;
    for (const auto& q : G.W.wood.t)
      if (q.kind >= 24 && q.kind != 37 && q.kind != 39) {
        const D3 d = (q.n - from) * planet::R;
        const double a = planet::dot(d, x), b = planet::dot(d, z);
        if (std::hypot(a, b) < len + 6) trees.push_back({ a, b, q.kind == 31 ? 1.2 : 0.5 });
      }
    const double h0 = H(from), pace = std::max(2.0, len / 60);
    double best = 1e18;
    D3 got = x;
    for (int i = 0; i < 120; i++) {
      const double an = i * planet::PI / 60, c = std::cos(an), s = std::sin(an);
      double cost = 0, last = h0;
      const D3 f = x * c + z * s;
      for (const Trunk& q : trees) {
        const double u = std::clamp(q.a * c + q.b * s, 0.0, len), d = std::hypot(q.a - u * c, q.b - u * s) - q.r;
        if (d < room) cost += 10 * (room - d) / room + (d < 0.4 * room ? 30 : 0);
      }
      for (double u = pace; u <= len; u += pace) {
        const double h = H(off(from, f, u));
        cost += (h < 0.4 && h0 > 0.4 ? 6 : 0) + 8 * std::max(0.0, std::fabs(h - last) / pace - 0.35) +
                low * std::max(0.0, h - h0);
        last = h;
      }
      if (liking != 0) cost -= liking * planet::dot(f, level(face, from));
      if (cost < best) {
        best = cost;
        got = f;
      }
    }
    return got;
  }

  // a walk or a flight along such a way, the head turning a little. rise: metres climbed on top by the end
  Act along(Way w, double speed, double pitch, double turn0 = 0, double turn1 = 0, double rise = 0) {
    return [=, this](float t) {
      const double s = speed * t, u = t / length, bob = speed < 3 ? 0.012 * std::sin(t * 5.2) : 0;
      const D3 n = off(w.from, w.to, s);
      stand(n, over(w, s) + bob + rise * smooth(0.1, 1, u),
            turned(level(w.to, n), n, turn0 + (turn1 - turn0) * smooth(0, 1, u) + 0.012 * std::sin(t * 0.7)),
            pitch + 0.008 * std::sin(t * 0.9 + 1), w.to * speed);
    };
  }

  // a dry, level place on the beach, and metres from it: f ahead, towards the sea, r to the right, y up
  Vec3 o;
  float ux = 0, uz = 1;

  Vec3 near_(float f, float r, float y) const { return { o.x + ux * f - uz * r, o.y + y, o.z + uz * f + ux * r }; }

  void here() {
    cam = {};
    wait(1.5);
    ux = std::sin(G.yaw);
    uz = std::cos(G.yaw);
    o = { G.eye.x, G.beach.stateAt(1)[0], G.eye.z };
  }

  // where: metres along the beach. Low, so that nothing grows there, level, and no tree near
  void beachPlace(double where) {
    const D3 mid = off(start, side, where);
    go(mid, sea, 3);
    cam = {};
    act = {};
    wait(1.2);
    std::vector<D3> trees;
    for (const auto& q : G.W.wood.t)
      if (q.kind >= 24 && q.kind != 37 && q.kind != 39 && apart(q.n, mid) < 120) trees.push_back(q.n);
    double best = 1e9;
    D3 dry = mid;
    for (int i = 0; i < 4000; i++) {
      const D3 q = off(off(mid, sea, 10.0 - (i % 50) * 1.2), side, (i / 50 - 40) * 1.2);
      double lo = 1e9, hi = -1e9;
      for (int k = 0; k < 25; k++) {
        const double h = planet::height(off(off(q, sea, k % 5 * 2.0 - 2), side, (k / 5 - 2) * 2.0));
        lo = std::min(lo, h);
        hi = std::max(hi, h);
      }
      double cost = hi - lo + (lo < 0.9 ? 10 : 0) + 4 * std::max(0.0, hi - 2.1);
      if (cost > best) continue;
      for (const D3& k : trees) cost += 0.4 * std::max(0.0, 9 - apart(k, q));
      if (cost < best) {
        best = cost;
        dry = q;
      }
    }
    go(dry, sea, 1.6);
    G.pitch = -0.2f;
    here();
  }

  static Vec3 mix(Vec3 a, Vec3 b, double k) { return mixv(a, b, (float)k); }

  void look(Vec3 e, Vec3 l) {
    e.y = std::max(e.y, G.beach.stateAt(1)[0] + 0.35f);
    G.lookAt(e, l);
    G.vel = {};
  }

  // for one picture: the next one lets go
  void use(int P) {
    G.power = P;
    G.using_ = false;
    in.use = true;
  }

  void drop(int type, float size, Vec3 p, float up, bool upright) {
    G.jobs.push_back({ G.beach.simTime, type, size, { p.x, G.groundAt(p.x, p.z) + up, p.z }, {}, upright });
  }

  void mend() {
    G.lost[0] = G.lost[1] = {};
    G.skyFlash = 0;
    G.rumble = 0;
    G.arrives = -1;
  }

  std::string run();
  void beaches();
  void lands();
  void wild();
  void space();
  void meadows();

  // action.inc
  D3 flowers;
  D3 meadow();
  Act glide(Way w, double speed, double pitch0, double pitch1, double turn0, double turn1, double rise = 0);
  void lens(float open, float sharp);
  void cut(float in_, float out);
  void puff(Vec3 p, float strength);
  void action();
};

std::string Tour::run() {
  draft = wcsstr(GetCommandLineW(), L" draft") != nullptr;
  still = wcsstr(GetCommandLineW(), L" still") != nullptr;
  start = G.home[1];
  sea = level(G.home[0], start);
  side = planet::cross(start, sea);
  dir = docs + L"\\..\\recordings";
  CreateDirectoryW(dir.c_str(), nullptr);
  const bool fast = wcsstr(GetCommandLineW(), L" action") != nullptr;
  dir += fast ? L"\\action" : L"\\tour";
  if (draft) dir += L"_draft";
  CreateDirectoryW(dir.c_str(), nullptr);
  keep = set_;
  const int mode = picture.mode;
  set_.file.clear();
  if (draft) set_.preset(2);
  else set_.beyond();
  if (still) set_.v[S::SCALE] = 1.5f;
  rate = draft || still ? 30.f : 60.f;
  dt = 1 / rate;
  set_.v[S::STEPS] = draft ? 5.f : 8.f;
  set_.v[S::SHAKE] = 0.55f;
  set_.v[S::AUTO] = set_.v[S::VSYNC] = set_.v[S::CAP] = 0;
  G.give();
  picture.mode = Picture::N;
  G.cine = true;
  G.hint = -1;
  G.fly = true;
  weather(1);
  ctx.forced = draft ? VkExtent2D{ 640, 360 } : still ? VkExtent2D{ 1920, 1080 } : VkExtent2D{ 3840, 2160 };
  ctx.resized = true;

  srand(7);
  wait(0.5);
  if (fast) action();
  else {
    beaches();
    lands();
    wild();
    space();
    if (still) meadows();
  }
  cam = act = {};
  set_ = keep;
  G.give();
  picture.mode = mode;
  G.cine = false;
  ctx.forced = {};
  ctx.resized = true;
  in = {};
  return log;
}

// the open places with the most flowers: only the card knows where they grow, so it is asked at each
void Tour::meadows() {
  std::vector<std::pair<uint32_t, D3>> found;
  if (!wants(30) && !wants(31) && !wants(32)) return;
  for (int turn = 1; turn < 4000 && found.size() < 16; turn++) {
    const double a = 2.4 * turn, r = 260 * std::sqrt((double)turn);
    const D3 p = off(off(start, sea, std::cos(a) * r), side, std::sin(a) * r);
    const double y = H(p);
    const bool apart_ = std::all_of(found.begin(), found.end(), [&](auto& q) { return apart(q.second, p) > 500; });
    if (y < 8 || y > 90 || !mild(p) || steep(p) > 0.25 || planet::farm(p, y) > 0.1 || !apart_) continue;
    sun(p, 30, true);
    go(p, level(sunDir(G.sunAngle), p), 1.5);
    wait(1);
    const auto draws = ctx.read(G.beach.TDR);
    const uint32_t* d = (const uint32_t*)draws.data();
    found.push_back({ d[5 * 66 + 1] + d[5 * 67 + 1], p });
  }
  log += "  " + std::to_string(found.size()) + " meadows looked at\n";
  std::sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first > b.first; });
  for (int k = 0; k < 3 && k < (int)found.size(); k++) {
    if (!wants(30 + k)) continue;
    const D3 p = found[k].second;
    sun(p, k == 1 ? 18 : 32, true);
    const D3 f = clear(p, 30, 2.5, 0, sunDir(G.sunAngle), k == 1 ? 3 : -4);
    scene(30 + k, "a meadow", 12, 2, along(way(p, f, 30, k == 2 ? 0.7 : 1.2), 2, -0.05, -0.3, 0.3));
  }
}

void Tour::beaches() {
  if (wants(1)) {  // out of space, down to the sand
    const double R = planet::R;
    sun(start, 34, true);
    go(start, sea, 400000);
    auto last = std::make_shared<D3>(start);
    scene(1, "from space to the beach", 16, 0.5f, [=, this](float t) {
      const double u = std::clamp(t / 15.0, 0.0, 1.0), k = 1 - std::pow(1 - u, 1.22),
                   h = 1.8 * std::exp(std::log(400000 / 1.8) * (1 - k)), dip = std::acos(R / (R + h)),
                   p = -std::min(1.53, dip * 1.15 + 0.07 + 0.16 * std::exp(-std::pow(std::log(h / 60.0) / 2.2, 2)));
      const D3 to = planet::unit(side * 0.95 + sea * (0.34 + 0.25 * (1 - u))),
               n = off(off(start, sea, 1.2), to, -std::min(h * 1.1, 70000.0) + 0.35 * std::max(0.0, t - 13.0)),
               v = (n - *last) * (R * rate);
      *last = n;
      stand(n, std::max(h, planet::height(n) + 1.8), to, p, v);
    });
  }
  if (wants(2)) {  // low along the surf
    sun(start, 22, true);
    go(off(start, sea, 3), side, 1.5);
    scene(2, "along the surf", 13, 8, [=, this](float t) {
      const D3 n = off(off(start, side, 1.9 * t), sea, 3.5 + 1.2 * std::sin(t * 0.35));
      stand(n, std::max(planet::height(n), 0.0) + 0.85 + 0.5 * smooth(5, 12, t),
            planet::unit(side + sea * (0.55 - 0.25 * smooth(2, 12, t))), -0.07, side * 1.9);
    });
  }
  if (wants(3)) {  // a lump of sand: taken up, pressed flat, drawn out, thrown
    sun(start, 38, true);
    beachPlace(-150);
    const Vec3 l0 = near_(0.6f, 0, 0), l1 = near_(6, 1.0f, 1.3f), l2 = near_(9, -2.0f, 2.2f);
    scene(
        3, "a lump of sand, shaped and thrown", 14, 1,
        [=, this](float t) {
          look(mix(near_(-1.3f, 0, 1.55f), near_(-1.3f, 0.5f, 1.6f), smooth(2, 9, t)),
               mix(mix(l0, l1, smooth(1.4, 3.2, t)), l2, smooth(8.2, 9.6, t)));
        },
        [=, this](float t) {
          if (at(0.5f)) {
            G.brush = 0.85f;
            in.key[VK_SHIFT] = true;
            in.left = true;
          }
          if (at(0.62f)) in.key[VK_SHIFT] = false;
          if (during(t, 3.2f, 4.6f)) in.wheel = -7 * dt;
          if (during(t, 4.9f, 7.1f)) in.wheel = 7.5f * dt;
          if (during(t, 7.3f, 8.1f)) in.wheel = -5.5f * dt;
          if (at(10)) in.right = true;
          if (at(10.1f)) in.right = in.left = false;
        });
  }
  if (wants(4)) {
    // sand, dirt, gravel and moss poured into heaps, and a lump of the gravel thrown
    sun(start, 42, false);
    beachPlace(-95);
    scene(
        4, "sand, dirt, gravel and moss", 18, 1,
        [=, this](float t) {
          float r = -2.1f - 1.4f * (float)smooth(10.6, 11.6, t);
          for (int k = 1; k < 4; k++) r += 1.4f * (float)smooth(2.6 * k - 0.45, 2.6 * k + 0.15, t);
          const double back = 0.25 * std::sin(t * 0.25), up = smooth(12.6, 13.8, t);
          look(near_(-2.5f + (float)back, r * 0.55f, 1.6f - 0.1f * (float)up),
               mix(near_(0.5f, r, 0.25f * (float)smooth(10.6, 11.6, t)), near_(3.5f, -2.4f, 1.2f), up));
        },
        [=, this](float) {
          for (int k = 0; k < 4; k++)
            if (at(2.6f * k + 0.3f)) {
              G.stuff = k;
              G.brush = 0.42f;
              in.right = true;
            } else if (at(2.6f * k + 2.05f)) in.right = false;
          if (at(11.9f)) {
            G.brush = 0.7f;
            in.key[VK_SHIFT] = true;
            in.left = true;
          }
          if (at(12.0f)) in.key[VK_SHIFT] = false;
          if (at(15.2f)) in.right = true;
          if (at(15.3f)) in.right = in.left = false;
        });
  }
  if (wants(5)) {  // a ball of sea, drawn out and thrown back
    // the toys lie where one arrives
    sun(start, 26, true);
    go(off(off(start, sea, 5), side, -18), sea, 1.5);
    wait(1);
    const D3 p = off(start, sea, 3);
    scene(
        5, "a ball of water out of the sea", 12, 8,
        [=, this](float t) {
          const double up = smooth(1.2, 3.2, t);
          stand(off(p, side, 0.12 * t), std::max(planet::height(p), 0.0) + 1.5,
                planet::unit(sea + side * (0.15 + 0.35 * smooth(3, 8, t))), -0.52 + 0.44 * up + 0.20 * smooth(8.4, 9.2, t));
        },
        [=, this](float t) {
          if (at(0.4f)) {
            G.brush = 0.8f;
            in.key[VK_SHIFT] = true;
            in.left = true;
          }
          if (at(0.52f)) in.key[VK_SHIFT] = false;
          if (during(t, 3.4f, 5)) in.wheel = 7 * dt;
          if (during(t, 5.3f, 7.6f)) in.wheel = -8 * dt;
          if (during(t, 7.7f, 8.4f)) in.wheel = 7 * dt;
          if (at(9.4f)) in.right = true;
          if (at(9.5f)) in.right = in.left = false;
        });
  }
  if (wants(6)) {  // a great wave takes the crate towers
    // early: how long the wave is on its way before the towers are there
    sun(start, 30, true);
    go(off(off(start, sea, -11), side, 35), sea, 2.2);
    here();
    const float early = G.beach.cells > 768 ? 4.f : 0.f;
    for (int k = 0; k < 3; k++) {
      const Vec3 q = near_(6.2f + (k == 1 ? 1.3f : 0), (k - 1) * 2.4f, 0);
      const float g = G.groundAt(q.x, q.z);
      for (int y = 0; y < 5; y++)
        for (int c = 0; c < 4; c++) {
          const Vec3 p{ q.x + (c & 1 ? 0.265f : -0.265f), 0, q.z + (c & 2 ? 0.31f : -0.31f) };
          drop(3, 0.24f, p, g - G.groundAt(p.x, p.z) + 0.196f + y * 0.388f, true);
          G.jobs.back().at += early;
        }
    }
    G.bigWave = (float)G.beach.simTime;
    G.waveHigh = 3.4f;
    scene(6, "the great wave and the towers", 13, early + 0.6f, [=, this](float t) {
      look(mix(near_(-1.5f, -4.5f, 1.9f), near_(-3.5f, -1.0f, 2.6f), smooth(1, 12, t)), near_(9, 0, 1.0f));
    });
  }
  if (wants(7)) {  // a wall of crates, blown up, slowly
    sun(start, 35, true);
    beachPlace(185);
    {
      const Vec3 q = near_(6, 0, 0);
      const bool x = std::fabs(uz) > std::fabs(ux);
      float top = -1e9f;
      for (int k = -8; k <= 8; k++) top = std::max(top, G.groundAt(q.x + (x ? k * 0.3f : 0), q.z + (x ? 0 : k * 0.3f)));
      for (int y = 0; y < 7; y++)
        for (int k = 0; k < 9 - (y & 1); k++) {
          const float d = (k - 4 + 0.5f * (y & 1)) * (x ? 0.52f : 0.62f);
          G.jobs.push_back(
              { G.beach.simTime, 3, 0.24f, { q.x + (x ? d : 0), top + 0.196f + y * 0.388f, q.z + (x ? 0 : d) }, {}, true });
        }
    }
    scene(
        7, "a wall of crates blown up", 11, 0.6f,
        [=, this](float t) {
          look(mix(near_(-2.5f, 3.5f, 1.5f), near_(-1.0f, -3.0f, 1.2f), smooth(0, 11, t)), near_(6, 0, 1.2f));
        },
        [=, this](float t) {
          G.speedOfTime = 1 - 0.80f * float(smooth(1.05, 1.25, t) * (1 - smooth(6.0, 7.5, t)));
          if (at(1.2f)) G.boom(near_(6.8f, 0.3f, 0.35f), 1.9f);
        });
  }
  if (wants(8)) {  // rocks under the hammer
    sun(start, 30, true);
    beachPlace(85);
    std::array<int, 4> slots{};
    auto spot = std::make_shared<std::array<Vec3, 4>>();
    for (int k = 0; k < 4; k++) {
      const Vec3 q = near_(1.2f, -3.0f + 2.0f * k, 0);
      G.put(1, { q.x, G.groundAt(q.x, q.z) + 0.45f, q.z });
      G.spawnV[3] = 0.40f + 0.03f * k;
      slots[k] = G.slot;
      wait(0.2);
    }
    scene(
        8, "rocks broken with the hammer", 17, 3,
        [=, this](float t) {
          if (t <= 0)
            for (int k = 0; k < 4; k++) {
              const float* r = G.beach.stateAt(32 + slots[k]);
              (*spot)[k] = { r[0], r[1], r[2] };
            }
          double k = 0;
          for (int i = 1; i < 4; i++) k += smooth(4.0 * i - 0.7, 4.0 * i + 0.4, t);
          const int i = std::min((int)k, 2);
          const float r = -3.0f + 2.0f * (float)k, away = (float)smooth(13.5, 16.5, t);
          look(near_(-0.95f - 0.8f * away, r + 0.35f, 1.25f + 0.2f * away), mix((*spot)[i], (*spot)[i + 1], k - i));
        },
        [=, this](float t) {
          in.use = false;
          double slow = 0;
          for (int k = 0; k < 4; k++) {
            if (at(4.0f * k + 1.1f)) use(Game::HAMMER);
            slow += smooth(4.0 * k + 1.12, 4.0 * k + 1.2, t) * (1 - smooth(4.0 * k + 2.1, 4.0 * k + 2.6, t));
          }
          G.speedOfTime = float(1 - 0.72 * slow);
        });
  }
}

void Tour::lands() {
  auto C = [](D3 p) { return planet::clime(p); };
  auto woods = [](D3 p, double y) { return planet::Wood::density(p, y); };
  if (wants(9)) {  // the jungle
    const D3 p = find(
        [&](D3 q) {
          const double y = H(q);
          return y > 5 && y < 40 && C(q).jungle > 0.97 && steep(q) < 0.15 && woods(q, y) > 0.28;
        },
        90, 400);
    sun(p, 48, true);
    const D3 f = clear(p, 26, 1.8, 0, sunDir(G.sunAngle), -5);
    scene(9, "through the jungle", 13, 2, along(way(p, f, 30, 1.75), 1.8, 0.05, -0.15, 0.2));
  }
  if (wants(10)) {  // the cherry hills in the evening
    const D3 p = find(
        [&](D3 q) {
          const double y = H(q);
          return y > 6 && y < 40 && C(q).blossom > 0.97 && steep(q) < 0.12 && woods(q, y) > 0.10;
        },
        90, 400);
    sun(p, 19, true);
    const D3 f = clear(p, 34, 2.4, 0, sunDir(G.sunAngle), 3);
    scene(10, "the cherry hills", 13, 2, along(way(p, f, 36, 1.9), 2.4, 0.06, 0.25, -0.15, 1.2));
  }
  if (wants(11)) {  // through a canyon
    const D3 p = find(
        [&](D3 q) {
          const double y = H(q);
          if (y > 16 || y < 6 || C(q).desert < 0.95) return false;
          D3 x, z;
          planet::Chart::of(q).axes(q, x, z);
          int walls = 0;
          for (int i = 0; i < 4; i++) {
            const D3 d = x * std::cos(i * planet::PI / 4) + z * std::sin(i * planet::PI / 4);
            walls += H(off(q, d, 75)) > y + 28 && H(off(q, d, -75)) > y + 28;
          }
          return walls >= 1 && steep(q) < 0.3;
        },
        60, 900);
    sun(p, 52, true);
    const D3 f = clear(p, 190, 3, 0.5);
    scene(11, "through the canyon", 14, 1, along(way(p, f, 200, 24, 18), 12, -0.10, -0.15, 0.15));
  }
  if (wants(12)) {  // over the dunes to the water
    const D3 pool = find(
        [&](D3 q) {
          if (C(q).desert < 0.95 || H(q) > -0.9 || planet::oasis(q) < 0.95) return false;
          D3 x, z;
          planet::Chart::of(q).axes(q, x, z);
          for (int i = 0; i < 8; i++) {
            const D3 d = x * std::cos(i * 0.785) + z * std::sin(i * 0.785);
            const double near_ = H(off(q, d, 70)), far_ = H(off(q, d, 140));
            if (near_ > 9 || far_ > 22 || far_ < 2) return false;
          }
          return true;
        },
        60, 900);
    sun(pool, 24, true);
    D3 x, z;
    planet::Chart::of(pool).axes(pool, x, z);
    D3 f = x;
    double best = -1e9;
    for (int i = 0; i < 24; i++) {
      const D3 d = x * std::cos(i * 0.2618) + z * std::sin(i * 0.2618);
      const double h = H(off(pool, d, 150)) - 8 * planet::dot(d, sunDir(G.sunAngle));
      if (h > best) {
        best = h;
        f = d;
      }
    }
    const Way w = way(off(pool, f, 190), f * -1.0, 160, 3.0, 12);
    go(w.from, w.to, 8);
    scene(12, "over the dunes to an oasis", 12, 2, [=, this](float t) {
      const double s = 150 * (smooth(-0.35, 1.02, t / 12.0) - smooth(-0.35, 1.02, 0));
      watch(off(w.from, w.to, s), over(w, s) + 7 * (1 - smooth(0, 10, t)), pool, 2.5, w.to * 14.0);
    });
  }
  if (wants(13)) {  // the highest waterfall near the first beach
    planet::Fall f;
    std::vector<uint64_t> ids;
    for (int i = -9; i <= 9; i++)
      for (int j = -9; j <= 9; j++) {
        const planet::Chart c = planet::Chart::of(off(off(start, sea, i * 1000.0), side, j * 1000.0));
        if (std::find(ids.begin(), ids.end(), c.id) != ids.end()) continue;
        ids.push_back(c.id);
        const planet::Fall q = planet::findFall(c);
        if (q.is && (!f.is || q.top > f.top)) f = q;
      }
    auto spot = [f](double u, double v) { return planet::unit(f.n + f.f * (u / planet::R) + f.r * (v / planet::R)); };
    if (f.is) {
      sun(f.n, 40, true);
      go(spot(24, 8), f.f * -1.0, 5);
      scene(13, "a waterfall", 14, 9, [=, this](float t) {
        const double k = smooth(0, 13, t);
        const D3 n = spot(26 - 10 * k, 9 - 11 * k);
        watch(n, std::max(planet::height(n), 0.0) + 5 - 3.2 * k, spot(0, 0), f.top * (0.45 + 0.1 * k));
      });
    }
  }
  if (wants(14)) {  // over the corn and the lavender
    const D3 p = find(
        [&](D3 q) {
          const double y = H(q);
          if (y < 12 || y > 60 || !mild(q) || planet::farm(q, y) < 0.9 || steep(q) > 0.10) return false;
          D3 x, z;
          planet::Chart::of(q).axes(q, x, z);
          for (int i = 0; i < 8; i++) {
            const D3 d = off(q, x * std::cos(i * 0.785) + z * std::sin(i * 0.785), 110);
            if (planet::farm(d, H(d)) < 0.8) return false;
          }
          return true;
        },
        60, 1500);
    sun(p, 24, true);
    const D3 f = clear(p, 130, 4);
    scene(14, "over the fields", 14, 2, along(way(p, f, 140, 2.6, 10), 8.5, -0.06, -0.1, 0.1, 30));
  }
  for (int k = 0; k < 2; k++)
    if (wants(15 + k)) {  // two woods of the mild land
      const D3 p = find(
          [&](D3 q) {
            const double y = H(q);
            return y > 14 && y < 70 && mild(q) && steep(q) < 0.22 && woods(q, y) > 0.28 && (!k || apart(q, start) > 5000);
          },
          70, 600);
      sun(p, k ? 38 : 45, k == 0);
      const D3 f = clear(p, 24, k ? 3.2 : 1.8, 0, sunDir(G.sunAngle), -4);
      scene(15 + k, k ? "in another wood" : "under the trees", k ? 11.f : 12.f, 2,
            along(way(p, f, 28, k ? 1.2 : 1.7), 1.7, k ? 0.10 : 0.0, 0.2, -0.2));
    }
  if (wants(17)) {  // snow
    const D3 p = find(
        [&](D3 q) {
          const double y = H(q);
          return y > 10 && y < 60 && C(q).cold > 0.97 && steep(q) < 0.15 && woods(q, y) > 0.06;
        },
        120, 900);
    sun(p, 16, false);
    const D3 f = clear(p, 34, 3.2);
    scene(17, "the land of snow", 11, 3, along(way(p, f, 36, 1.8), 2.2, 0.03, -0.2, 0.15, 1.0));
  }
  if (wants(18)) {  // the ice gives way
    // the toys of the beach lie where one arrives, so arrive elsewhere
    const D3 p = find(
        [&](D3 q) {
          if (C(q).cold < 0.95 || planet::oasis(q) < 0.9 || H(q) != planet::ICE) return false;
          D3 x, z;
          planet::Chart::of(q).axes(q, x, z);
          return H(off(q, x, 25)) == planet::ICE && H(off(q, z, 25)) == planet::ICE && H(off(q, x, 120)) > 2;
        },
        60, 900);
    sun(p, 20, true);
    {
      const D3 f = level(sunDir(G.sunAngle), p), far_ = off(p, f, -19);
      go(far_, f, 1.6);
      wait(1);
      const double h = planet::height(p) + 1.6;
      cam = [=, this](float) { stand(p, h, f, -0.2); };
      wait(1);
      here();
    }
    scene(
        18, "breaking the ice of a lake", 21, 2,
        [=, this](float t) {
          const Vec3 hit = near_(1.5f, 1.6f, 0),
                     e = mix(mix(near_(-11, 2.5f, 0.9f), near_(-0.9f, 1.9f, 1.35f), smooth(-1.5, 5.4, t)),
                             near_(-2.4f, -1.2f, 1.6f), smooth(10, 14, t));
          look(e, mix(mix(near_(4, 1, 0.1f), hit, smooth(2.5, 5.4, t)), near_(3.6f, 1.2f, 0), smooth(10, 12.2, t)));
        },
        [=, this](float t) {
          in.use = false;
          double slow = 0;
          for (double w : { 6.0, 7.9, 9.8 }) {
            if (at((float)w)) use(Game::HAMMER);
            slow += 0.6 * smooth(w + 0.02, w + 0.1, t) * (1 - smooth(w + 0.9, w + 1.3, t));
          }
          if (at(12.6f)) G.boom(near_(4.4f, 1.8f, 0.1f), 1.5f);
          if (at(16)) G.boom(near_(6.2f, -2.0f, 0.1f), 1.0f);
          slow += 0.75 * smooth(12.55, 12.7, t) * (1 - smooth(14.8, 15.6, t));
          G.speedOfTime = float(1 - slow);
        });
  }
  if (wants(19)) {  // round the mountain
    D3 top = start;
    double most = -1e9;
    for (int i = -60; i <= 60; i++)
      for (int j = -60; j <= 60; j++) {
        const D3 q = off(off(start, sea, i * 400), side, j * 400);
        const double h = H(q) - 4 * std::hypot(i, j);
        if (h > most) {
          most = h;
          top = q;
        }
      }
    for (double s = 160; s > 1; s *= 0.7)
      for (int k = 0; k < 8; k++) {
        const D3 q = off(off(top, sea, s * std::cos(k * 0.785)), side, s * std::sin(k * 0.785));
        if (H(q) > H(top)) top = q;
      }
    const double peak = H(top), r = std::clamp(peak * 0.9, 350.0, 1300.0);
    char b[80];
    snprintf(b, sizeof b, "  the mountain: %.0f m\n", peak);
    log += b;
    sun(top, 17, true);
    D3 x, z;
    planet::Chart::of(top).axes(top, x, z);
    auto ring = [=](double a, double r) { return off(off(top, x, r * std::cos(a)), z, r * std::sin(a)); };
    const D3 s = sunDir(G.sunAngle);
    const double a0 = std::atan2(planet::dot(s, z), planet::dot(s, x)) - 1.3;
    double high = peak * 0.8;
    for (int i = 0; i <= 60; i++) high = std::max(high, H(ring(a0 + 0.075 * 14 * i / 60, r * (1 - 0.168 * i / 60))) + 60);
    go(ring(a0, r), x, high);
    scene(19, "round the snowy peak", 14, 1, [=, this](float t) {
      const double a = a0 + 0.075 * t;
      const D3 n = ring(a, r * (1 - 0.012 * t));
      watch(n, high + peak * 0.012 * t, top, peak * 0.84, level(ring(a + 0.01, r) - n, n) * 70.0);
    });
  }
  if (wants(20)) {  // up through the clouds
    weather(2);
    sun(start, 13, true);
    auto last = std::make_shared<D3>(start);
    go(start, side, 500);
    const D3 d = planet::unit(level(sunDir(G.sunAngle), start) * 0.85 + side * 0.5);
    scene(20, "up through the clouds", 14, 2, [=, this](float t) {
      const D3 n = off(off(start, sea, 2500), d, -2500 + 190.0 * t), v = (n - *last) * (planet::R * rate);
      *last = n;
      stand(n, 700 + 1500 * smooth(-0.1, 1.05, t / 14.0), d, 0.10 - 0.24 * smooth(0.2, 1, t / 14.0), v);
    });
  }
}

void Tour::wild() {
  if (wants(21)) {  // a storm over the sea
    weather(4);
    sun(start, -2.5, true);
    const D3 p = off(off(start, side, -60), sea, 1);
    go(p, sea, 1.8);
    scene(
        21, "a storm over the sea", 13, 6,
        [=, this](float t) {
          const D3 n = off(p, side, 0.6 * t);
          stand(n, std::max(planet::height(n), 0.0) + 1.7, planet::unit(side + sea * (0.75 - 0.02 * t)), 0.09, side * 0.6);
        },
        [this](float) {
          if (at(1.6f)) G.strike(1300, 0.15f);
          if (at(4.6f)) G.strike(700, -0.25f);
          if (at(6.1f)) G.strike(1900, 0.25f);
          if (at(8.8f)) G.strike(430, 0.08f);
          if (at(11.0f)) G.strike(900, -0.1f);
        });
  }
  if (wants(22)) {  // a whirlwind comes ashore
    weather(2);
    sun(start, 14, true);
    beachPlace(150);
    for (int i = 0; i < 26; i++) drop(i % 3 ? 3 : 2, i % 3 ? 0.22f : 0.2f, near_(any(4, 11), any(-4, 4), 0), 0.3f, false);
    scene(
        22, "a whirlwind", 13, 3,
        [=, this](float t) { look(mix(near_(-5.5f, -3, 1.4f), near_(-6.5f, 3, 1.9f), smooth(0, 12, t)), near_(7, 0, 2.6f)); },
        [this](float t) {
          if (at(0.5f)) G.start(Game::TORNADO, near_(8, 0, 0), 5, 17, 25);
          const Vec3 to = near_(8.5f + 1.5f * std::cos(t * 0.5f), 2.5f * std::sin(t * 0.6f), 0);
          for (auto& e : G.fx)
            if (e.kind == Game::TORNADO) e.v = { (to.x - e.p.x) * 0.7f, 0, (to.z - e.p.z) * 0.7f };
        });
  }
  if (wants(23)) {  // a black hole over the sand
    sun(start, -1.5, true);
    beachPlace(215);
    for (int i = 0; i < 24; i++) drop(1 + i % 3, i % 3 ? 0.2f : any(0.1f, 0.25f), near_(any(3, 9), any(-4, 4), 0), 0.3f, false);
    scene(
        23, "a black hole", 13, 3,
        [=, this](float t) {
          look(mix(near_(-2.0f, 3.6f, 4.2f), near_(-1.2f, -3.4f, 5.4f), smooth(0, 12, t)), near_(6, 0, 1.6f));
        },
        [this](float) {
          if (at(0.8f)) G.start(Game::HOLE, near_(6, 0, 1.8f), 1.1f, 170, 10);
        });
  }
  if (wants(24)) {  // a volcano at dusk
    sun(start, -1, true);
    beachPlace(280);
    scene(
        24, "a volcano is born", 16, 1,
        [=, this](float t) {
          look(mix(near_(-7, -3.5f, 1.6f), near_(-8.5f, 4, 2.6f), smooth(0, 15, t)),
               near_(7, 0, 1.4f + 1.4f * (float)smooth(2, 10, t)));
        },
        [this](float) {
          if (at(0.5f)) {
            G.start(Game::VOLCANO, near_(7, 0, 0), 4.5f, 11, 30);
            G.cutOnce = true;
          }
        });
  }
  if (wants(25)) {  // a fire on the beach, and the night comes
    sun(start, 4, true);
    const float a0 = G.sunAngle;
    beachPlace(-30);
    scene(
        25, "a campfire while night falls", 14, 1,
        [=, this](float t) {
          G.sunAngle = a0 + 0.62f * (float)smooth(2, 13.5, t);
          look(mix(near_(-2.6f, 1.8f, 1.1f), near_(-3.2f, -1.4f, 0.9f), smooth(0, 13, t)),
               mix(near_(0.5f, 0, 0.1f), near_(1.6f, 0, 1.2f), smooth(5, 12, t)));
        },
        [this](float) {
          in.use = false;
          if (at(0.6f)) use(Game::CAMPFIRE);
        });
  }
}

void Tour::space() {
  auto toOther = [this](D3& dir, double& up) {
    const D3 n = G.under(), u = planet::unit(G.other());
    up = std::asin(std::clamp(planet::dot(u, n), -1.0, 1.0));
    dir = level(u, n);
  };
  if (wants(26)) {  // the moon comes apart over the sea
    weather(0);
    G.sunAngle = 3.5f;
    go(start, sea, 1.7);
    for (int i = 0; i < 60 && planet::dot(planet::unit(G.other()), G.under()) < 0.35; i++) G.sunAngle += 0.1f;
    const D3 p = off(start, sea, -2);
    go(p, sea, 1.7);
    scene(
        26, "the moon blown up", 28, 4,
        [=, this](float t) {
          D3 d;
          double up;
          toOther(d, up);
          const double wide = smooth(13, 17, t);
          set_.v[S::FOV] = float(60 - 38 * smooth(0.3, 3.8, t) * (1 - 0.35 * smooth(5.8, 8, t)) * (1 - wide));
          stand(off(p, side, 0.1 * t), planet::height(p) + 1.75, d, up * (1 - 0.55 * wide) - 0.03 * smooth(0.5, 4, t));
        },
        [this](float) {
          if (at(4.5f)) in.hit['J'] = true;
        });
    mend();
    go(start, sea, 1.7);
    wait(1);
  }
  if (wants(27) || wants(28)) {  // low over the moon; then the planet itself
    const float was = G.sunAngle;
    G.goTo(1);
    const D3 s = sunDir(G.sunAngle), Q = G.moonWay() * -1.0, p = planet::unit(Q + s * -planet::dot(Q, s)),
             c = planet::cross(s, p);
    auto moon = [&](double up, double a) {
      return planet::unit(s * up + (p * std::cos(a) + c * std::sin(a)) * std::sqrt(1 - up * up));
    };
    if (wants(27)) {
      const D3 n0 = moon(0.22, 0.9), f = level(Q, n0);
      const double R = planet::R, foot = planet::height(planet::unit(n0 + f * (1997 / R))) + 2;
      go(n0, f, 900);
      scene(27, "over the craters of the moon", 14, 1, [=, this](float t) {
        const D3 n = planet::unit(n0 + f * (260 * (t - t * t / 31) / R));
        stand(n, std::max(planet::height(n) + 2, foot + 850 * std::pow(std::max(0.0, 1 - t / 13.5), 1.7)), level(f, n),
              -0.45 + 0.50 * smooth(1, 13, t), f * (260 * (1 - t / 15.5)));
      });
    }
    if (wants(28)) {
      const D3 n = moon(0.30, 0.9);
      go(n, Q, 1.7);
      wait(1);
      scene(
          28, "the planet blown up, seen from the moon", 27, 3,
          [=, this](float t) {
            D3 d;
            double up;
            toOther(d, up);
            const double wide = smooth(12, 17, t);
            set_.v[S::FOV] = float(60 - 46 * smooth(0.3, 3.6, t) * (1 - 0.6 * smooth(5.4, 7.5, t)) * (1 - wide));
            stand(n, planet::height(n) + 1.75, turned(d, n, 0.10 * std::sin(t * 0.1)),
                  up - 0.06 * (1 - smooth(0.3, 3.6, t)) - 0.16 * wide);
          },
          [this](float) {
            if (at(4)) in.hit['J'] = true;
          });
    }
    mend();
    G.goTo(0);
    G.sunAngle = was;
    go(start, sea, 1.7);
    wait(1);
  }
  if (wants(29)) {  // and away
    const double R = planet::R;
    sun(start, 9, true);
    auto last = std::make_shared<D3>(start);
    const D3 p = off(start, side, 90);
    go(p, side, 1.7);
    const D3 to = planet::unit(side * -0.85 + sea * 0.60);
    scene(29, "away from the beach into space", 17, 5, [=, this](float t) {
      const double k = std::pow(std::clamp((t - 1.5) / 14.0, 0.0, 1.0), 1.35), h = 1.7 * std::exp(std::log(360000 / 1.7) * k),
                   dip = std::acos(R / (R + h));
      const D3 n = off(off(p, sea, 0.5), to, -std::min(h, 60000.0)), v = (n - *last) * (R * rate);
      *last = n;
      stand(n, std::max(h, planet::height(n) + 1.7), to,
            -std::min(1.50, dip * 1.10 + 0.04 + 0.16 * std::exp(-std::pow(std::log(h / 100.0) / 2.2, 2))), v);
    });
  }
}

#include "action.inc"

std::string filmTour(void (*pump)()) {
  Tour t{ *game, pump };
  try {
    return t.run();
  } catch (const std::exception& e) { return t.log + "  " + e.what() + " FAILED\n"; }
}
