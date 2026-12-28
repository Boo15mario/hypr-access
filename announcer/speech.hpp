#pragma once

#include <string>

namespace Speech {

    // Speak `text` through speech-dispatcher.
    //
    // backend selects how:
    //   "libspeechd" — a persistent connection through libspeechd.
    //                  Only available when the plugin was built with
    //                  libspeechd support (HYPR_ACCESS_HAVE_LIBSPEECHD);
    //                  otherwise this silently falls back to spd-say.
    //   "spd-say"    — spawn the spd-say binary (name or path given by
    //                  spdSayPath). No link-time dependency, works
    //                  anywhere speech-dispatcher itself runs.
    //
    // Never blocks the caller for longer than a fork/exec or a local
    // socket write, and never throws.
    void speak(const std::string& text, const std::string& backend, const std::string& spdSayPath);

    // Release any persistent speech resources (the libspeechd
    // connection). Called on plugin unload.
    void shutdown();

}
