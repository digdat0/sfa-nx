/* dlfcn.h for Foxhollow code mods built into the NRO (switch/CMakeLists.txt, SFA_NX_STATIC_MODS).
 * Switch homebrew has no dynamic loader: every lookup fails, so mods take their "companion mod not
 * loaded" path (e.g. Play As Krystal's Discord Rich Presence hand-off). */
#ifndef SFA_NX_MODCOMPAT_DLFCN_H
#define SFA_NX_MODCOMPAT_DLFCN_H
#define RTLD_LAZY 0x1
#define RTLD_NOW 0x2
#define RTLD_LOCAL 0x0
#define RTLD_GLOBAL 0x100
#define RTLD_NOLOAD 0x4
#ifdef __cplusplus
extern "C" {
#endif
static inline void* dlopen(const char* path, int flags) { (void)path; (void)flags; return 0; }
static inline void* dlsym(void* handle, const char* name) { (void)handle; (void)name; return 0; }
static inline int dlclose(void* handle) { (void)handle; return 0; }
static inline const char* dlerror(void) { return "no dynamic loader on Switch"; }
#ifdef __cplusplus
}
#endif
#endif
