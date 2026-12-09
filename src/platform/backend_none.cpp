// Built with KIOSK_BACKEND=none: only --snapshot and --benchmark are available.

#include <cstdio>

#include "config.h"
#include "platform.h"

namespace platform {

const char* name() { return "none"; }

lv_display_t* init(const Config&, const volatile std::sig_atomic_t*) {
    std::fprintf(stderr, "This build has no on-screen backend. Use --snapshot or --benchmark, "
                         "or rebuild with -DKIOSK_BACKEND=drm.\n");
    return nullptr;
}

}  // namespace platform
