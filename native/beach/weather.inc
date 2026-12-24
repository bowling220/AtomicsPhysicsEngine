// The weather: which kind comes next, lightning and thunder, and the numbers of it all for the card. Part of struct Game
// (game.h).

void Game::strike(float away, float side) {
  const float a = yaw + side;
  bolt[0] = std::sin(a);
  bolt[1] = std::cos(a);
  bolt[2] = float(rand() % 4000);
  bolt[3] = away;
  flashT = 0;
  claps.push_back({ beach.simTime + away / 343, std::clamp(1.15f - away / 5200, 0.2f, 1.f) });
}

void Game::weather(float dt) {
  const int want = std::clamp((int)set_[Settings::WEATHER], 0, 4);
  if (want) {
    kind = want;
    skyFor = 60;
  } else if (testing) kind = 1;
  else if ((skyFor -= dt) <= 0) {
    static const int next[5][3] = { { 1, 1, 1 }, { 2, 2, 2 }, { 1, 3, 3 }, { 2, 4, 2 }, { 3, 3, 2 } };
    kind = next[kind][rand() % 3];
    skyFor = kind == 1 ? any(150, 360) : any(70, 170);
  }
  const Sky& t = SKIES[kind];
  const float k = 1 - std::exp(-dt / 7);
  sky = { sky.cover + (t.cover - sky.cover) * k, sky.gloom + (t.gloom - sky.gloom) * k, sky.rain + (t.rain - sky.rain) * k,
          sky.wind + (t.wind - sky.wind) * k };
  if (sky.rain < 0.004f && t.rain == 0) sky.rain = 0;
  damp = std::clamp(damp + dt * (sky.rain > 0.05f ? 0.07f * sky.rain : -0.012f), 0.f,
                    std::max(damp, std::min(1.f, 0.35f + sky.rain)));
  blown += windy() * dt;
  saidSky -= dt;
  W.drift = W.drift + planet::D3{ 0.6, 0.35, 0.7 } * (dt * (4.5 + 0.9 * sky.wind * set_[Settings::WIND]) / planet::RPLANET);
  if (sky.gloom > 0.85f && set_.on(Settings::FLASHES) && high(1500, 3500) > 0 && !testing && (strikeIn -= dt) <= 0) {
    strikeIn = any(3, 14);
    strike(400 + 4800 * std::pow(any(0, 1), 1.4f), rand() % 3 ? any(-0.6f, 0.6f) : any(-3.1f, 3.1f));
  }
  flashT += dt;
  flash = flashT < 0.75f ? std::exp(-flashT * 9) + 0.8f * std::exp(-std::fabs(flashT - 0.16f) * 30) +
                               0.5f * std::exp(-std::fabs(flashT - 0.34f) * 24)
                         : 0;
  if (flashT >= 0.75f) bolt[3] = 0;
  for (size_t i = 0; i < claps.size();)
    if (claps[i].at <= beach.simTime) {
      if (!mute) sound.thunder = set_[Settings::VOLUME] * claps[i].power * high(1500, 6000);
      claps.erase(claps.begin() + i);
    } else i++;
}

void Game::skyNumbers(Globals& g) {
  // the way the clouds go, level with the ground
  g.wind[0] = 0.8f;
  g.wind[1] = 0.6f;
  {
    const planet::D3 d{ -0.6, -0.35, -0.7 };
    const float x = (float)planet::dot(d, W.chart.X), z = (float)planet::dot(d, W.chart.Z), l = std::max(1e-4f, std::hypot(x, z));
    g.wind[0] = x / l;
    g.wind[1] = z / l;
  }
  // in the cold land it snows most of the time, now more, now less
  g.wind[2] = windy();
  g.wind[3] = blown;
  const float low = high(1200, 1700);
  const float frost = !planet::body ? (float)planet::step(0.4, 0.7, planet::clime(under()).cold) : 0.f,
              flurry = frost * std::max(0.f, 0.22f + 0.30f * std::sin(blown * 0.006f));
  g.weather[0] = std::max(sky.rain, flurry) * low;
  g.weather[1] = sky.gloom * high(1500, 3500);
  g.weather[2] = !planet::body ? damp : 0;
  g.weather[3] = set_.on(Settings::FLASHES) ? flash * high(1500, 4000) : 0;
  if (planet::voxel()) {  // snow falls on Rime, ash on Ember
    const float y = eye.y + (float)W.datum, thin = float(1 - planet::step(900, 1500, y));
    g.weather[0] = thin * (planet::body == 2 ? 0.34f + 0.20f * std::sin(blown * 0.011f) : 0.22f);
    g.weather[1] = 0;
  }
  g.drift[0] = (float)W.drift.x;
  g.drift[1] = (float)W.drift.y;
  g.drift[2] = (float)W.drift.z;
  g.drift[3] = set_[Settings::RAINQ];
  memcpy(g.bolt, bolt, 16);
  if (!planet::body) {
    // without a moon to pull at it the sea comes to rest within half a minute, and it wakes again when the moon is put back
    const Lost& moon = lost[1];
    const float pull = !moon.on    ? 1.f
                       : moon.back ? std::clamp(1 - moon.age / 30, 0.f, 1.f)
                                   : std::clamp(1 - (moon.age - SPLIT - PULL_LATE) / 25, 0.f, 1.f);
    seaPull += (pull - seaPull) * 0.03f;
    if (moon.on && !moon.back && seaPull < 0.05f && !seaTold && !inSpace) tell("Without the moon the sea has come to rest.", 6);
    seaTold = moon.on && seaPull < 0.05f || seaTold && moon.on;
    g.sea[0] *= (0.75f + 0.05f * g.wind[2]) * seaPull * seaPull;
  }
}
