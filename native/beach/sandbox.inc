// The live engine bridge for the headless sandbox module (native/sandbox). Part of struct Game (game.h).
// The sandbox keeps inventory stacks and sparse bulk records in full double planet anchors (direction plus height over
// sea). This bridge targets with the GPU hit result (stateAt(0)), falls back to the PR 2 CPU raycast, and turns an edit
// record into the existing terrain brush and paint values (or a body spawn) so interact.comp k = 1 does the change and
// the existing wake and touched rules apply. No shader or physics solver is rewritten.

void Game::sandboxInit() {
  sandboxReady = true;
  sandboxChart = W.chart.id;
  static const char* paths[] = { "native/sandbox/recipes.txt", "sandbox/recipes.txt", "../sandbox/recipes.txt",
                                 "../../sandbox/recipes.txt" };
  std::string err;
  for (const char* p : paths) {
    if (sandboxRecipes.loadFromFile(p, &err)) return;
  }
  // Same recipes as native/sandbox/recipes.txt, for a start where the working folder has no recipe file.
  sandboxRecipes.loadFromText(
      "gravel_from_stone: 1 stone_shard -> 2 gravel\n"
      "sand_from_gravel: 2 gravel -> 3 sand\n"
      "dirt_mix: 1 sand + 1 gravel -> 2 dirt\n");
}

void Game::sandboxChartChanged() {
  // Records already keep full double planet anchors, so they stay valid. Drop the one-frame pending edit and note the
  // new chart; the next target and edit use the new chart through W.chart.
  sandboxChart = W.chart.id;
  sandboxPending = sandbox::EngineEdit{};
}

void Game::sandboxLocal(const sandbox::PlanetAnchor& a, float out[3]) const {
  const planet::D3 n{ a.nx, a.ny, a.nz };
  double x = 0, z = 0;
  W.chart.at(n, x, z);
  out[0] = (float)x;
  out[1] = (float)(a.height - W.datum);
  out[2] = (float)z;
}

bool Game::sandboxTarget(const sandbox::AnalyticAdapter& world, sandbox::RayHit& out) const {
  out = sandbox::RayHit{};
  const planet::D3 up = W.chart.dir(eye.x, eye.z);
  const sandbox::PlanetAnchor origin{ up.x, up.y, up.z, eye.y + W.datum };

  // Prefer the GPU hit result from stateAt(0): local chart x, height over sea relative to the datum, z.
  const float* s = beach.stateAt(0);
  if (beach.live() && s[3] > 0.5f && std::isfinite(s[0]) && std::isfinite(s[1]) && std::isfinite(s[2])) {
    sandbox::PlanetAnchor a;
    const planet::D3 n = W.chart.dir(s[0], s[2]);
    a.nx = n.x;
    a.ny = n.y;
    a.nz = n.z;
    a.height = s[1] + W.datum;
    out.hit = true;
    out.anchor = a;
    const double r = world.radius() + a.height;
    out.point[0] = a.nx * r;
    out.point[1] = a.ny * r;
    out.point[2] = a.nz * r;
    out.normal[0] = a.nx;
    out.normal[1] = a.ny;
    out.normal[2] = a.nz;
    double ox = 0, oy = 0, oz = 0;
    world.planetPoint(origin, ox, oy, oz);
    const double dx = out.point[0] - ox, dy = out.point[1] - oy, dz = out.point[2] - oz;
    out.distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    for (int i = 0; i < 3; i++) out.adjacent[i] = out.point[i] + out.normal[i] * sandbox::AdjacentStep;
    return true;
  }

  // Fallback: the PR 2 CPU raycast against the analytic ground.
  planet::D3 cx, cz;
  W.chart.axes(up, cx, cz);
  const Vec3 f = fwd();
  const double dir[3] = { cx.x * f.x + up.x * f.y + cz.x * f.z, cx.y * f.x + up.y * f.y + cz.y * f.z,
                          cx.z * f.x + up.z * f.y + cz.z * f.z };
  out = sandbox::raycastGround(world, origin, dir, 32.0);
  return out.hit;
}

void Game::sandboxControl(float dt) {
  if (!sandboxReady) sandboxInit();
  if (menuOpen || editing || dive.on) {
    sandboxPrevL = in.left;
    sandboxPrevR = in.right;
    return;
  }
  if (in.hit[VK_F2]) {
    sandboxOn = !sandboxOn;
    clickHold = false;
    prevL = prevR = in.left = in.right = false;
    sandboxPrevL = false;
    sandboxPrevR = false;
    tell(sandboxOn ? "Sandbox on. LMB harvests, RMB places, F3 picks a slot, F4 crafts." : "Sandbox off.", 4);
  }
  if (!sandboxOn) {
    sandboxPrevL = in.left;
    sandboxPrevR = in.right;
    return;
  }
  if (in.hit[VK_F3]) {
    sandboxInv.select((sandboxInv.selected() + 1) % sandbox::HotbarSlots);
    const sandbox::ItemStack& s = sandboxInv.selectedStack();
    char msg[96];
    snprintf(msg, sizeof msg, "Sandbox slot %d: %s x%u", sandboxInv.selected() + 1,
             sandbox::materialName(s.material), (unsigned)s.count);
    tell(msg, 2.5f);
  }
  if (in.hit[VK_F4]) {
    bool made = false;
    for (const sandbox::Recipe& r : sandboxRecipes.all()) {
      if (!sandboxRecipes.canCraft(r.id, sandboxInv)) continue;
      const sandbox::CraftResult c = sandboxRecipes.craft(r.id, sandboxInv);
      if (c.ok) {
        char msg[96];
        snprintf(msg, sizeof msg, "Crafted %s.", r.id.c_str());
        tell(msg, 2.5f);
      }
      made = true;
      break;
    }
    if (!made) tell("No recipe has its materials in the inventory.", 2.5f);
  }
  const bool pressL = in.left && !sandboxPrevL;
  const bool pressR = in.right && !sandboxPrevR;
  sandboxPrevL = in.left;
  sandboxPrevR = in.right;
  if (pressL) sandboxHarvest();
  if (pressR) sandboxPlace();
  in.left = in.right = false;  // sandbox clicks do not also pick up, throw or dig
  (void)dt;
}

bool Game::sandboxHarvest() {
  sandbox::AnalyticAdapter world(planet::body);
  sandbox::RayHit hit;
  if (!sandboxTarget(world, hit)) {
    tell("Sandbox: no ground in reach.", 2.5f);
    return false;
  }
  const sandbox::ItemStack& sel = sandboxInv.selectedStack();
  const sandbox::Material ground = sandbox::isBulk(sel.material) && sel.material != sandbox::Material::Water
                                       ? sel.material
                                       : sandbox::Material::Sand;
  const double amount = 0.25;
  const sandbox::HarvestResult r = sandbox::harvestBulk(world, sandboxStore, hit, ground, amount);
  if (!r.ok || r.drops.empty()) {
    tell("Sandbox: nothing to harvest here.", 2.5f);
    return false;
  }
  uint32_t got = 0, left = 0;
  for (const sandbox::Drop& d : r.drops) {
    const uint32_t n = (uint32_t)std::max(1.0, std::round(d.amount / amount));
    const uint32_t rest = sandboxInv.add(d.material, n);
    got += n - rest;
    left += rest;
  }
  if (left > 0) tell("Sandbox: inventory full, some drops did not fit.", 2.5f);
  else {
    char msg[96];
    snprintf(msg, sizeof msg, "Harvested %s x%u.", sandbox::materialName(r.drops[0].material), (unsigned)got);
    tell(msg, 2.5f);
  }

  // Send the dig to the engine through the brush path. The old record is gone, so make the same edit as a removed one.
  sandbox::BulkEdit dug;
  dug.anchor = r.at;
  dug.material = r.drops[0].material;
  dug.amount = r.drops[0].amount;
  dug.kind = sandbox::EditKind::Removed;
  const float* st = beach.stateAt(0);
  float local[3] = {};
  if (beach.live() && st[3] > 0.5f) {
    local[0] = st[0];
    local[1] = st[1];
    local[2] = st[2];
  } else {
    sandboxLocal(r.at, local);
  }
  sandboxPending = sandbox::toEngineEdit(dug, local);
  return true;
}

bool Game::sandboxPlace() {
  const sandbox::ItemStack& sel = sandboxInv.selectedStack();
  if (sel.empty()) {
    tell("Sandbox: the selected slot is empty.", 2.5f);
    return false;
  }
  sandbox::AnalyticAdapter world(planet::body);
  sandbox::RayHit hit;
  if (!sandboxTarget(world, hit)) {
    tell("Sandbox: no ground in reach.", 2.5f);
    return false;
  }
  sandbox::PlayerCapsule player;
  const planet::D3 up = W.chart.dir(eye.x, eye.z);
  player.feet = sandbox::PlanetAnchor{ up.x, up.y, up.z, eye.y + W.datum - 1.6 };
  player.radius = 0.35;
  player.height = 1.8;
  const double amount = 0.25;
  const sandbox::Material material = sel.material;
  const sandbox::PlaceResult r = sandbox::placeBulk(world, sandboxStore, hit, material, amount, player);
  if (!r.ok) {
    const char* why = r.error == sandbox::PlaceError::PlayerOverlap ? "too close to you"
                     : r.error == sandbox::PlaceError::Occupied   ? "that place is already edited"
                     : r.error == sandbox::PlaceError::NotBulkMaterial ? "this material is not bulk"
                     : r.error == sandbox::PlaceError::BadAmount  ? "bad amount"
                                                                  : "no target";
    char msg[120];
    snprintf(msg, sizeof msg, "Sandbox: cannot place: %s.", why);
    tell(msg, 2.5f);
    return false;
  }
  if (!sandboxInv.remove(material, 1)) {
    sandboxStore.removeBulk(r.edit.id);
    tell("Sandbox: the selected stack is empty.", 2.5f);
    return false;
  }
  const float* st = beach.stateAt(0);
  float local[3] = {};
  if (beach.live() && st[3] > 0.5f) {
    local[0] = st[0];
    local[1] = st[1];
    local[2] = st[2];
  } else {
    sandboxLocal(r.edit.anchor, local);
  }
  sandboxPending = sandbox::toEngineEdit(r.edit, local);
  char msg[96];
  snprintf(msg, sizeof msg, "Placed %s.", sandbox::materialName(material));
  tell(msg, 2.5f);
  return true;
}

void Game::sandboxFrame(Globals& g, float dt) {
  sandbox::EngineEdit e = sandboxPending;
  if (!e.useBrush && !e.spawn) return;
  if (e.useBrush) {
    const float step = std::clamp(dt, 0.001f, 0.05f);
    const float area = std::max(1e-4f, 3.14159265f * e.radius * e.radius);
    g.brush[0] = (float)e.brushMode;
    g.brush[1] = e.radius;
    g.brush[2] = e.amount / (step * area);  // metres a second: total ~ amount over this frame
    g.brush[3] = step;
    for (int i = 0; i < 4; i++) g.paint[i] = e.paint[i];
  }
  if (e.spawn) {
    for (int i = 0; i < 3; i++) g.spawn[i] = e.at[i];
    g.spawn[3] = (float)e.bodyType;
    for (int i = 0; i < 3; i++) g.spawnV[i] = e.vel[i];
    g.spawnV[3] = e.bodySize;
    nextSlot();
    g.ctl[1] = (float)slot;
  }
  sandboxPending = sandbox::EngineEdit{};
}
