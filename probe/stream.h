// Receives one PipeWire stream, counts its frames and forgets them.
#pragma once

#include <pipewire/pipewire.h>
#include <spa/param/video/format-utils.h>

#include <map>
#include <string>

class Stream {
public:
    struct Seen {
        int frames = 0, width = 0, height = 0;
        std::map<int64_t, int> colours;  // in the middle; only if asked for
        std::string state = "unconnected", error;
    };
    static bool available(std::string& why);  // before the first stream, on the main thread

    Stream(uint32_t node, bool look);  // look: also read the colour in the middle
    ~Stream();
    Seen seen();

private:
    static void onState(void* self, pw_stream_state old, pw_stream_state now, const char* error);
    static void onParam(void* self, uint32_t id, const spa_pod* param);
    static void onProcess(void* self);
    pw_thread_loop* loop_ = nullptr;
    pw_context* context_ = nullptr;
    pw_core* core_ = nullptr;
    pw_stream* stream_ = nullptr;
    spa_hook hook_{};
    spa_video_info_raw format_{};
    const bool look_;
    bool gpu_ = false;
    Seen seen_;
};
