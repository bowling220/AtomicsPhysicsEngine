// Wind and weather, free flight, and the way to the moon, with the real controls. Included by beachmap.cpp.
std::string testWeather(void (*pump)(), const wchar_t* only) {
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = -1;
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const std::wstring& n) {
    G.shot = docs + L"\\weather_" + n + L".png";
    run(1);
  };
  auto say = [&](const char* what, bool good) {
    snprintf(b, sizeof b, "%-60s %s\n", what, good ? "ok" : "FAILED");
    log += b;
  };
  auto speed = [&](const char* what) {
    vkDeviceWaitIdle(ctx.dev);
    const auto a = std::chrono::steady_clock::now();
    run(120);
    vkDeviceWaitIdle(ctx.dev);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 120;
    snprintf(b, sizeof b, "  %-34s %6.2f ms, %4.0f fps\n", what, ms, 1000 / ms);
    log += b;
  };
  auto passes = [&] {
    G.beach.profile = true;
    run(90);
    std::vector<std::pair<VkPipeline, double>> sum;
    for (size_t i = 0; i < G.beach.names.size(); i++) {
      auto it = std::find_if(sum.begin(), sum.end(), [&](auto& x) { return x.first == G.beach.names[i]; });
      if (it == sum.end()) sum.push_back({ G.beach.names[i], ctx.ms[i] });
      else it->second += ctx.ms[i];
    }
    auto& B = G.beach;
    const std::pair<VkPipeline, const char*> N[] = { { B.tiles, "tiles" },   { B.treeC, "trees" },       { B.init_, "init" },
                                                     { B.water, "water" },   { B.sand, "sand" },         { B.foam, "foam" },
                                                     { B.derive, "derive" }, { B.interact, "interact" }, { B.sky_, "sky" },
                                                     { B.body, "body" },     { B.splat, "splat" },       { B.splash, "splash" },
                                                     { B.part, "part" },     { B.sound, "sound" },       { B.page, "page" } };
    log += "  ms:";
    for (auto& x : sum) {
      const char* n = "other";
      for (auto& q : N)
        if (q.first == x.first) n = q.second;
      snprintf(b, sizeof b, " %s %.2f", n, x.second);
      log += b;
    }
    const size_t m = B.names.size();
    const char* D[] = { "draw bodies", "draw plants", "draw land and water", "draw sky", "draw particles" };
    for (int i = 0; i < 5; i++) {
      snprintf(b, sizeof b, " | %s %.2f", D[i], ctx.ms[m + i]);
      log += b;
    }
    log += "\n";
    G.beach.profile = false;
    run(5);
  };
  const planet::D3 start = G.home[1], sea = G.home[0], side = planet::cross(start, sea);
  auto off = [&](planet::D3 n, double ahead, double r) {
    const planet::D3 f = planet::unit(sea - n * planet::dot(sea, n)), q = planet::cross(f, n);
    return planet::unit(n + f * (ahead / planet::R) + q * (r / planet::R));
  };
  auto sky = [&](int k) {
    set_.v[Settings::WEATHER] = (float)k;
    G.kind = k;
    G.sky = Game::SKIES[k];
    G.damp = k > 2 ? 1.f : 0.f;
  };
  const bool weather = !only || !wcsstr(only, L"moon"), moon = !only || !wcsstr(only, L"sky");
  const float sun = G.sunAngle;
  auto jumpHigh = [&] {
    G.fly = false;
    run(150);
    const float y0 = G.eye.y;
    float top = y0;
    in.hit[VK_SPACE] = true;
    run(1);
    int n = 0;
    for (; n < 600 && G.airborne; n++) {
      run(1);
      top = std::max(top, G.eye.y);
    }
    return std::pair<float, float>(top - y0, n / 60.f);
  };
  planet::D3 wood = start;
  {
    double most = -1;
    for (int i = 0; i < 6000; i++) {
      const planet::D3 q = off(start, -1500 + 60 * (i % 100), (i / 100 - 30) * 60);
      const double y = planet::height(q, true), d = planet::Wood::density(q, y) - std::fabs(y - 14) * 0.004;
      if (d > most) {
        most = d;
        wood = q;
      }
    }
  }
  if (only && wcsstr(only, L"art")) {
    // the pictures for the main menu, and one of every screen of the planet
    auto screen = [&](const std::wstring& n) {
      G.shot = docs + L"\\screen_" + n + L".png";
      run(1);
    };
    G.plain = true;
    sky(1);
    const double sa = G.sunAngle, st = 0.45;
    const planet::D3 S = planet::unit(G.home[0] * (-std::cos(sa) * std::cos(st)) + G.home[1] * std::sin(sa) +
                                      G.home[2] * (std::cos(sa) * std::sin(st))),
                     e1 = planet::unit(planet::cross(S, start)), e2 = planet::cross(S, e1);
    for (int k = 0; k < 6; k++) {
      const double t = k * 1.047;
      const planet::D3 aside = e1 * std::cos(t) + e2 * std::sin(t), at = planet::unit(S + aside * 0.75);
      G.placeOn(at, aside, 185000);
      G.fly = true;
      auto q = G.frame3();
      q.F = at * -1.0;
      q.R = planet::unit(planet::cross(q.F, planet::unit(aside + planet::cross(at, aside) * 0.6)));
      q.U = planet::cross(q.R, q.F);
      G.settle(G.standAt(), q);
      run(30);
      screen(L"art_globe" + std::to_wstring(k));
    }
    G.placeOn(S, start, 70000);
    G.pitch = -0.62f;
    G.fly = true;
    run(40);
    screen(L"art_rim");
    G.plain = false;
    G.startPlanet();
    G.hint = 9;
    run(200);
    screen(L"planet_walk");
    G.fly = true;
    G.eye.y += 30;
    G.saidSky = 4;
    run(60);
    screen(L"planet_fly");
    G.setMenu(true);
    for (menuPage = 0; menuPage < Settings::PAGES; menuPage++) {
      run(2);
      screen(L"settings" + std::to_wstring(menuPage));
    }
    menuPage = 0;
    G.setMenu(false);
    G.setEdit(true);
    for (G.editorPage = 0; G.editorPage < 4; G.editorPage++) {
      run(2);
      screen(L"planet_editor" + std::to_wstring(G.editorPage));
    }
    G.editorPage = 0;
    G.setEdit(false);
    G.placeOn(start, sea, 90000);
    G.fly = true;
    run(20);
    screen(L"space");
    set_.v[Settings::WEATHER] = 0;
    return "screens ok\n";
  }
  if (only && wcsstr(only, L"edge")) {
    // ridges, the water's edge and things in the water, where pixels show first; and what a finer picture costs
    planet::D3 hill = start;
    double top = 0;
    for (int i = 0; i < 30000; i++) {
      const planet::D3 q = off(start, -20000 + 200 * (i % 200), (i / 200 - 75) * 260);
      const double h = planet::height(q, true);
      if (h > top && h < 600) {
        top = h;
        hill = q;
      }
    }
    const float up0 = set_[Settings::UPSCALER], sc0 = set_[Settings::SCALE];
    picture.mode = Picture::N;
    for (int m = 0; m < 4; m++) {
      set_.v[Settings::SCALE] = m == 0 || m == 3 ? 0.67f : m == 1 ? 0.77f : 1.f;
      set_.v[Settings::UPSCALER] = m == 3 ? 3.f : 0.f;
      const std::wstring t = m == 0 ? L"67" : m == 1 ? L"77" : m == 2 ? L"100" : L"dlss67";
      const std::string s(t.begin(), t.end());
      G.startPlanet();
      sky(3);
      G.placeOn(hill, sea, 2);
      G.fly = true;
      run(200);
      pic(L"edge_ridge_" + t);
      if (m == 0) {
        const float c = set_[Settings::CLOUDQ];
        set_.v[Settings::CLOUDQ] = 0;
        run(60);
        pic(L"edge_ridge_bare");
        set_.v[Settings::CLOUDQ] = c;
      }
      G.startPlanet();
      run(200);
      G.pitch = -0.75f;
      run(60);
      pic(L"edge_tools_" + t);
      G.placeOn(start, side + sea * 0.5, 1.7);
      G.pitch = -0.04f;
      run(200);
      pic(L"edge_shore_" + t);
      G.placeOn(off(start, 14, 0), sea, 1.7);
      G.fly = true;
      G.pitch = -0.6f;
      run(100);
      in.hit['B'] = true;
      run(60);
      pic(L"edge_water_" + t);
      sky(1);
      G.placeOn(start, side + sea * 0.5, 1.7);
      G.pitch = -0.04f;
      run(200);
      pic(L"edge_clear_" + t);
      speed(("beach, clear, " + s).c_str());
      G.placeOn(wood, sea, 2.0);
      G.fly = true;
      run(100);
      speed(("wood, clear, " + s).c_str());
    }
    set_.v[Settings::SCALE] = sc0;
    set_.v[Settings::UPSCALER] = up0;
    set_.v[Settings::WEATHER] = 0;
    return log;
  }
  if (weather) {
    const wchar_t* N[5] = { L"", L"clear", L"cloudy", L"rain", L"storm" };
    for (int k = 1; k < 5; k++) {
      sky(k);
      G.placeOn(start, side + sea * 0.5, 1.7);
      G.pitch = -0.04f;
      run(260);
      pic(std::wstring(L"1_") + N[k] + L"_beach");
      const std::string w(N[k], N[k] + wcslen(N[k]));
      speed(("on the beach, " + w).c_str());
      if (k == 1 || k == 4) passes();
      G.placeOn(wood, sea, 2.0);
      G.fly = true;
      G.pitch = 0.04f;
      run(200);
      pic(std::wstring(L"2_") + N[k] + L"_wood");
      speed(("in the wood, " + w).c_str());
    }
    G.placeOn(start, sea, 1.7);
    G.pitch = -0.05f;
    run(200);
    G.strike(1500, 0.12f);
    run(5);
    pic(L"3_lightning");
    G.placeOn(start, sea, 1.7);
    G.pitch = -0.6f;
    run(150);
    pic(L"4_rain_on_water");
    G.placeOn(off(start, -300, 0), sea + side, 250);
    G.pitch = -0.2f;
    run(60);
    pic(L"5_storm_250m");
    G.placeOn(off(start, -300, 0), sea + side, 4500);
    G.pitch = -0.25f;
    run(60);
    pic(L"6_above_the_storm");
    {
      planet::D3 hill = start;
      double top = 0;
      for (int i = 0; i < 30000; i++) {
        const planet::D3 q = off(start, -20000 + 200 * (i % 200), (i / 200 - 75) * 260);
        const double h = planet::height(q, true);
        if (h > top && h < 600) {
          top = h;
          hill = q;
        }
      }
      sky(3);
      G.placeOn(hill, sea, 2);
      G.fly = true;
      run(200);
      pic(L"7_snow");
    }
    sky(1);
    G.startPlanet();
    run(60);
  }
  {
    const auto j = jumpHigh();
    snprintf(b, sizeof b, "  jump on the planet: %.2f m, %.2f s, gravity %.2f\n", j.first, j.second, G.grav());
    log += b;
    say("a jump on the planet is about half a metre", j.first > 0.38 && j.first < 0.55);
  }
  if (moon) {
    // take off and fly there: look at it, hold W
    in.hit[VK_SPACE] = true;
    run(3);
    in.hit[VK_SPACE] = true;
    run(2);
    say("Space twice: you fly", G.fly);
    in.key[VK_SPACE] = true;
    int n = 0;
    while (G.eye.y + G.W.datum < 60000 && n++ < 6000) run(1);
    in.key[VK_SPACE] = false;
    run(60);
    snprintf(b, sizeof b, "  60 km up after %.1f s\n", n / 60.0);
    log += b;
    say("free flight in space", G.inSpace);
    pic(L"a_space");
    auto lookTo = [&](planet::D3 o) {
      auto q = G.frame3();
      q.F = planet::unit(o);
      q.R = planet::unit(planet::cross(q.F, std::fabs(q.F.y) < 0.9 ? planet::D3{ 0, 1, 0 } : planet::D3{ 1, 0, 0 }));
      q.U = planet::cross(q.R, q.F);
      G.settle(G.standAt(), q);
    };
    G.sunAngle = 0.9f;
    lookTo(G.other());
    run(30);
    pic(L"b_moon_ahead");
    {
      const auto q0 = G.frame3();
      in.key['Q'] = true;
      run(40);
      in.key['Q'] = false;
      const auto q1 = G.frame3();
      snprintf(b, sizeof b, "  roll: up turned %.2f, ahead kept %.6f\n", planet::dot(q0.U, q1.U), planet::dot(q0.F, q1.F));
      log += b;
      say("Q rolls you about where you look", planet::dot(q0.U, q1.U) < 0.9 && planet::dot(q0.F, q1.F) > 0.99999);
    }
    in.key['W'] = true;
    n = 0;
    bool near_ = false;
    double turned = 1;
    while (!planet::body && n < 12000) {
      const auto q0 = G.frame3();
      lookTo(G.other());
      run(1);
      n++;
      (void)q0;
      if (!near_ && planet::dot(G.other(), G.other()) < 9e5 * 9e5) {
        near_ = true;
        pic(L"c_moon_900km");
      }
    }
    const auto qa = G.frame3();
    run(1);
    turned = planet::dot(qa.F, G.frame3().F);
    snprintf(b, sizeof b, "  %.1f s more to the moon, then %.0f km over it, gravity %.2f\n", n / 60.0,
             (G.eye.y + G.W.datum) / 1000, G.grav());
    log += b;
    say("you reach the moon and go on in the same direction", planet::body == 1 && turned > 0.9999);
    pic(L"d_moon_arrive");
    speed("over the moon");
    n = 0;
    while (G.eye.y + G.W.datum > 30000 && n++ < 6000) run(1);
    in.key['W'] = false;
    run(30);
    pic(L"e_moon_30km");
    lookTo(G.other());
    run(10);
    pic(L"f_planet_from_moon_orbit");
    // down on it, where the sun stands low
    const planet::D3 S =
                         [&] {
                           const float a = G.sunAngle, t = 0.45f;
                           return planet::unit(G.home[0] * (-std::cos(a) * std::cos(t)) + G.home[1] * std::sin(a) +
                                               G.home[2] * (std::cos(a) * std::sin(t)));
                         }(),
                     P = G.moonWay() * -1.0;
    const planet::D3 spot = planet::unit(S * 0.45 + planet::unit(P + S * -planet::dot(P, S)) * 0.5 + planet::cross(S, P) * 0.6);
    G.placeOn(spot, P, 3000);
    G.pitch = -0.35f;
    run(20);
    pic(L"g_moon_3km");
    G.placeOn(spot, P, 300);
    G.pitch = -0.3f;
    run(20);
    pic(L"h_moon_300m");
    speed("300 m over the moon");
    G.placeOn(spot, P, 1.7);
    G.pitch = -0.1f;
    run(200);
    say("the moon's ground is real ground", G.beach.live());
    pic(L"i_moon_ground");
    speed("on the moon");
    passes();
    {
      const double up = planet::dot(planet::unit(G.other()), G.under());
      G.lookAt(G.eye, G.eye);
      G.yaw = [&] {
        planet::D3 cx, cz;
        G.W.chart.axes(G.under(), cx, cz);
        return (float)std::atan2(planet::dot(P, cx), planet::dot(P, cz));
      }();
      G.pitch = (float)std::asin(std::clamp(up, -1.0, 1.0)) - 0.12f;
      run(20);
      pic(L"j_planet_in_the_sky");
      G.pitch = -0.7f;
      run(20);
      pic(L"k_moon_footing");
    }
    {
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
      snprintf(b, sizeof b, "  ground on the card against the processor: at most %.4f m apart, %d places off\n", worst, bad);
      log += b;
      say("card and processor agree about the moon", bad == 0);
    }
    {
      const auto j = jumpHigh();
      snprintf(b, sizeof b, "  jump on the moon: %.2f m, %.2f s, gravity %.2f\n", j.first, j.second, G.grav());
      log += b;
      say("a jump on the moon is nearly three metres", j.first > 2.4 && j.first < 3.1);
    }
    G.pitch = -0.5f;
    run(20);
    in.hit['B'] = true;
    run(70);
    pic(L"l_ball_on_moon");
    G.brush = 0.35f;
    G.pitch = -0.8f;
    run(30);
    in.left = true;
    run(50);
    const bool clump = G.beach.stateAt(2)[3] == 7;
    in.left = false;
    run(120);
    say("you can dig the moon", clump);
    // and home again
    G.sunAngle = sun;
    G.fly = true;
    G.placeOn(spot, P, 60000);
    run(5);
    lookTo(G.other());
    in.key['W'] = true;
    n = 0;
    while (planet::body && n < 12000) {
      lookTo(G.other());
      run(1);
      n++;
    }
    pic(L"m_planet_ahead");
    n = 0;
    while (G.eye.y + G.W.datum > 3000 && n++ < 12000) {
      if (G.inSpace) lookTo(G.standAt() * -1.0);
      run(1);
    }
    in.key['W'] = false;
    snprintf(b, sizeof b, "  home after %.1f s\n", n / 60.0);
    log += b;
    say("and back to the planet", planet::body == 0 && G.eye.y + G.W.datum <= 3000);
    run(60);
    pic(L"n_home");
    G.startPlanet();
    run(200);
    say("on the beach again", G.beach.live());
    pic(L"o_beach");
  }
  set_.v[Settings::WEATHER] = 0;
  return log;
}
