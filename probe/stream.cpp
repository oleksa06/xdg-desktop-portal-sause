#include "stream.h"

#include <drm_fourcc.h>
#include <spa/buffer/meta.h>
#include <spa/param/buffers.h>
#include <spa/pod/builder.h>

#include <vector>

#include "gpu.h"

static uint32_t fourccOf(spa_video_format f) { return f == SPA_VIDEO_FORMAT_BGRA ? DRM_FORMAT_ARGB8888 : DRM_FORMAT_XRGB8888; }

static const spa_pod* offer(spa_pod_builder& b, spa_video_format format, const std::vector<uint64_t>& modifiers) {
    spa_pod_frame object, choice;
    spa_pod_builder_push_object(&b, &object, SPA_TYPE_OBJECT_Format, SPA_PARAM_EnumFormat);
    spa_pod_builder_add(&b, SPA_FORMAT_mediaType, SPA_POD_Id(SPA_MEDIA_TYPE_video), SPA_FORMAT_mediaSubtype,
                        SPA_POD_Id(SPA_MEDIA_SUBTYPE_raw), SPA_FORMAT_VIDEO_format, SPA_POD_Id(format), 0);
    spa_pod_builder_prop(&b, SPA_FORMAT_VIDEO_modifier, SPA_POD_PROP_FLAG_MANDATORY);
    spa_pod_builder_push_choice(&b, &choice, SPA_CHOICE_Enum, 0);
    spa_pod_builder_long(&b, int64_t(modifiers[0]));  // the default comes first and again among the rest
    for (const uint64_t m : modifiers) spa_pod_builder_long(&b, int64_t(m));
    spa_pod_builder_pop(&b, &choice);
    const spa_rectangle size{640, 480}, least{1, 1}, most{16384, 16384};
    const spa_fraction rate{0, 1}, slowest{0, 1}, fastest{1000, 1};
    spa_pod_builder_add(&b, SPA_FORMAT_VIDEO_size, SPA_POD_CHOICE_RANGE_Rectangle(&size, &least, &most),
                        SPA_FORMAT_VIDEO_framerate, SPA_POD_CHOICE_RANGE_Fraction(&rate, &slowest, &fastest), 0);
    return static_cast<const spa_pod*>(spa_pod_builder_pop(&b, &object));
}

bool Stream::available(std::string& why) {
    if (!gpu::start()) return why = "no EGL on the graphics card", false;
    const size_t a = gpu::modifiers(DRM_FORMAT_ARGB8888).size(), x = gpu::modifiers(DRM_FORMAT_XRGB8888).size();
    if (!a || !x) return why = "EGL knows no formats", false;
    pw_main_loop* loop = pw_main_loop_new(nullptr);
    pw_context* context = pw_context_new(pw_main_loop_get_loop(loop), nullptr, 0);
    pw_core* core = pw_context_connect(context, nullptr, 0);
    why = core ? "EGL offers " + std::to_string(a) + " and " + std::to_string(x) + " layouts, PipeWire answers" : "no PipeWire";
    pw_context_destroy(context);
    pw_main_loop_destroy(loop);
    return core;
}

Stream::Stream(uint32_t node, bool look) : look_(look) {
    static const pw_stream_events events = [] {
        pw_stream_events e{};
        e.version = PW_VERSION_STREAM_EVENTS;
        e.state_changed = onState;
        e.param_changed = onParam;
        e.process = onProcess;
        return e;
    }();
    loop_ = pw_thread_loop_new("probe", nullptr);
    context_ = pw_context_new(pw_thread_loop_get_loop(loop_), nullptr, 0);
    pw_thread_loop_start(loop_);
    pw_thread_loop_lock(loop_);
    core_ = pw_context_connect(context_, nullptr, 0);
    if (core_) {
        stream_ = pw_stream_new(core_, "portal-probe", pw_properties_new(PW_KEY_MEDIA_TYPE, "Video", PW_KEY_MEDIA_CATEGORY, "Capture", PW_KEY_MEDIA_ROLE, "Screen", "node.dont-fallback", "true", nullptr));
        pw_stream_add_listener(stream_, &hook_, &events, this);
        std::vector<uint8_t> room(65536);
        spa_pod_builder b = SPA_POD_BUILDER_INIT(room.data(), uint32_t(room.size()));
        const spa_pod* params[] = {offer(b, SPA_VIDEO_FORMAT_BGRA, gpu::modifiers(DRM_FORMAT_ARGB8888)),
                                   offer(b, SPA_VIDEO_FORMAT_BGRx, gpu::modifiers(DRM_FORMAT_XRGB8888))};
        // Without a node it stays alone: PipeWire must not pick a camera for us.
        pw_stream_connect(stream_, PW_DIRECTION_INPUT, node, node == PW_ID_ANY ? PW_STREAM_FLAG_NONE : PW_STREAM_FLAG_AUTOCONNECT, params, 2);
    } else seen_.error = "no PipeWire";
    pw_thread_loop_unlock(loop_);
}

Stream::~Stream() {
    pw_thread_loop_lock(loop_);
    if (stream_) pw_stream_destroy(stream_);
    if (core_) pw_core_disconnect(core_);
    pw_thread_loop_unlock(loop_);
    pw_thread_loop_stop(loop_);
    pw_context_destroy(context_);
    pw_thread_loop_destroy(loop_);
}

Stream::Seen Stream::seen() {
    pw_thread_loop_lock(loop_);
    const Seen out = seen_;
    pw_thread_loop_unlock(loop_);
    return out;
}

void Stream::onState(void* self, pw_stream_state, pw_stream_state now, const char* error) {
    auto* s = static_cast<Stream*>(self);
    s->seen_.state = pw_stream_state_as_string(now);
    if (error) s->seen_.error = error;
}

void Stream::onParam(void* self, uint32_t id, const spa_pod* param) {
    auto* s = static_cast<Stream*>(self);
    if (!param || id != SPA_PARAM_Format || spa_format_video_raw_parse(param, &s->format_) < 0) return;
    s->seen_.width = int(s->format_.size.width);
    s->seen_.height = int(s->format_.size.height);
    uint8_t room[1024];
    spa_pod_builder b = SPA_POD_BUILDER_INIT(room, sizeof room);
    const spa_pod* params[] = {
        static_cast<const spa_pod*>(spa_pod_builder_add_object(&b, SPA_TYPE_OBJECT_ParamBuffers, SPA_PARAM_Buffers, SPA_PARAM_BUFFERS_buffers,
                                                               SPA_POD_CHOICE_RANGE_Int(4, 2, 16), SPA_PARAM_BUFFERS_dataType, SPA_POD_CHOICE_FLAGS_Int(1 << SPA_DATA_DmaBuf))),
        static_cast<const spa_pod*>(spa_pod_builder_add_object(&b, SPA_TYPE_OBJECT_ParamMeta, SPA_PARAM_Meta, SPA_PARAM_META_type,
                                                               SPA_POD_Id(SPA_META_Header), SPA_PARAM_META_size, SPA_POD_Int(sizeof(spa_meta_header))))};
    pw_stream_update_params(s->stream_, params, 2);
}

void Stream::onProcess(void* self) {
    auto* s = static_cast<Stream*>(self);
    while (pw_buffer* buffer = pw_stream_dequeue_buffer(s->stream_)) {
        const spa_buffer* b = buffer->buffer;
        const auto* header = static_cast<const spa_meta_header*>(spa_buffer_find_meta_data(b, SPA_META_Header, sizeof(spa_meta_header)));
        const bool bad = (header && (header->flags & SPA_META_HEADER_FLAG_CORRUPTED)) || (b->datas[0].chunk->flags & SPA_CHUNK_FLAG_CORRUPTED);
        if (!bad && b->datas[0].type == SPA_DATA_DmaBuf) {
            ++s->seen_.frames;
            if (s->look_) {
                if (!s->gpu_) s->gpu_ = gpu::start();  // belongs to this thread
                std::vector<gpu::Plane> planes;
                for (uint32_t i = 0; i < b->n_datas; ++i) planes.push_back({int(b->datas[i].fd), b->datas[i].chunk->offset, uint32_t(b->datas[i].chunk->stride)});
                ++s->seen_.colours[gpu::middle(planes, s->seen_.width, s->seen_.height, fourccOf(s->format_.format), s->format_.modifier)];
            }
        }
        pw_stream_queue_buffer(s->stream_, buffer);
    }
}
