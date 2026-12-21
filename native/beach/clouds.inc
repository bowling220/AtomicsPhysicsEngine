// The clouds that you take hold of and move. The card draws them (shaders/). Part of struct Game (game.h).

void Game::cloudNumbers(Globals& g) {
  const float q = set_[Settings::CLOUDQ], part = q < 36 ? 5.f : q < 70 ? 4.f : q < 110 ? 3.f : 2.5f;
  float w = std::ceil(ctx.size.width / part), h = std::ceil(ctx.size.height / part);
  if (const float k = w * h / 520000; k > 1) {
    w = std::floor(w / std::sqrt(k));
    h = std::floor(h / std::sqrt(k));
  }
  const float a = (float)(eye.y + W.datum),
              show = !planet::body && set_.on(Settings::CLOUDS)
                         ? std::clamp((a - 440) / 120, 0.f, 1.f) * std::clamp((13500 - a) / 2500, 0.f, 1.f)
                         : 0;
  cloudOdd ^= 1;
  g.opt[8][0] = w;
  g.opt[8][1] = h;
  g.opt[9][0] = show;
  g.opt[9][1] = (float)cloudOdd;
  g.opt[9][2] = (float)moved.size();
  g.opt[9][3] = cloudHeld >= 0;
  for (size_t i = 0; i < moved.size(); i++) {
    const planet::D3 o = W.chart.N + wind(), f = moved[i].from - o, t = moved[i].to - o;
    const float A[4] = { (float)f.x, (float)f.y, (float)f.z, (float)moved[i].r },
                B[4] = { (float)t.x, (float)t.y, (float)t.z, 0 };
    memcpy(g.cloudA[i], A, 16);
    memcpy(g.cloudB[i], B, 16);
  }
}

// the place among the clouds that the mouse points at
bool Game::cloudAt(planet::D3& q) const {
  if (planet::body) return false;
  const double H = eye.y + W.datum, O = planet::R + H, C = planet::R + 1850, b = aim[1] * O, c = O * O - C * C, d = b * b - c;
  double t = 1200;
  if (H < 1500) {
    if (aim[1] < 0.03) return false;
    t = -b + std::sqrt(d);
  } else if (H > 2400) {
    if (d < 0 || b > 0) return false;
    t = -b - std::sqrt(d);
  }
  if (t > 40000) return false;
  const planet::D3 n = under();
  planet::D3 cx, cz;
  W.chart.axes(n, cx, cz);
  q = planet::unit(n * (O + aim[1] * t) + cx * (aim[0] * t) + cz * (aim[2] * t)) + wind();
  return true;
}

double Game::cloudCover(planet::D3 q, double cover) {
  double n = 0.5 + 0.42 * planet::noise(15, q), a = 0.36;
  for (int i = 1; i < 4; i++) {
    n += planet::noise(15 + i, q) * a;
    a *= 0.52;
  }
  return n + 0.35 * cover;
}

bool Game::grabCloud() {
  planet::D3 q;
  if (!cloudAt(q)) return false;
  auto gap = [&](planet::D3 a) {
    const planet::D3 d = a - q;
    return std::sqrt(planet::dot(d, d)) * planet::R;
  };
  for (int i = (int)moved.size() - 1; i >= 0; i--)
    if (gap(moved[i].to) < moved[i].r) {
      cloudHeld = i;
      cloudOff = moved[i].to - q;
      return true;
    }
  if (cloudCover(q, cover()) < 0.62) return false;
  if (moved.size() >= 8) moved.erase(moved.begin());
  moved.push_back({ q, q, cloudWide });
  cloudHeld = (int)moved.size() - 1;
  cloudOff = {};
  return true;
}

void Game::dragCloud() {
  if (!ui.mDown || cloudHeld >= (int)moved.size()) {
    cloudHeld = -1;
    return;
  }
  planet::D3 q;
  if (cloudAt(q)) moved[cloudHeld].to = planet::unit(q + cloudOff - wind()) + wind();
  if (ui.wheel) cloudWide = moved[cloudHeld].r = std::clamp(moved[cloudHeld].r * std::pow(1.12, ui.wheel), 250.0, 4000.0);
}
