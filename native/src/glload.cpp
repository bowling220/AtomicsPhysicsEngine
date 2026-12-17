#include "glload.h"

#define GLDEF(ret, name, ...) PFN_##name name = nullptr;
GLFUNCS(GLDEF)
#undef GLDEF

static void* getProc(const char* n) {
  void* p = (void*)wglGetProcAddress(n);
  if (p == nullptr || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1) {
    static HMODULE gl = LoadLibraryA("opengl32.dll");
    p = (void*)GetProcAddress(gl, n);
  }
  return p;
}

bool glLoadAll() {
  bool ok = true;
#define GLLOAD(ret, name, ...) name = (PFN_##name)getProc(#name); if (!name) { OutputDebugStringA("missing " #name "\n"); ok = false; }
  GLFUNCS(GLLOAD)
#undef GLLOAD
  return ok;
}
