// The editor: the Delete key frees the mouse. What the mouse then does to the world outside the panels (panels.inc). Part of
// struct Game (game.h).

void Game::setEdit(bool on) {
  if (on == editing) return;
  const bool haveBlob = beach.stateAt(2)[3] == 7.f;
  editorBlob = on && haveBlob;
  blobDrag = blobRotate = false;
  if (editorBlob && !morphPickup) blobShape = 0.f;
  morphPickup = false;
  clickHold = false;
  editing = on;
  in.turn = in.loose = keepOrb = strand = pulling = false;
  in.left = in.right = false;
  ui.mDown = ui.mPressed = ui.mReleased = false;
  if (!editorBlob && (held || haveBlob)) grab = 4;
  dragging = painting = false;
  if (on) {
    capture(false);
    POINT p;
    GetCursorPos(&p);
    ScreenToClient(hwnd, &p);
    ui.px = p.x - ctx.boxX;
    ui.py = p.y - ctx.boxY;
    wasFly = fly;
    fly = true;
  } else {
    fly = wasFly;
    if (!testing) capture(true);
  }
}

void Game::pull(float dt) {
  const Vec3 f{ std::sin(yaw), 0, std::cos(yaw) };
  const float n = aim[0] * f.x + aim[2] * f.z;
  if (n < 0.03f) return;
  const float t = ((pullAt.x - eye.x) * f.x + (pullAt.z - eye.z) * f.z) / n;
  const Vec3 to{ eye.x + aim[0] * t, eye.y + aim[1] * t, eye.z + aim[2] * t };
  const float dx = to.x - pullAt.x, dz = to.z - pullAt.z, l = std::hypot(dx, dz),
              k = l > 1e-4f ? std::min(1.f, 2.5f * dt / l) : 0;
  pullAt.x += dx * k;
  pullAt.z += dz * k;
  pullAt.y = std::min(to.y, 12.f);
}

// what the mouse does outside the panels
void Game::editWorld() {
  const float x = 2.f * ui.px / std::max(1u, ctx.box.width) - 1, y = 1 - 2.f * ui.py / std::max(1u, ctx.box.height),
              tanV = tan_(), asp = (float)ctx.box.width / std::max(1u, ctx.box.height);
  Vec3 d = fwd(), r{ -std::cos(yaw), 0, std::sin(yaw) }, u{ r.y * d.z - r.z * d.y, r.z * d.x - r.x * d.z, r.x * d.y - r.y * d.x };
  float a[3] = { d.x + r.x * x * tanV * asp + u.x * y * tanV, d.y + r.y * x * tanV * asp + u.y * y * tanV,
                 d.z + r.z * x * tanV * asp + u.z * y * tanV },
        n = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  for (int i = 0; i < 3; i++) aim[i] = a[i] / n;
  tool[0] = 0;
  if (editorBlob) {
    if (beach.stateAt(2)[3] != 7.f || in.hit['E']) {
      order(4);
      editorBlob = blobDrag = blobRotate = false;
      return;
    }
    if (!ui.mDown || ui.wantsMouse || in.turn) blobDrag = blobRotate = false;
    if (ui.mPressed && !ui.wantsMouse && !in.turn && grab == 0) {
      blobRotate = in.key[VK_SHIFT];
      blobDrag = !blobRotate;
      blobMouseX = ui.px;
      blobMouseY = ui.py;
      if (blobDrag) order(13);
    }
    if (blobRotate && grab == 0 && (ui.px != blobMouseX || ui.py != blobMouseY)) {
      const float k = 4.5f / std::max(1u, ctx.box.height);
      blobRoll = std::clamp((ui.px - blobMouseX) * k, -0.8f, 0.8f);
      blobPitch = std::clamp((ui.py - blobMouseY) * k, -0.8f, 0.8f);
      blobMouseX = ui.px;
      blobMouseY = ui.py;
      order(14);
    }
    if (ui.wheel && !ui.wantsMouse) morphWheel((float)ui.wheel);
    return;
  }
  if (cloudHeld >= 0) {
    dragCloud();
    return;
  }
  // nothing but sky: a cloud
  if (ui.mPressed && !ui.wantsMouse && !in.turn && place == 0 && !(beach.live() && beach.stateAt(0)[3] > 0.5f) && grabCloud())
    return;
  if (ui.mPressed && !ui.wantsMouse && grab == 0 && spawn[3] == 0) {
    const float* hit = beach.stateAt(0);
    if (place == PULL) {
      if (hit[3] > 0.5f) {
        pulling = true;
        pullAt = { hit[0], hit[1], hit[2] };
      }
    } else if (place == 0) {
      order(3);
      dragging = true;
    } else if (place < 3) painting = true;
    else if (hit[3] > 0.5f) put(place - 2, { hit[0], hit[1] + (place == 7 ? 0.08f : sizes[place - 2] * 1.3f), hit[2] });
  }
  if (!ui.mDown) pulling = false;
  if (pulling) {
    pull(1 / 60.f);
    tool[0] = 3;
  }
  if (!ui.mDown) {
    if (dragging && grab == 0) {
      order(4);
      dragging = false;
    }
    painting = false;
  }
  if (painting) tool[0] = place == 1 ? 1.f : 2.f;
  if (ui.wheel && !ui.wantsMouse) {
    if (dragging) {
      if (grab == 0) order(9, std::pow(1.1f, (float)ui.wheel));
    } else brush = std::clamp(brush * std::pow(1.12f, (float)ui.wheel), 0.1f, 2.5f);
  }
}
