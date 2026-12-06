#include "core/VersionAdapter.h"
#include "core/FileTools.h"
#include "ui/OverlayHUD.h"
#include "mod/ClientState.h"

#include <EGL/egl.h>
#include <android/input.h>
#include <link.h>
#include <elf.h>
#include <sys/mman.h>
#include <unistd.h>
#include <dlfcn.h>
#include <cstring>
#include <atomic>
#include <vector>
#include <chrono>

namespace ubc::VersionAdapter {

namespace {
std::atomic<bool> s_initialized{false};
uintptr_t s_mcBase = 0;
GameTelemetry s_telemetry;
std::vector<std::chrono::steady_clock::time_point> s_tapTimestamps;

using EglSwapBuffersFn = EGLBoolean (*)(EGLDisplay, EGLSurface);
using AInputQueueGetEventFn = int32_t (*)(AInputQueue*, AInputEvent**);

EglSwapBuffersFn g_origEglSwapBuffers = nullptr;
AInputQueueGetEventFn g_origAInputQueueGetEvent = nullptr;

EGLBoolean HookedEglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    static auto lastFrame = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float>(now - lastFrame).count();
    lastFrame = now;
    if (dt > 0.0001f) {
        s_telemetry.currentFps = 0.9f * s_telemetry.currentFps + 0.1f * (1.0f / dt);
    }

    while (!s_tapTimestamps.empty() &&
           std::chrono::duration<float>(now - s_tapTimestamps.front()).count() > 1.0f) {
        s_tapTimestamps.erase(s_tapTimestamps.begin());
    }
    s_telemetry.currentCps = static_cast<int>(s_tapTimestamps.size());

    OverlayHUD::RenderFrame(dpy, surface);

    if (g_origEglSwapBuffers) {
        return g_origEglSwapBuffers(dpy, surface);
    }
    return EGL_FALSE;
}

int32_t HookedAInputQueueGetEvent(AInputQueue* queue, AInputEvent** outEvent) {
    int32_t res = g_origAInputQueueGetEvent ? g_origAInputQueueGetEvent(queue, outEvent) : -1;
    if (res >= 0 && outEvent && *outEvent) {
        AInputEvent* ev = *outEvent;
        if (AInputEvent_getType(ev) == AINPUT_EVENT_TYPE_MOTION) {
            int32_t action = AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK;
            float x = AMotionEvent_getX(ev, 0);
            float y = AMotionEvent_getY(ev, 0);

            if (action == AMOTION_EVENT_ACTION_DOWN || action == AMOTION_EVENT_ACTION_POINTER_DOWN) {
                RecordTapForCps();
            }

            if (OverlayHUD::OnTouchEvent(action, x, y)) {
                AInputQueue_finishEvent(queue, ev, 1);
                *outEvent = nullptr;
                return -1;
            }
        }
    }
    return res;
}

bool PatchGotSymbol(struct dl_phdr_info* info, const char* symbolName, void* replacement, void** originalOut) {
    uintptr_t base = info->dlpi_addr;
    const ElfW(Dyn)* dyn = nullptr;

    for (ElfW(Half) i = 0; i < info->dlpi_phnum; ++i) {
        if (info->dlpi_phdr[i].p_type == PT_DYNAMIC) {
            dyn = reinterpret_cast<const ElfW(Dyn)*>(base + info->dlpi_phdr[i].p_vaddr);
            break;
        }
    }
    if (!dyn) return false;

    const ElfW(Sym)* symtab = nullptr;
    const char* strtab = nullptr;
    const ElfW(Rela)* jmprel = nullptr;
    size_t pltrelsz = 0;

    for (; dyn->d_tag != DT_NULL; ++dyn) {
        switch (dyn->d_tag) {
            case DT_SYMTAB:   symtab = reinterpret_cast<const ElfW(Sym)*>(dyn->d_un.d_ptr); break;
            case DT_STRTAB:   strtab = reinterpret_cast<const char*>(dyn->d_un.d_ptr); break;
            case DT_JMPREL:   jmprel = reinterpret_cast<const ElfW(Rela)*>(dyn->d_un.d_ptr); break;
            case DT_PLTRELSZ: pltrelsz = dyn->d_un.d_val; break;
        }
    }
    if (!symtab || !strtab || !jmprel || pltrelsz == 0) return false;

    size_t count = pltrelsz / sizeof(ElfW(Rela));
    long pageSize = sysconf(_SC_PAGESIZE);

    for (size_t i = 0; i < count; ++i) {
        uint32_t symIdx = ELF64_R_SYM(jmprel[i].r_info);
        const char* name = strtab + symtab[symIdx].st_name;
        if (std::strcmp(name, symbolName) == 0) {
            void** gotEntry = reinterpret_cast<void**>(base + jmprel[i].r_offset);
            uintptr_t pageStart = reinterpret_cast<uintptr_t>(gotEntry) & ~(pageSize - 1);
            if (mprotect(reinterpret_cast<void*>(pageStart), pageSize, PROT_READ | PROT_WRITE) == 0) {
                if (originalOut && !*originalOut) {
                    *originalOut = *gotEntry;
                }
                *gotEntry = replacement;
                mprotect(reinterpret_cast<void*>(pageStart), pageSize, PROT_READ);
                return true;
            }
        }
    }
    return false;
}

int PhdrCallback(struct dl_phdr_info* info, size_t, void*) {
    if (!info->dlpi_name) return 0;
    if (std::strstr(info->dlpi_name, "libminecraftpe.so") != nullptr) {
        s_mcBase = info->dlpi_addr;
        PatchGotSymbol(info, "eglSwapBuffers",
                       reinterpret_cast<void*>(&HookedEglSwapBuffers),
                       reinterpret_cast<void**>(&g_origEglSwapBuffers));
        PatchGotSymbol(info, "AInputQueue_getEvent",
                       reinterpret_cast<void*>(&HookedAInputQueueGetEvent),
                       reinterpret_cast<void**>(&g_origAInputQueueGetEvent));
    }
    return 0;
}
} // namespace

void Init() {
    if (s_initialized.exchange(true)) return;
    g_origEglSwapBuffers = reinterpret_cast<EglSwapBuffersFn>(dlsym(RTLD_DEFAULT, "eglSwapBuffers"));
    g_origAInputQueueGetEvent = reinterpret_cast<AInputQueueGetEventFn>(dlsym(RTLD_DEFAULT, "AInputQueue_getEvent"));
    dl_iterate_phdr(PhdrCallback, nullptr);
    FileTools::RunStartupStorageTasks();
}

GameTelemetry& Telemetry() { return s_telemetry; }
void RecordTapForCps() { s_tapTimestamps.push_back(std::chrono::steady_clock::now()); }
uintptr_t GetMinecraftBase() { return s_mcBase; }

__attribute__((constructor))
static void AutoBootstrapOnLoad() { Init(); }

} // namespace ubc::VersionAdapter
