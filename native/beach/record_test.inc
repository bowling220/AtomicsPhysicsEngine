// --beach-shot terrain record: films two seconds of a wood while the camera turns evenly, then looks at the file with ffprobe:
// its size, its speed, how many pictures and how much sound it has, and whether the settings came back. Included by beachmap.cpp.
std::string testRecord(void (*pump)()) {
  using S = Settings;
  using planet::D3;
  std::string log;
  char b[400];
  Game& G = *game;
  G.hint = -1;
  G.give();
  auto say = [&](const char* what, bool good) {
    snprintf(b, sizeof b, "%-60s %s\n", what, good ? "ok" : "FAILED");
    log += b;
  };
  auto run = [&](int n) {
    for (int i = 0; i < n; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  const D3 home = G.home[1];
  D3 cx, cz;
  planet::Chart::of(home).axes(home, cx, cz);
  D3 at = home;
  for (int r = 4; r < 700; r++) {
    bool got = false;
    for (int i = 0; i < 8 * r && !got; i++) {
      const double a = 2 * planet::PI * i / (8 * r);
      const D3 p = planet::unit(home + (cx * std::cos(a) + cz * std::sin(a)) * (r * 30 / planet::R));
      const double y = planet::height(p, true);
      if (y > 12 && y < 45 && planet::grade(p) < 0.25 && planet::Wood::density(p, y) > 0.29) {
        at = p;
        got = true;
      }
    }
    if (got) break;
  }
  G.placeOn(at, cx, 1.7);
  G.fly = true;
  G.pitch = 0.02f;
  run(160);
  G.shot = docs + L"\\record_game.png";
  run(1);
  const Settings mine = set_;
  const int mode = picture.mode;
  const VkExtent2D window = ctx.size;
  try {
    for (int k = wcsstr(GetCommandLineW(), L" page") ? 2 : 0; k < 2; k++) {
      // 1080p at 60, then 4K at 30 with the writing
      set_ = mine;
      set_.v[S::RECSIZE] = k ? 3.f : 1.f;
      set_.v[S::RECRATE] = k ? 1.f : 2.f;
      set_.v[S::RECWORDS] = (float)k;
      const int rate = Recorder::RATE[(int)set_[S::RECRATE]], n = k ? rate : 2 * rate;
      const double t0 = now();
      record(true);
      say("it starts", filmer.on);
      if (!filmer.on) {
        log += "  " + filmer.said() + "\n";
        return log;
      }
      const double t1 = now();
      const std::wstring path = filmer.folder + L"\\" + filmer.name + L".mp4";
      const double sim0 = G.beach.simTime;
      for (int i = 0; i < n; i++) {
        pump();
        G.yaw += 0.25f / rate;
        if (i == n / 2) {
          G.boom({ G.eye.x + 9 * std::sin(G.yaw), G.eye.y - 1.5f, G.eye.z + 9 * std::cos(G.yaw) }, 1);
          if (!k) { G.shot = docs + L"\\record_film.png"; }
        }
        filmFrame();
      }
      const double t2 = now(), sim = G.beach.simTime - sim0;
      const VkExtent2D low = ctx.low;
      const long long made = filmer.frames;
      record(false);
      filmer.close();
      run(5);
      const double t3 = now();
      snprintf(b, sizeof b, "  %s at %d: drawn at %u x %u, %.0f ms a picture, start %.1f s, end %.1f s\n  %s\n",
               Recorder::SIZE[k ? 3 : 1], rate, low.width, low.height, (t2 - t1) * 1000 / n, t1 - t0, t3 - t2,
               filmer.said().c_str());
      log += b;
      say("every picture was taken", made == n);
      snprintf(b, sizeof b, "  the world moved on by %.3f s in %.3f s of film\n", sim, double(n) / rate);
      log += b;
      say("the world keeps the time of the film", std::fabs(sim - double(n) / rate) < 0.02);
      std::string out;
      if (FILE* p =
              _wpopen((L"ffprobe -v error -count_frames -show_entries "
                       L"stream=codec_type,width,height,r_frame_rate,nb_read_frames,duration,color_space -of compact=nk=0 \"" +
                       path + L"\"")
                          .c_str(),
                      L"r")) {
        while (fgets(b, sizeof b, p)) out += b;
        _pclose(p);
      }
      log += out;
      char want[200];
      snprintf(want, sizeof want, "width=%d|height=%d", k ? 3840 : 1920, k ? 2160 : 1080);
      say("the file has the size asked for", out.find(want) != std::string::npos);
      snprintf(want, sizeof want, "nb_read_frames=%d", n);
      say("and every picture", out.find(want) != std::string::npos);
      snprintf(want, sizeof want, "r_frame_rate=%d/1", rate);
      say("and the speed", out.find(want) != std::string::npos);
      say("and sound", out.find("codec_type=audio") != std::string::npos);
      say("the window is as before", ctx.size.width == window.width && ctx.size.height == window.height);
      bool same = picture.mode == mode;
      for (int i = 0; i < S::RECRATE; i++) same = same && std::fabs(set_[i] - mine[i]) < 0.001f;
      say("and so are the settings", same);
    }
  } catch (const std::exception& e) {
    snprintf(b, sizeof b, "  %s, after %lld pictures\n", e.what(), filmer.frames);
    log += b;
    say("the card keeps up", false);
  }
  set_ = mine;
  G.give();
  menuPage = S::RECORDPAGE;
  G.setMenu(true);
  run(3);
  G.shot = docs + L"\\record_page.png";
  run(1);
  filmPlace.open = true;
  run(2);
  G.shot = docs + L"\\record_page_open.png";
  run(1);
  filmPlace.open = false;
  G.setMenu(false);
  run(2);
  return log;
}
