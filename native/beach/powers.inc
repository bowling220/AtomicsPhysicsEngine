  // The powers: what each of them is called, what it does when you use it, and everything that goes on afterwards. Part of struct Game (beachmap.cpp).
  // The card does the work (shaders/power.comp, powers.glsl, fx.frag); here is only what starts where, and when it ends.
  enum Kind { HOLE = 1, TORNADO, PULLED, FLOATS, FLIPPED, SHIELD, WHIRL, PARTING, GEYSER, VOLCANO, HILL, PIT, FLOOD, DRAIN, QUAKE, PUSH, FIREBALL = 20, SHELL, BEAM, BOLT, METEOR, MUSHROOM, SPARK };   // as in powers.glsl and fx.vert
  enum Power { CANBOMB, CRATEBOMB, CLUSTER, IMPLODE, NUKE, DEPTHS, AIRSTRIKE, ONEMETEOR, SHOWER, THUNDER, ORBITAL, LASER, CHISEL, HAMMER, CANNON, GROW, SHRINK, TRACTOR, SHOVE, BLACKHOLE, TWISTER, ZEROG, FLIPG, DOME, SHAKEN, RAISE, SINK, ERUPT, SPOUT, FLOODED, DRAINED, SPIN, PART, TSUNAMI, LEAP, ROCKETJUMP, FREEZE, SLOW, BLOWUP, PUTBACK, POWERS };
  struct PowerName { const char *group, *name, *what; }; static constexpr PowerName POWER[POWERS] = {
    { "Bombs", "Can bomb", "Throw a can that goes off after 2 seconds." }, { "Bombs", "Crate bomb", "Throw a crate that goes off after 5 seconds, twice as hard." }, { "Bombs", "Cluster bomb", "A ball that bursts into eight smaller blasts." }, { "Bombs", "Implosion", "Pulls everything together, then blows it apart." }, { "Bombs", "Nuke", "A crater 20 m wide. Stand well back." }, { "Bombs", "Depth charge", "Throw it in the water: it goes off on the bottom." },
    { "From above", "Air strike", "Nine bombs in a row, away from you." }, { "From above", "Meteor", "One burning rock, where you look." }, { "From above", "Meteor shower", "Sixteen of them in ten seconds." }, { "From above", "Lightning", "A stroke where you look." }, { "From above", "Orbital beam", "A beam from orbit that bores into the ground." },
    { "Hands", "Laser eyes", "Hold: burns lines into rock and ground. L works at any time. Wheel: width." }, { "Hands", "Chisel", "Hold: cuts into rock and ground within reach. Wheel: width." }, { "Hands", "Hammer", "Breaks rocks and crates into pieces you can pick up." }, { "Hands", "Rock cannon", "Hold: a stream of fast rocks." }, { "Hands", "Grow ray", "Hold on a rock, crate, ball or can." }, { "Hands", "Shrink ray", "Hold on a rock, crate, ball or can." }, { "Hands", "Tractor beam", "Hold: loose things come and hang in front of you." }, { "Hands", "Force push", "Knocks everything in front of you away." },
    { "Fields", "Black hole", "Swallows sand, water and things for 14 seconds." }, { "Fields", "Tornado", "Wanders off and takes loose things along." }, { "Fields", "Zero gravity", "A bubble where nothing weighs anything." }, { "Fields", "Flip gravity", "A bubble where things fall up." }, { "Fields", "Shield dome", "Keeps rocks, sand and water away from you." },
    { "Ground", "Earthquake", "Shakes the ground for 8 seconds." }, { "Ground", "Raise hill", "Pushes the ground up where you look." }, { "Ground", "Sinkhole", "Lets the ground fall in where you look." }, { "Ground", "Volcano", "Grows a cone and throws hot rock for 30 seconds." }, { "Ground", "Geyser", "Water shoots up where you look." },
    { "Water", "Flood", "Pours water over the place you look at." }, { "Water", "Drain", "Takes the water away where you look." }, { "Water", "Whirlpool", "Look at the water." }, { "Water", "Part the sea", "Opens a way through the water in front of you." }, { "Water", "Giant wave", "The same wave as in the Showcase." },
    { "You, time", "Super jump", "About 10 m high on the planet." }, { "You, time", "Rocket jump", "A blast under your feet." }, { "You, time", "Freeze time", "Stops everything but you. Use it again to go on." }, { "You, time", "Slow motion", "One fifth of the speed. Use it again to go back." },
    { "Sky", "Blow up", "The moon, or the planet when you are on the moon. Look at it. J does the same." }, { "Sky", "Put it back", "Runs the explosion backwards." } };

  struct Effect { int kind; Vec3 p; float R, S, age, life; Vec3 c, v; float seed, blow; }; std::vector<Effect> fx;   // c: a direction or far end. v: metres per second. blow: how hard it blows up at its end (meteors)
  struct Fuse { int slot, what; double at; float strength; }; std::vector<Fuse> fuses;
  int power = LASER; bool using_ = false, etching = false, frozen = false, cutOnce = false, tractor = false, rayOn = false, bubble = false, bubbled = false;
  float slowTo = 1, etchMode = 0, deed[4] = {}, shotIn = 0, toldFor = 0, shakeFor = 0, rumble = 0, picked = 0, floatIn = 0; char told[140] = {}; Effect ray{};   // deed: Globals::act
  void tell(const char* s, float t = 4) { snprintf(told, sizeof told, "%s", s); toldFor = t; }
  float timeRate() const { return frozen ? 0.f : speedOfTime * slowTo; }
  void start(int kind, Vec3 p, float R, float S, float life, Vec3 c = {}, Vec3 v = {}, float blow = 0, float wait = 0) { if (fx.size() >= 60) fx.erase(fx.begin()); fx.push_back({ kind, p, R, S, -wait, life, c, v, any(0, 1), blow }); }
  void later(Job j) { jobs.insert(std::upper_bound(jobs.begin(), jobs.end(), j, [](const Job& a, const Job& b) { return a.at < b.at; }), j); }
  void blastAfter(float wait, Vec3 p, float strength) { later({ beach.simTime + wait, 0, strength, p, {}, false }); }
  void jerk(float k) { jolt = std::min(1.5f, jolt + k * set_[Settings::SHAKE]); }
  float loud() const { return mute ? 0.f : set_[Settings::VOLUME]; }
  float groundAt(float x, float z) const { return float(std::max(planet::height(W.chart.dir(x, z)), planet::body ? -1e9 : 0.0) - W.datum); }
  bool playable() const { return beach.live() && (!onPlanet() || beach.liveFrames > 4); }
  // the place in the window that you point at, else one on the ground in front of you
  Vec3 spot(float ahead = 9, float most = 18) const {
    const float* s = beach.stateAt(18); if (s[3] > 0.5f && std::hypot(s[0] - eye.x, s[2] - eye.z) < most) return { s[0], s[1], s[2] };
    if (bubble) return add(eye, fwd(), ahead); const float x = eye.x + std::sin(yaw) * ahead, z = eye.z + std::cos(yaw) * ahead; return { x, groundAt(x, z), z };
  }
  // what you see of a blast, and the trees it takes
  void blastSeen(Vec3 p, float s) {
    const float R = 1.15f * std::pow(s, 0.6f); fellTrees(p, R); if (s < 0.45f) return;
    if (s < 8) start(FIREBALL, { p.x, p.y + 0.3f * R, p.z }, 0.9f * R, s, 1.1f + 0.35f * R); else { start(MUSHROOM, p, 1.5f * R, s, 13); start(FIREBALL, { p.x, p.y + 0.4f * R, p.z }, 1.3f * R, s, 2.6f); flashT = 0; }
    if (s > 0.8f) start(SHELL, { p.x, p.y + 0.3f, p.z }, 0.6f * R, 1, 0.35f + 0.05f * R);
  }
  void fellTrees(Vec3 p, float R) {
    if (planet::body || R < 0.9f) return; const planet::D3 n = W.chart.dir(p.x, p.z); const double r = 1.7 * R / planet::R;
    for (auto& t : W.wood.t) if (t.kind >= 0) { const planet::D3 d = t.n - n; if (planet::dot(d, d) < r * r) { t.kind = -1; W.wood.dirty = true; } }
  }
  void meteor(Vec3 to, float strength, float R, float wait, Vec3 from = { 30, 62, 22 }) { const float l = std::sqrt(from.x * from.x + from.y * from.y + from.z * from.z), T = std::max(0.2f, l / 48); start(METEOR, add(to, from), R, strength, T, {}, { -from.x / T, -from.y / T, -from.z / T }, strength, wait); }
  void bomb(int type, float size, float speed, int what, float after, float strength) { if (spawn[3] != 0) return; toss(type, size, speed); fuses.push_back({ slot, what, beach.simTime + after, strength }); }
  void poured_() { if (onPlanet() && planet::body) beach.wetMoon = true; }

  // ---- a sandbox far out in space: a small piece of the world is opened round you, without ground and without weight
  double bubbleAt = 0;
  void openBubble() { if (bubble || !deep() || beach.live()) return; bubble = true; bubbleAt = eye.y + W.datum; vel = {}; tell("You float. The sandbox works here: RMB makes a ball of your material, R B C V X Z throw things. F flies on.", 9); }

  // ---- the other body blown up. Each remembers when; its picture is worked out from that in sky.frag
  struct Lost { bool on = false, back = false; float age = 0, seed = 0; int said = 0; }; Lost lost[2]; static constexpr float SPLIT = 1.6f; static constexpr int FALLING = 5; float skyFlash = 0; double arrives = -1;
  bool gone() const { return lost[1 - planet::body].on; }
  float offTarget() const { const planet::D3 o = other(); const Frame3 q = frame3(); const double l = std::sqrt(planet::dot(o, o)); return float(std::acos(std::clamp(planet::dot(o, q.F) / l, -1.0, 1.0)) - std::asin(std::min(1.0, (planet::body ? planet::RPLANET : planet::RMOON) / l))); }
  void blowUp() {
    const char* n = planet::body ? "planet" : "moon"; char t[140]; Lost& l = lost[1 - planet::body]; if (l.on) { snprintf(t, sizeof t, "The %s is in pieces already. The power \"Put it back\" mends it.", n); tell(t); return; }
    const planet::D3 o = other(); const bool low = planet::dot(planet::unit(o), under()) < 0.02 && !inSpace; if (low || offTarget() > 0.21f) { if (low) snprintf(t, sizeof t, "The %s is below the horizon. [ and ] change the time of day.", n); else snprintf(t, sizeof t, "Look at the %s first.", n); tell(t); return; }
    l = { true, false, 0.001f, any(0.05f, 0.95f), 0 }; snprintf(t, sizeof t, "The %s is coming apart. Its pieces are on their way to you.", n); tell(t, 6); sound.boom = 0.5f * loud();
  }
  void debris(Lost& l, float dt) {
    const float was = l.age; if (l.back) { l.age = std::min(l.age, 30.f) - 5 * dt; if (l.age <= 0) l = {}; return; } l.age += dt; const float a = l.age; auto at = [&](float t) { return was < t && a >= t; }; const bool ground = playable() && !bubble;
    if (at(SPLIT)) { skyFlash = 5; jerk(0.5f); sound.boom = loud(); }
    if (at(6)) {
      sound.thunder = loud(); sound.boom = loud(); rumble = 2.2f; jerk(1); if (ground) {
        tell("The shock wave", 3); const planet::D3 o = planet::unit(other()), n = under(); planet::D3 cx, cz; W.chart.axes(n, cx, cz); const float x = -(float)planet::dot(o, cx), z = -(float)planet::dot(o, cz), h = std::max(0.2f, std::hypot(x, z)); const Vec3 f{ x / h, 0, z / h };
        start(PUSH, add(eye, f, -14), 46, 34, 0.5f, f); start(QUAKE, { eye.x, groundAt(eye.x, eye.z), eye.z }, 19, 5, 3); for (int i = 0; i < 6; i++) start(SHELL, add(eye, f, -16.f + 4 * i), 4, 1, 0.8f, {}, {}, 0, 0.08f * i);
      }
    }
    for (int i = 0; i < FALLING; i++) if (at(22.f + 5 * i)) { skyFlash = 3.2f - 0.3f * i; rumble = 2.5f; arrives = beach.simTime + 2.5; jerk(0.5f); }   // a great piece comes down behind the horizon
    if (ground && a > 10 && a < 46) if (const int n = int((a - 10) / 1.5f); n >= l.said) {
      l.said = n + 1; const float an = any(0, 6.283f), d = any(6, 15), x = eye.x + d * std::cos(an), z = eye.z + d * std::sin(an); const bool big = n == 9 || n == 17;
      meteor({ x, groundAt(x, z), z }, big ? 9.f : any(0.6f, 2.4f), big ? 1.6f : any(0.2f, 0.6f), 0, { any(-40, 40), 60, any(-40, 40) });
    }
  }

  // ---- using one. press: the key has just gone down
  void use(int P, bool press, float dt) {
    if (!onPlanet()) { if (press) tell("The powers work on the planet and its moon."); return; }
    switch (P) {                       // these work anywhere
    case BLOWUP: if (press) blowUp(); return;
    case PUTBACK: if (!press) return; if (gone()) { lost[1 - planet::body].back = true; tell("Time runs backwards out there.", 3); } else tell("Nothing is broken up there."); return;
    case FREEZE: if (press) { frozen = !frozen; tell(frozen ? "Time stands still" : "Time goes on", 2); } return;
    case SLOW: if (press) { slowTo = slowTo < 1 ? 1.f : 0.2f; tell(slowTo < 1 ? "Slow motion" : "Normal speed", 2); } return;
    case LEAP: if (!press) return; if (fly) tell("Land first (F)."); else { airborne = true; jump = 14 * std::sqrt(std::max(0.2f, grav() / 9.81f)); } return;
    case LASER: etchMode = 2; return; }
    if (!playable()) { if (press) { openBubble(); if (!bubble && !beach.live()) tell("Come down to the ground first."); } return; }
    const Vec3 d = fwd(), flat{ std::sin(yaw), 0, std::cos(yaw) }; const float* hit = beach.stateAt(18);
    if (bubble && (P >= SHAKEN && P <= TSUNAMI || P == AIRSTRIKE || P == ROCKETJUMP || P == NUKE)) { if (press) tell("That one needs ground under it."); return; }
    switch (P) {                       // these work for as long as you hold the key
    case CHISEL: etchMode = 1; return;
    case CANNON: if ((shotIn -= dt) <= 0 && spawn[3] == 0) { shotIn = 0.11f; toss(1, any(0.09f, 0.14f), 26 / std::max(0.2f, set_[Settings::THROW])); } return;
    case GROW: case SHRINK: deed[0] = P == GROW ? 2.f : 3.f; deed[1] = dt; ray = { BEAM, add(add(eye, right(), 0.16f), { 0, -0.2f, 0 }), 0.012f, 1, 0.5f, 1, hit[3] > 0.5f ? Vec3{ hit[0], hit[1], hit[2] } : add(eye, d, 40), {}, 0.5f, 0 }; rayOn = true; return;
    case TRACTOR: tractor = true; return; }
    if (!press) return; Vec3 p = spot();
    switch (P) {
    case CANBOMB: bomb(has(4) ? 4 : 2, sizes[4], 9, 0, 2, 1.1f); break;
    case CRATEBOMB: bomb(3, 0.2f, 7, 0, 5, 2.4f); break;
    case CLUSTER: bomb(2, 0.16f, 11, 1, 1.8f, 1); break;
    case DEPTHS: bomb(1, 0.16f, 8, 0, 3, 2.2f); break;
    case IMPLODE: start(HOLE, { p.x, p.y + 1.1f, p.z }, 0.7f, 420, 1.3f); blastAfter(1.35f, { p.x, p.y + 0.2f, p.z }, 2.6f); break;
    case NUKE: p = spot(15, 17); if (std::hypot(p.x - eye.x, p.z - eye.z) < 12) { p = { eye.x + flat.x * 14, 0, eye.z + flat.z * 14 }; p.y = groundAt(p.x, p.z); } meteor(p, 36, 0.35f, 0, { -flat.x * 4, 70, -flat.z * 4 }); tell("Incoming", 2); break;
    case AIRSTRIKE: for (int i = 0; i < 9; i++) { const float k = 1.6f * i, x = p.x + flat.x * k, z = p.z + flat.z * k; meteor({ x, i ? groundAt(x, z) : p.y, z }, 1.3f, 0.14f, 0.16f * i, { -flat.x * 14, 48, -flat.z * 14 }); } break;
    case ONEMETEOR: meteor(p, 3.2f, 0.7f, 0); break;
    case SHOWER: for (int i = 0; i < 16; i++) { const float a = any(0, 6.283f), r = 9 * std::sqrt(any(0, 1)), x = p.x + r * std::cos(a), z = p.z + r * std::sin(a); meteor({ x, bubble ? p.y : groundAt(x, z), z }, any(0.6f, 2), any(0.18f, 0.5f), 0.6f * i + any(0, 0.3f)); } break;
    case THUNDER: start(BOLT, add(p, { any(-9, 9), 60, any(-9, 9) }), 5, 1, 0.45f, p); flashT = 0; sound.thunder = loud(); blastAfter(0.02f, p, 0.9f); break;
    case ORBITAL: start(BEAM, add(p, { 0, 90, 0 }), 0.35f, 1, 2.8f, { p.x, p.y - 4, p.z }); for (int i = 0; i < 8; i++) blastAfter(0.25f + 0.3f * i, { p.x, p.y - 0.35f * i, p.z }, 1.1f); break;
    case HAMMER: deed[0] = 1; deed[1] = 4; (hit[3] > 2.5f && beach.stateAt(22)[0] < 4.6f ? sound.rock : sound.thud) = 0.8f * loud(); jerk(0.1f); break;
    case SHOVE: start(PUSH, add(eye, d, -0.5f), 13, 190, 0.22f, d); for (int i = 0; i < 2; i++) start(SHELL, add(eye, d, 2.2f + 2 * i), 0.5f, 1, 0.45f, {}, { d.x * 9, d.y * 9, d.z * 9 }, 0, 0.08f * i); sound.boom = 0.25f * loud(); break;
    case BLACKHOLE: start(HOLE, add(p, { 0, bubble ? 0.f : 2, 0 }), 1.1f, 170, 14); break;
    case TWISTER: start(TORNADO, p, 5, 17, 25, {}, { flat.x * 0.8f, 0, flat.z * 0.8f }); break;
    case ZEROG: start(FLOATS, p, 6, 1, 25); break;
    case FLIPG: start(FLIPPED, p, 5, 1, 9); break;
    case DOME: start(SHIELD, { eye.x, eye.y - (bubble ? 0.f : 1.4f), eye.z }, 3.6f, 1, 30); break;
    case SHAKEN: start(QUAKE, { eye.x, groundAt(eye.x, eye.z), eye.z }, 19, 9, 8); shakeFor = 8; break;
    case RAISE: start(HILL, p, 3.6f, 1.2f, 2.5f); break;
    case SINK: start(PIT, p, 3.2f, 1.6f, 2.5f); break;
    case ERUPT: start(VOLCANO, p, 4.5f, 11, 30); cutOnce = true; break;
    case SPOUT: start(GEYSER, p, 1.2f, 15, 14); poured_(); break;
    case FLOODED: start(FLOOD, p, 6, 0.16f, 8); poured_(); break;
    case DRAINED: start(DRAIN, p, 7, 0.5f, 10); break;
    case SPIN: if (beach.stateAt(9)[3] > 0 || hit[3] == 2) start(WHIRL, p, 6, 5, 25); else tell("Look at the water."); break;
    case PART: start(PARTING, { eye.x, p.y, eye.z }, 19, 1.7f, 40, flat); break;
    case TSUNAMI: if (planet::body) tell("There is no sea on the moon."); else show(TIDE); break;
    case ROCKETJUMP: if (fly) { tell("Land first (F)."); break; } blastAfter(0, { eye.x, eye.y - 1.6f, eye.z }, 0.8f); airborne = true; jump = 11.5f * std::sqrt(std::max(0.2f, grav() / 9.81f)); break; }
  }
  // once a frame: keys, fuses, and everything that flies or burns out
  void powers(float dt) {
    etchMode = 0; tractor = rayOn = false; deed[0] = 0; toldFor -= dt; picked -= dt; skyFlash *= std::exp(-1.6f * dt); rumble -= dt; const float t = std::min(dt, 0.05f) * timeRate();
    if (!editing && !menuOpen) {
      if (onPlanet()) { if (in.hit['O']) { power = (power + 1) % POWERS; picked = 6; } if (in.hit['I']) { power = (power + POWERS - 1) % POWERS; picked = 6; } if (in.hit['J']) use(BLOWUP, true, dt); }
      const bool down = in.use || in.key['Y']; if (down) use(power, !using_, dt); using_ = down && !(bubble && !playable()); if (onPlanet() && in.key['L']) use(LASER, false, dt);
    } else using_ = false;
    if (!onPlanet()) return; if (etchMode > 0 && playable()) cutOnce = true;
    if (gone()) debris(lost[1 - planet::body], t); if (arrives > 0 && beach.simTime >= arrives) { arrives = -1; sound.boom = loud(); jerk(0.6f); }
    if (rumble > 0) jolt = std::max(jolt, 0.22f * set_[Settings::SHAKE]); if ((shakeFor -= t) > 0 && t > 0) { jolt = std::max(jolt, 0.35f * set_[Settings::SHAKE]); if (rand() % 22 == 0) sound.boom = 0.35f * loud(); }
    if (!playable()) return;
    for (size_t i = 0; i < fuses.size(); i++) if (beach.simTime >= fuses[i].at) {   // one a frame
      const Fuse f = fuses[i]; const float* b = beach.stateAt(32 + f.slot); fuses.erase(fuses.begin() + i); if (b[3] < 0.5f) break; const Vec3 p{ b[0], b[1], b[2] }; deed[0] = 6; deed[2] = (float)f.slot; blastAfter(0, p, f.strength);
      if (f.what == 1) for (int k = 0; k < 8; k++) { const float a = k * 0.785f + any(-0.3f, 0.3f), r = any(2, 4.5f), x = p.x + r * std::cos(a), z = p.z + r * std::sin(a); meteor({ x, bubble ? p.y : groundAt(x, z), z }, any(0.6f, 1), 0.09f, 0.1f + 0.07f * k, { p.x - x, 5, p.z - z }); }
      break;
    }
    std::vector<Effect> done, more; for (Effect& e : fx) { e.age += t; if (e.age < 0) continue; if (e.kind == VOLCANO && e.age > 0.8f && e.age < e.life - 1.5f && (e.seed -= t) < 0) { e.seed = any(0.25f, 0.6f); more.push_back(e); } if (e.kind == TORNADO) { e.v.x += any(-1, 1) * 2.2f * t; e.v.z += any(-1, 1) * 2.2f * t; } e.p = add(e.p, e.v, t); if (e.age >= e.life && e.blow > 0) done.push_back(e); }
    fx.erase(std::remove_if(fx.begin(), fx.end(), [](const Effect& e) { return e.age >= e.life; }), fx.end()); for (auto& e : done) blastAfter(0, e.p, e.blow);
    for (auto& e : more) {              // a volcano throws fire and rocks
      const float up = groundAt(e.p.x, e.p.z) + std::min(0.09f * e.age, 2.6f), a = any(0, 6.283f); start(FIREBALL, { e.p.x, std::max(e.p.y, up), e.p.z }, any(0.9f, 1.6f), 1, any(0.9f, 1.5f), {}, { 0, 3.5f, 0 });
      later({ beach.simTime, 1, any(0.07f, 0.2f), { e.p.x, std::max(e.p.y, up) + 1, e.p.z }, { 4 * std::cos(a), any(8, 13), 4 * std::sin(a) }, false });
    }
  }
  // ---- for the card: those that act first, then what is only seen
  void powerNumbers(Globals& g, float dt) {
    std::vector<Effect> list; const Vec3 d = fwd(), r = right(), u = cross(r, d); const float* s = beach.stateAt(18); if (playable()) {
      for (int acting = 1; acting >= 0; acting--) { for (auto& e : fx) if (e.age >= 0 && (e.kind < FIREBALL) == (acting == 1) && list.size() < 16) list.push_back(e); if (acting && tractor) list.push_back({ PULLED, add(eye, d, 4.2f), 13, 1, 1, 2, {}, {}, 0, 0 }); if (acting) g.powN[0] = (float)list.size(); }
      for (auto& f : fuses) { const float* b = beach.stateAt(32 + f.slot); if (b[3] > 0.5f && list.size() < 21) list.push_back({ SPARK, { b[0], b[1] + 0.12f, b[2] }, 0.22f, 1, 1, 2, {}, {}, 0, 0 }); } if (rayOn) list.push_back(ray);
    }
    if (etchMode == 2) { const float far_ = playable() && s[3] > 0.5f ? std::hypot(s[0] - eye.x, std::hypot(s[1] - eye.y, s[2] - eye.z)) : 120.f; for (int k = -1; k < 2; k += 2) list.push_back({ BEAM, add(add(add(eye, r, 0.07f * k), u, -0.055f), d, 0.1f), 0.008f, 0, 0.5f, 1, add(eye, d, far_), {}, 0, 0 }); }
    g.powN[1] = (float)std::min<size_t>(24, list.size()); g.powN[2] = dt; g.powN[3] = cutOnce;
    for (size_t i = 0; i < list.size() && i < 24; i++) {
      const Effect& e = list[i]; float *A = g.powA[i], *B = g.powB[i], *C = g.powC[i]; A[0] = e.p.x; A[1] = e.p.y; A[2] = e.p.z; A[3] = (float)e.kind; B[0] = e.R; B[1] = e.S; B[2] = e.age; B[3] = e.life;
      Vec3 c = e.c; if (e.kind == METEOR) c = add(e.p, e.v, -std::min(14 * e.R + 2, 12.f) / std::max(0.1f, std::sqrt(e.v.x * e.v.x + e.v.y * e.v.y + e.v.z * e.v.z))); C[0] = c.x; C[1] = c.y; C[2] = c.z; C[3] = e.seed;
    }
    const float k = brush / 0.35f; g.etch[0] = etchMode; g.etch[1] = std::clamp((etchMode == 2 ? 0.017f : 0.022f) * k, 0.011f, 0.10f); g.etch[2] = etchMode == 2 ? 0.026f : 0.036f; g.etch[3] = etchMode > 0 && etching; etching = etchMode > 0 && playable(); memcpy(g.act, deed, 16); deed[0] = 0;
    const Lost& l = lost[1 - planet::body]; g.gone[0] = onPlanet() && l.on ? std::max(l.age, 0.001f) : 0; g.gone[1] = l.seed; g.gone[2] = onPlanet() ? skyFlash : 0;
  }
  // ---- the page of the Esc menu (Tab opens it), and what the screen says about powers
  void powerPage() {
    if (!onPlanet()) { ui.label("The powers work on the planet and its moon."); return; }
    const int bw = 100; auto row = [&] { ui.cx = ui.cx0(); ui.cy += ui.lineH + 8; }; const char* group = ""; for (int i = 0; i < POWERS; i++) {
      if (strcmp(group, POWER[i].group)) { if (i) row(); group = POWER[i].group; ui.cx = ui.cx0(); ui.text((float)ui.cx, ui.cy + 4.f, group, 0.62f, 0.78f, 0.84f); ui.cx = ui.cx0() + 84; } else if (ui.cx + bw > ui.cx0() + ui.cw) { row(); ui.cx = ui.cx0() + 84; }
      if (ui.button(POWER[i].name, i == power, bw)) { power = i; picked = 6; setMenu(false); return; }
    }
    row(); ui.cy += 4; ui.label(POWER[power].what); ui.label("Click one to take it. Y or the middle mouse button uses it. O and I: next and last."); ui.label("L: laser eyes   J: blow up what is in the sky   Tab: this list");
  }
  void powerPanels(int w, int h) {
    if (toldFor > 0) { const float x = (w - ui.textW(told)) / 2.f, y = h * 0.16f; ui.chip(x - 10, y - 5, ui.textW(told) + 20.f, ui.lineH + 10.f, 0.75f); ui.text(x, y, told, 1, 1, 1, std::clamp(toldFor * 2, 0.f, 1.f)); }
    if (!onPlanet()) return; char t[260]; if (picked > 0) snprintf(t, sizeof t, "%s: %s   Y = use   O / I = other   Tab = list", POWER[power].name, POWER[power].what); else snprintf(t, sizeof t, "Y  %s%s", POWER[power].name, frozen ? "   time stands still" : slowTo < 1 ? "   slow motion" : "");
    const float x = w - ui.textW(t) - 20.f, y = h - ui.lineH - 12.f - (picked > 0 && hint > 0 ? ui.lineH + 10.f : 0.f); ui.chip(x, y, ui.textW(t) + 14.f, ui.lineH + 8.f, 0.6f); ui.text(x + 7, y + 4, t, 0.9f, 0.96f, 1);
  }
