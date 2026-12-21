// Records what you play. The game does not run by the clock then: every picture is simulated and drawn as if exactly one frame of
// the film had passed, however long it takes, so the film is smooth at any size and quality while the game itself goes slower.
// Pictures go to ffmpeg through a pipe, from a thread of their own; the sound is worked out for the same time and joined to them
// at the end. Included by beachmap.cpp. where films are kept: a drop-down box on the Record page, remembered as a path in
// saves/recordings.txt
struct FilmPlace {
  // own: the folder in the game's
  std::wstring own, at, file;
  std::vector<std::wstring> paths;
  std::vector<std::string> names;
  bool open = false;
  double freeGB = 0;

  static std::wstring known(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    std::wstring s;
    if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_DEFAULT, nullptr, &p))) s = p;
    CoTaskMemFree(p);
    return s;
  }

  static std::string shown(std::wstring p) {
    if (p.size() > 44) p = p.substr(0, 3) + L"..." + p.substr(p.size() - 38);
    std::string s;
    for (wchar_t c : p) s += c >= 32 && c < 127 ? (char)c : '?';
    return s;
  }

  void load(const std::wstring& game, const std::wstring& saves) {
    wchar_t full[MAX_PATH];
    own = GetFullPathNameW((game + L"\\recordings").c_str(), MAX_PATH, full, nullptr) ? full : game + L"\\recordings";
    file = saves + L"\\recordings.txt";
    at = own;
    if (FILE* f = _wfopen(file.c_str(), L"rb")) {
      char b[1024];
      const size_t n = fread(b, 1, sizeof b, f);
      fclose(f);
      wchar_t w[1024];
      const int k = MultiByteToWideChar(CP_UTF8, 0, b, (int)n, w, 1023);
      if (k > 0) at.assign(w, k);
    }
    list();
  }

  void list() {  // what the box offers
    paths = { own };
    names = { "Game folder: recordings" };
    auto add = [&](const std::wstring& p, const char* n) {
      if (!p.empty()) {
        paths.push_back(p + L"\\Atomics recordings");
        names.push_back(n);
      }
    };
    add(known(FOLDERID_Videos), "Videos");
    add(known(FOLDERID_Desktop), "Desktop");
    if (std::find(paths.begin(), paths.end(), at) == paths.end()) {
      paths.push_back(at);
      names.push_back(shown(at));
    }
    names.push_back("Choose a folder...");
    room();
  }

  void room() {
    ULARGE_INTEGER n{};
    freeGB = GetDiskFreeSpaceExW(at.size() > 2 && at[1] == L':' ? at.substr(0, 3).c_str() : at.c_str(), &n, nullptr, nullptr)
                 ? n.QuadPart / 1e9
                 : 0;
  }

  int now_() const { return int(std::find(paths.begin(), paths.end(), at) - paths.begin()); }

  void set(const std::wstring& p) {
    at = p;
    char b[2048];
    const int n = WideCharToMultiByte(CP_UTF8, 0, p.c_str(), (int)p.size(), b, sizeof b, nullptr, nullptr);
    if (FILE* f = _wfopen(file.c_str(), L"wb")) {
      fwrite(b, 1, n, f);
      fclose(f);
    }
    list();
  }

  void pick(HWND over, int i) {  // the last line opens Windows' own window for choosing a folder
    if (i < (int)paths.size()) {
      set(paths[i]);
      return;
    }
    const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    IFileOpenDialog* d = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) {
      DWORD o = 0;
      d->GetOptions(&o);
      d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
      d->SetTitle(L"Where recordings are saved");
      IShellItem* r = nullptr;
      if (SUCCEEDED(d->Show(over)) && SUCCEEDED(d->GetResult(&r))) {
        PWSTR p = nullptr;
        if (SUCCEEDED(r->GetDisplayName(SIGDN_FILESYSPATH, &p))) set(p);
        CoTaskMemFree(p);
        r->Release();
      }
      d->Release();
    }
    if (com) CoUninitialize();
  }
};

struct Recorder {
  static constexpr int SIZES = 4;
  static constexpr const char* SIZE[SIZES] = { "As the window", "1080p", "1440p", "4K" };
  static constexpr uint32_t HIGH[SIZES] = { 0, 1080, 1440, 2160 };
  static constexpr int RATES = 4;
  static constexpr int RATE[RATES] = { 24, 30, 60, 120 };
  static constexpr int HELD = 4;  // pictures on their way to ffmpeg

  struct Child {
    HANDLE process = nullptr, in = nullptr;
  };

  // busy: a film is being finished. fade: how bright the next picture and how loud its sound is, 0 to 1, for films with scenes
  bool on = false;
  int rate = 60;
  uint32_t W = 0, H = 0;
  long long frames = 0;
  std::atomic<bool> busy{ false };
  float fade = 1;
  std::wstring folder, name;

  double seconds() const { return double(frames) / rate; }

  // how the last film came out, or why there is none
  std::string said() {
    std::lock_guard<std::mutex> l(m);
    return note;
  }

  // the whole command line for ffmpeg. in: give it a pipe to read pictures from
  static bool run(const std::wstring& args, Child& c, bool pipe, const std::wstring& log) {
    wchar_t exe[MAX_PATH];
    if (!find(exe)) return false;
    SECURITY_ATTRIBUTES sa{ sizeof sa, nullptr, TRUE };
    HANDLE r = nullptr, w = nullptr;
    if (pipe) {
      if (!CreatePipe(&r, &w, &sa, 1 << 20)) return false;
      SetHandleInformation(w, HANDLE_FLAG_INHERIT, 0);
    }
    HANDLE err = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    STARTUPINFOW si{ sizeof si };
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = r;
    si.hStdOutput = si.hStdError = err == INVALID_HANDLE_VALUE ? nullptr : err;
    std::wstring line = L"\"" + std::wstring(exe) + L"\" -hide_banner -loglevel error -y " + args;
    PROCESS_INFORMATION pi{};
    const bool good = CreateProcessW(exe, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (r) CloseHandle(r);
    if (err != INVALID_HANDLE_VALUE) CloseHandle(err);
    if (!good) {
      if (w) CloseHandle(w);
      return false;
    }
    CloseHandle(pi.hThread);
    c = { pi.hProcess, w };
    return true;
  }

  static bool find(wchar_t* exe) {  // beside the game, or where Windows looks for programs
    wchar_t dir[MAX_PATH];
    GetModuleFileNameW(nullptr, dir, MAX_PATH);
    if (wchar_t* s = wcsrchr(dir, L'\\')) *s = 0;
    return SearchPathW(dir, L"ffmpeg.exe", nullptr, MAX_PATH, exe, nullptr) ||
           SearchPathW(nullptr, L"ffmpeg.exe", nullptr, MAX_PATH, exe, nullptr);
  }

  static bool wait(Child& c) {
    if (!c.process) return false;
    if (c.in) CloseHandle(c.in);
    WaitForSingleObject(c.process, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(c.process, &code);
    CloseHandle(c.process);
    c = {};
    return code == 0;
  }

  // w, h: the size of the film, even numbers. The pictures come later, from next() and push()
  bool start(vk::Context& c, const std::wstring& dir, uint32_t w, uint32_t h, int fps) {
    finish();
    if (done.joinable()) done.join();
    wchar_t exe[MAX_PATH];
    if (!find(exe)) {
      say("No ffmpeg.exe found. Put it beside the game, or install it: winget install ffmpeg");
      return false;
    }
    ctx = &c;
    folder = dir;
    W = w;
    H = h;
    rate = fps;
    frames = 0;
    samples = 0;
    failed = false;
    ending = false;
    fade = 1;
    head = tail = 0;
    CreateDirectoryW(dir.c_str(), nullptr);
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t b[1200];
    swprintf(b, 1200, L"%04d-%02d-%02d_%02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    name = b;
    const std::wstring part = folder + L"\\" + name;
    // the card's own encoder if it can do this size and speed, otherwise the processor
    // NVIDIA, AMD, Intel
    static const wchar_t* CARDS[3] = { L"-c:v h264_nvenc -preset p6 -tune hq -rc vbr -cq 15 -b:v 0 -maxrate 300M -bufsize 600M",
                                       L"-c:v h264_amf -usage transcoding -quality quality -rc cqp -qp_i 16 -qp_p 18",
                                       L"-c:v h264_qsv -preset slow -global_quality 16" };
    const wchar_t* with = L"-c:v libx264 -preset fast -crf 15";
    const uint32_t maker = c.props.vendorID;
    const int mine = maker == 0x1002 || maker == 0x1022 ? 1 : maker == 0x8086 ? 2 : 0;
    // its own maker's first: a PC may have two
    for (int k = 0; k < 3; k++) {
      const wchar_t* card = CARDS[(mine + k) % 3];
      swprintf(b, 1200, L"-f lavfi -i color=black:s=%ux%u:r=%d -frames:v 3 %ls -pix_fmt yuv420p -f null -", W, H, rate, card);
      Child test;
      if (run(b, test, false, part + L".log") && wait(test)) {
        with = card;
        break;
      }
    }
    swprintf(b, 1200,
             L"-f rawvideo -pix_fmt rgba -s %ux%u -r %d -i - -vf scale=out_color_matrix=bt709:out_range=tv %ls -pix_fmt yuv420p "
             L"-colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv \"%ls.part.mkv\"",
             W, H, rate, with, part.c_str());
    if (!run(b, film, true, part + L".log")) {
      say("ffmpeg did not start.");
      return false;
    }
    if (!(pcm = _wfopen((part + L".part.pcm").c_str(), L"wb"))) {
      wait(film);
      say("Cannot write to the folder for recordings. Choose another one.");
      return false;
    }
    for (auto& x : pic) x = c.readback((VkDeviceSize)W * H * 4);
    th = std::thread([this] { carry(); });
    on = true;
    return true;
  }

  // where the next picture goes. Waits while all are still on their way
  vk::Buffer* next() {
    std::unique_lock<std::mutex> l(m);
    cv.wait(l, [&] { return head - tail < HELD; });
    return &pic[head % HELD];
  }

  // that picture is drawn: hand it on, with the sound of the same time
  bool push(Sound& s) {
    vkDeviceWaitIdle(ctx->dev);
    {
      std::lock_guard<std::mutex> l(m);
      dim[head % HELD] = fade;
      head++;
    }
    cv.notify_all();
    frames++;
    const long long till = frames * Sound::RATE / rate;
    const int n = int(till - samples);
    samples = till;
    float f[2 * 2048];
    int16_t q[2 * 2048];
    s.fill(f, n);
    for (int i = 0; i < 2 * n; i++) q[i] = (int16_t)(std::clamp(f[i] * fade, -1.f, 1.f) * 32000);
    if (fwrite(q, 4, n, pcm) != (size_t)n) failed = true;
    return !failed;
  }

  // no more pictures. The film is put together in the background
  void finish() {
    if (!on) return;
    on = false;
    {
      std::lock_guard<std::mutex> l(m);
      ending = true;
    }
    cv.notify_all();
    th.join();
    for (auto& x : pic) ctx->destroy(x);
    fclose(pcm);
    pcm = nullptr;
    busy = true;
    say("Finishing the film...");
    done = std::thread([this, part = folder + L"\\" + name, file = name, long_ = seconds()] {
      bool good = wait(film) && !failed;
      wchar_t b[2400];
      swprintf(b, 2400,
               L"-i \"%ls.part.mkv\" -f s16le -ar %d -ac 2 -i \"%ls.part.pcm\" -c:v copy -c:a aac -b:a 320k -movflags +faststart "
               L"\"%ls.mp4\"",
               part.c_str(), Sound::RATE, part.c_str(), part.c_str());
      if (good) {
        Child c;
        good = run(b, c, false, part + L".log") && wait(c);
      }
      char t[200];
      if (good) {
        for (const wchar_t* x : { L".part.mkv", L".part.pcm", L".log" }) DeleteFileW((part + x).c_str());
        snprintf(t, sizeof t, "Saved %ls.mp4, %.1f s, in %s", file.c_str(), long_, FilmPlace::shown(folder).c_str());
      } else
        snprintf(t, sizeof t, "The film could not be finished: see %ls.log in %s", file.c_str(),
                 FilmPlace::shown(folder).c_str());
      say(t);
      busy = false;
    });
  }

  void close() {
    finish();
    if (done.joinable()) done.join();
  }

  ~Recorder() {
    if (done.joinable()) done.join();
  }

private:
  vk::Context* ctx = nullptr;
  vk::Buffer pic[HELD];
  Child film;
  FILE* pcm = nullptr;
  std::thread th, done;
  std::mutex m;
  std::condition_variable cv;
  float dim[HELD] = {};
  long long head = 0, tail = 0, samples = 0;
  bool ending = false;
  std::atomic<bool> failed{ false };
  std::string note;

  void say(const char* s) {
    std::lock_guard<std::mutex> l(m);
    note = s;
  }

  void carry() {  // the thread that feeds ffmpeg
    for (;;) {
      uint8_t* p;
      float k;
      {
        std::unique_lock<std::mutex> l(m);
        cv.wait(l, [&] { return tail < head || ending; });
        if (tail == head) return;
        p = (uint8_t*)pic[tail % HELD].map;
        k = dim[tail % HELD];
      }
      if (k < 1) {
        uint8_t to[256];
        for (int i = 0; i < 256; i++) to[i] = (uint8_t)(i * k + 0.5f);
        for (size_t i = 0, all = (size_t)W * H * 4; i < all; i++) p[i] = to[p[i]];
      }
      for (size_t at = 0, all = (size_t)W * H * 4; at < all && !failed;) {
        DWORD n = 0;
        if (!WriteFile(film.in, p + at, (DWORD)std::min<size_t>(all - at, 8 << 20), &n, nullptr) || !n) failed = true;
        at += n;
      }
      {
        std::lock_guard<std::mutex> l(m);
        tail++;
      }
      cv.notify_all();
    }
  }
};

static Recorder filmer;
static FilmPlace filmPlace;
static bool filmAsked = false;  // the button was pressed: the next frame starts the film
