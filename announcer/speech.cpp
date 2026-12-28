#include "speech.hpp"

#include <string>
#include <thread>

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef HYPR_ACCESS_HAVE_LIBSPEECHD
#include <libspeechd.h>
#endif

namespace {

#ifdef HYPR_ACCESS_HAVE_LIBSPEECHD
    SPDConnection* g_connection = nullptr;

    bool speakLibspeechd(const std::string& text) {
        if (!g_connection) {
            g_connection = spd_open("hypr-access", "hypr-access-announcer", nullptr, SPD_MODE_SINGLE);
            if (!g_connection)
                return false;
        }
        if (spd_say(g_connection, SPD_MESSAGE, text.c_str()) >= 0)
            return true;
        // Stale connection (speech-dispatcher restarted, session moved):
        // drop it and try once more with a fresh one.
        spd_close(g_connection);
        g_connection = spd_open("hypr-access", "hypr-access-announcer", nullptr, SPD_MODE_SINGLE);
        if (!g_connection)
            return false;
        return spd_say(g_connection, SPD_MESSAGE, text.c_str()) >= 0;
    }
#endif

    // Spawn spd-say on a detached thread that reaps its own child, so
    // the compositor never accumulates zombies and never blocks on the
    // spawn. Announcements are user-paced; one short-lived thread per
    // announcement is fine.
    void speakSpdSay(const std::string& text, const std::string& spdSayPath) {
        std::thread([text, spdSayPath]() {
            const pid_t pid = fork();
            if (pid == 0) {
                execlp(spdSayPath.c_str(), spdSayPath.c_str(), text.c_str(), nullptr);
                _exit(127);
            }
            if (pid > 0) {
                int status = 0;
                while (waitpid(pid, &status, 0) < 0) {
                    // retry on EINTR, give up on anything else
                    if (errno != EINTR)
                        break;
                }
            }
        }).detach();
    }

}

void Speech::speak(const std::string& text, const std::string& backend, const std::string& spdSayPath) {
    if (text.empty())
        return;

#ifdef HYPR_ACCESS_HAVE_LIBSPEECHD
    if (backend == "libspeechd" && speakLibspeechd(text))
        return;
#else
    (void)backend; // no libspeechd in this build: everything goes to spd-say
#endif

    speakSpdSay(text, spdSayPath);
}

void Speech::shutdown() {
#ifdef HYPR_ACCESS_HAVE_LIBSPEECHD
    if (g_connection) {
        spd_close(g_connection);
        g_connection = nullptr;
    }
#endif
}
