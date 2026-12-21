// The made things (shaders/things.glsl) close up: each one alone, all of them together, and the crate in pieces. Included by
// beachmap.cpp.
std::string testThings(void (*pump)()) {
  enum { CRATE = 3, CAN = 4, SHOVEL = 5, BUCKET = 8, CUP = 9, STICK = 10 };

  struct Thing {
    int type;
    const wchar_t* name;
    float right, ahead, away, up;
    int slot;
  };

  Thing things[] = { { CRATE, L"crate", -0.95f, 0.30f, 0.85f, 0.45f }, { BUCKET, L"bucket", -0.30f, 0.25f, 0.55f, 0.38f },
                     { CAN, L"can", 0.02f, -0.10f, 0.36f, 0.22f },     { CUP, L"cup", 0.25f, 0.00f, 0.36f, 0.22f },
                     { STICK, L"stick", 0.30f, 0.45f, 0.50f, 0.40f },  { SHOVEL, L"shovel", 0.95f, 0.20f, 0.62f, 0.55f } };

  Game& G = *game;
  G.hint = -1;
  std::string log;
  char line[200];
  auto run = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      pump();
      G.control(1 / 60.f);
      G.frame(1 / 60.0);
    }
  };
  auto picture_ = [&](const std::wstring& name) {
    G.shot = docs + L"\\things_" + name + L".png";
    run(1);
  };
  auto placeOf = [&](int slot) {
    const auto B = ctx.read(G.beach.B[G.beach.b]);
    const float* b = &B[slot * 20];
    return Vec3{ b[0], b[1], b[2] };
  };
  auto say = [&](const wchar_t* what, bool good) {
    snprintf(line, sizeof line, "%-40ls %s\n", what, good ? "ok" : "FAILED");
    log += line;
  };

  // on dry sand behind the start, the sun from the side
  run(200);
  G.fly = true;
  const float fx = -std::sin(G.yaw), fz = -std::cos(G.yaw), rx = fz, rz = -fx;
  const Vec3 eye{ G.eye.x + fx * 2, G.eye.y, G.eye.z + fz * 2 };
  G.lookAt(eye, { eye.x + fx * 2, eye.y - 1.6f, eye.z + fz * 2 });
  run(20);
  const float ground = G.beach.stateAt(0)[1];
  auto spot = [&](float right, float ahead, float up) {
    return Vec3{ eye.x + fx * (2 + ahead) + rx * right, ground + up, eye.z + fz * (2 + ahead) + rz * right };
  };
  for (Thing& t : things) {
    G.put(t.type, spot(t.right, t.ahead, 0.30f));
    t.slot = G.slot;
    run(3);
  }
  run(200);

  for (const Thing& t : things) {
    const Vec3 c = placeOf(t.slot);
    const bool there = std::hypot(c.x - eye.x, c.z - eye.z) < 6 && std::fabs(c.y - ground) < 1;
    say(t.name, there);
    if (!there) continue;
    G.lookAt({ c.x - fx * t.away + rx * 0.3f * t.away, c.y + t.up, c.z - fz * t.away + rz * 0.3f * t.away }, c);
    run(20);
    G.lookAt(G.eye, placeOf(t.slot));  // the ground may have lifted the eye, and the thing may have rolled
    run(40);
    picture_(t.name);
  }
  G.lookAt({ eye.x + fx * 0.3f, ground + 1.0f, eye.z + fz * 0.3f }, spot(0, 0.2f, 0.05f));
  run(50);
  picture_(L"together");
  G.lookAt({ eye.x - fx * 3, ground + 1.6f, eye.z - fz * 3 }, spot(0, 0.2f, 0.05f));
  run(50);
  picture_(L"far");
  return log;
}
