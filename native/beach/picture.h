// How the picture is made (key U, or the editor). Below full size the scene is drawn with fewer pixels and put together again
// over several frames (upscale.comp). The simulation runs in its own fixed steps and never sees any of this.
struct Picture {
  static constexpr int N = 5;
  static constexpr const char* NAME[N + 1] = { "Auto", "Full", "Quality", "Balanced", "Fast", "Esc menu" };
  static constexpr float SIZE[N] = { 0, 1, 0.77f, 0.67f, 0.5f };
  // Auto goes no lower: below this you begin to see pixels. Frames put together over time (temporal, DLSS) hide them down to half
  static constexpr float LEAST = 0.77f, LEAST_TEMPORAL = 0.5f;
  int mode = 0;
  float now = LEAST, sharpen = 1, target = 100;
  float least = 0, most = 1;  // Auto stays between these; least 0: what the upscaler can hide
  double wait = 0;
  std::wstring file;

  void load(const std::wstring& f) {
    file = f;
    if (FILE* h = _wfopen(f.c_str(), L"r")) {
      int m = 0;
      if (fscanf(h, "%d", &m) == 1 && m >= 0 && m < N) mode = m;
      fclose(h);
    }
  }

  void set(int m) {
    mode = (m + N) % N;
    if (file.empty()) return;
    if (FILE* h = _wfopen(file.c_str(), L"w")) {
      fprintf(h, "%d\n", mode);
      fclose(h);
    }
  }

  // Auto: as many pixels as fit into the time of a frame
  float size(double dt, double gpuMs) {
    if (mode == N) return set_[Settings::SCALE];
    if (mode) return SIZE[mode];
    wait += dt;
    if (wait > 0.4 && gpuMs > 0.5) {
      wait = 0;
      const float left = float(1000 / target / gpuMs);
      if (left < 0.97f || left > 1.12f) {
        const float u = set_[Settings::UPSCALER], low = least > 0 ? least : u < 0.5f || u > 2.5f ? LEAST_TEMPORAL : LEAST;
        now = std::clamp(now * std::clamp(std::sqrt(left), 0.90f, 1.05f), low, most);
      }
    }
    return now;
  }
};

static Picture picture;
// the survival game: at most High, and fewer pixels before fewer frames
static Picture wildPicture;
