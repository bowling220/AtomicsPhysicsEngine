// What kind of PC this is, and which of the six quality levels suits it. At every start the card, its memory, the processor and
// the memory of the PC are read. On a PC that is new to the game the level is first guessed from them, then the real frames are
// timed for a few seconds and the highest level that holds GOAL frames a second is taken. It asks Vulkan only, so NVIDIA, AMD and
// Intel are all the same to it. What was found is kept in saves\system.txt. The next start on the same PC begins with that level
// and times it again: another program may have kept the card busy the first time.
#pragma once

struct Scan {
  static constexpr float GOAL = 70;  // where one stands when it is timed: some to spare, so that heavier places still hold 60
  // what a frame costs the card at each level against the lowest: "terrain scan" measures it
  static constexpr float COST[Settings::LEVELS] = { 1.00f, 1.55f, 2.65f, 3.30f, 5.30f, 10.4f };
  // own: a card of its own, not a part of the processor. Memory in GB
  std::string card, maker;
  bool own = true;
  float vram = 0, ram = 0;
  int threads = 1;
  // the level measured on this PC, and the pixels of the window it was measured in
  int level = -1;
  uint64_t area = 0;
  std::wstring file;
  std::string said;
  float saidFor = 0;

  static const char* makerOf(uint32_t id) {
    return id == 0x10DE ? "NVIDIA" : id == 0x1002 || id == 0x1022 ? "AMD" : id == 0x8086 ? "Intel" : "Another maker";
  }

  void look(const vk::Context& c) {
    card = c.props.deviceName;
    maker = makerOf(c.props.vendorID);
    own = c.props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
    vram = float(vk::cardMemory(c.memp) / 1073741824.0);
    MEMORYSTATUSEX m{ sizeof m };
    GlobalMemoryStatusEx(&m);
    ram = float(m.ullTotalPhys / 1073741824.0);
    threads = (int)std::max(1u, std::thread::hardware_concurrency());
  }

  // too little memory cannot be timed, it stutters or stops: these levels are never passed
  int most() const {
    int l = vram < 2.5f ? 1 : vram < 3.5f ? 2 : vram < 5.5f ? 3 : 5;
    if (!own) l = std::min(l, 3);
    if (ram < 7.5f) l = std::min(l, 2);
    if (threads < 4) l = std::min(l, 2);
    return l;
  }

  int guess() const { return std::min(most(), !own ? 1 : vram < 3.5f ? 1 : vram < 7.5f ? 2 : vram < 11.5f ? 3 : 4); }

  // a frame took ms at level now: the highest level that should still hold the goal
  int best(int now, double ms) const {
    int l = 0;
    for (int i = 0; i <= most(); i++)
      if (ms * COST[i] / COST[now] <= 1000 / GOAL) l = i;
    return l;
  }

  std::string words() const {
    char b[300];
    snprintf(b, sizeof b, "%s, %.0f GB%s   %d threads   %.0f GB memory", card.c_str(), vram, own ? "" : " shared", threads, ram);
    return b;
  }

  std::string sign() const {
    char b[400];
    snprintf(b, sizeof b, "%s|%.0f|%d|%.0f", card.c_str(), vram, threads, ram);
    return b;
  }

  // true: this is the PC that was measured before
  bool load(const std::wstring& f) {
    file = f;
    FILE* h = _wfopen(f.c_str(), L"r");
    if (!h) return false;
    char a[512] = {};
    int l = -1;
    unsigned long long px = 0;
    const bool same = fgets(a, sizeof a, h) && fscanf(h, "%d %llu", &l, &px) == 2;
    fclose(h);
    a[strcspn(a, "\r\n")] = 0;
    if (!same || sign() != a) return false;
    level = std::clamp(l, -1, Settings::LEVELS - 1);
    area = px;
    return true;
  }

  void save() const {
    if (file.empty()) return;
    if (FILE* h = _wfopen(file.c_str(), L"w")) {
      fprintf(h, "%s\n%d %llu\n", sign().c_str(), level, (unsigned long long)area);
      fclose(h);
    }
  }

  void say(const std::string& s, float seconds) {
    said = s;
    saidFor = seconds;
  }

  // ---- timing. The numbers of vk::Context are smoothed over some 20 frames, so a new level is left alone for a while first
  bool on = false, fell = false;
  int at = 0, rounds = 0, frames = 0;
  double settle = 0, shown = 0;
  static constexpr int N = 120;
  float took[N] = {};

  // the first seconds still bring in the land
  void begin(int from) {
    on = true;
    fell = false;
    at = from;
    rounds = 0;
    again(5);
  }

  void again(double wait) {
    settle = wait;
    shown = 0;
    frames = 0;
  }

  // once a frame. Gives the level to change to, or -1
  int tick(double dt, double ms, uint64_t pixels) {
    if (saidFor > 0) saidFor -= (float)std::min(dt, 0.1);
    if (!on) return -1;
    if (shown < settle || frames < 80) {
      shown += dt;
      frames++;
      if (shown >= settle && frames >= 80) {
        settle = 0;
        shown = 1;
        frames = 1000;
      }
      return -1;
    }
    // the quicker quarter: what slows the card for a moment is not the game's doing
    took[frames++ - 1000] = (float)ms;
    if (frames < 1000 + N) return -1;
    std::nth_element(took, took + N / 4, took + N);
    int l = best(at, took[N / 4]);
    // one step up only with room to spare, or it would change from start to start
    if (l == at + 1 && took[N / 4] * COST[l] / COST[at] > 900 / GOAL) l = at;
    if (fell && l > at) l = at;
    rounds++;  // after a step down never up again: it would go to and fro
    if (l != at && rounds < 5) {
      fell |= l < at;
      at = l;
      again(2.5);
      return l;
    }
    const bool news = level != at;
    on = false;
    level = at;
    area = pixels;
    save();
    if (news) say(std::string(Settings::LEVEL[at]) + " quality chosen for " + words(), 9);
    return -1;
  }
};

static Scan scan;
