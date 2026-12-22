// Pictures of gas and of the lens: the bucket close up and what is out of focus behind it, a blast from its flash to its smoke, a
// great one, and dust. "terrain gas". Included by beachmap.cpp.
std::string testGas(void (*pump)()) {
  Game& G = *game;
  G.hint = -1;
  std::string log;
  char line[160];
  set_.v[Settings::WEATHER] = 1;
  auto run = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto pic = [&](const wchar_t* name) {
    G.shot = docs + L"\\gas_" + name + L".png";
    run(1);
  };
  auto cost = [&](const char* what) {
    vkDeviceWaitIdle(ctx.dev);
    const double a = now();
    run(20);
    vkDeviceWaitIdle(ctx.dev);
    snprintf(line, sizeof line, "  %-28s %6.2f ms a frame\n", what, (now() - a) * 1000 / 20);
    log += line;
  };

  run(200);
  G.fly = true;
  const float fx = -std::sin(G.yaw), fz = -std::cos(G.yaw), rx = fz, rz = -fx;
  const Vec3 eye{ G.eye.x + fx * 2, G.eye.y, G.eye.z + fz * 2 };
  G.lookAt(eye, { eye.x + fx * 2, eye.y - 1.6f, eye.z + fz * 2 });
  run(20);
  const float ground = G.beach.stateAt(0)[1];
  auto at = [&](float ahead, float right, float up) {
    return Vec3{ eye.x + fx * ahead + rx * right, ground + up, eye.z + fz * ahead + rz * right };
  };
  G.put(8, at(2, 0, 0.3f));
  const int slot = G.slot;
  run(150);
  auto bucket = [&] {
    const float* b = G.beach.stateAt(32 + slot);
    return Vec3{ b[0], b[1], b[2] };
  };
  const Vec3 b = bucket();
  auto near_ = [&](float away, float side, float up) {
    G.lookAt({ b.x - fx * away + rx * side, b.y + up, b.z - fz * away + rz * side }, b);
    run(60);
  };
  near_(0.62f, 0.25f, 0.36f);
  pic(L"bucket");
  near_(0.80f, -0.30f, 0.06f);
  pic(L"bucket_low");
  cost("lens, near");
  const float was = set_[Settings::FOCUS];
  set_.v[Settings::FOCUS] = 0;
  run(20);
  pic(L"bucket_sharp");
  cost("no lens, near");
  set_.v[Settings::FOCUS] = was;
  G.lookAt(at(-1, 0, 1.6f), at(12, 0, 1.0f));
  run(60);
  pic(L"far");
  cost("lens, far");
  set_.v[Settings::FOCUS] = 0;
  run(5);
  cost("no lens, far");
  set_.v[Settings::FOCUS] = was;

  auto series = [&](const wchar_t* name, float back, float high, float ahead, float strength, std::initializer_list<int> frames) {
    G.lookAt(at(-back, 0, high), at(ahead, 0, 0.8f * high));
    run(30);
    G.blastAfter(0, at(ahead, 0, 0.2f), strength);
    int done = 0, n = 0;
    for (int f : frames) {
      run(f - done - 1);
      wchar_t s[60];
      swprintf(s, 60, L"%ls_%d", name, ++n);
      pic(s);
      done = f;
      if (n == 3) {
        snprintf(line, sizeof line, "%ls", name);
        const std::string what = line;
        cost(what.c_str());
        done += 20;
      }
    }
  };
  series(L"blast", -5, 1.6f, 10, 2.6f, { 4, 14, 34, 90, 180 });
  series(L"great", 24, 7, 12, 14, { 6, 30, 80, 200, 420 });
  return log;
}
