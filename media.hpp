#pragma once
#include <gst/app/gstappsink.h>
#include <gst/video/video.h>
#include <lua.hpp>

struct Stream {
    GstElement *pipeline = nullptr, *sink = nullptr;
    bool running = false, loop = false;
    void close() {
        if (pipeline) {
            gst_element_set_state(pipeline, GST_STATE_NULL);
            gst_object_unref(pipeline);
        }
        if (sink)
            gst_object_unref(sink);
        pipeline = nullptr;
        sink = nullptr;
        running = false;
    }
    ~Stream() { close(); }
    void video(const std::string &path) {
        close();
        loop = true;
        if (!fs::is_regular_file(path)) {
            std::cerr << "Select a local video file\n";
            return;
        }
        pipeline = gst_element_factory_make("playbin", nullptr);
        sink = gst_element_factory_make("appsink", nullptr);
        if (!pipeline || !sink) {
            close();
            return;
        }
        gst_object_ref_sink(sink);
        char *uri = g_filename_to_uri(path.c_str(), nullptr, nullptr);
        auto caps = gst_caps_from_string("video/x-raw,format=RGBA");
        g_object_set(sink, "caps", caps, "max-buffers", 2u, "drop", TRUE, "sync", TRUE, nullptr);
        g_object_set(pipeline, "uri", uri, "video-sink", sink, "flags", 1, nullptr);
        g_free(uri);
        gst_caps_unref(caps);
    }
    void audio() {
        close();
        loop = false;
        GError *error = nullptr;
        pipeline = gst_parse_launch(
            "pulsesrc device=@DEFAULT_MONITOR@ buffer-time=80000 latency-time=20000 ! audioconvert "
            "! audioresample ! audio/x-raw,format=F32LE,channels=1,rate=16000 ! appsink name=out "
            "max-buffers=1 drop=true sync=false",
            &error);
        if (error) {
            std::cerr << error->message << '\n';
            g_error_free(error);
            close();
            return;
        }
        sink = gst_bin_get_by_name(GST_BIN(pipeline), "out");
    }
    void active(bool value) {
        if (!pipeline || running == value)
            return;
        running = value;
        gst_element_set_state(pipeline, value ? GST_STATE_PLAYING : GST_STATE_PAUSED);
    }
    GstSample *next() {
        if (!pipeline || !running)
            return nullptr;
        auto bus = gst_element_get_bus(pipeline);
        while (auto msg = gst_bus_pop(bus)) {
            bool failed = GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR;
            if (failed) {
                GError *error = nullptr;
                gst_message_parse_error(msg, &error, nullptr);
                std::cerr << "GStreamer: " << error->message << '\n';
                g_error_free(error);
            } else if (loop && GST_MESSAGE_TYPE(msg) == GST_MESSAGE_EOS) {
                failed = !gst_element_seek_simple(
                    pipeline, GST_FORMAT_TIME,
                    GstSeekFlags(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT), 0);
            }
            gst_message_unref(msg);
            if (failed) {
                close();
                break;
            }
        }
        gst_object_unref(bus);
        return sink ? gst_app_sink_try_pull_sample(GST_APP_SINK(sink), 0) : nullptr;
    }
    float volume(float prev) {
        auto sample = next();
        if (!sample)
            return prev * .90f;
        GstMapInfo data{};
        auto buf = gst_sample_get_buffer(sample);
        float sum = 0;
        if (gst_buffer_map(buf, &data, GST_MAP_READ)) {
            auto values = reinterpret_cast<float *>(data.data);
            size_t n = data.size / sizeof(float);
            for (size_t i = 0; i < n; ++i)
                sum += values[i] * values[i];
            sum = std::sqrt(sum / std::max<size_t>(1, n));
            gst_buffer_unmap(buf, &data);
        }
        gst_sample_unref(sample);
        return std::max(prev * .84f, std::min(1.f, sum * 5.f));
    }
    void update(GLuint tex, Size &s) {
        auto sample = next();
        if (!sample)
            return;
        GstVideoInfo info;
        GstVideoFrame f{};
        if (gst_video_info_from_caps(&info, gst_sample_get_caps(sample)) &&
            gst_video_frame_map(&f, &info, gst_sample_get_buffer(sample), GST_MAP_READ)) {
            glBindTexture(GL_TEXTURE_2D, tex);
            if (s.w != info.width || s.h != info.height) {
                s = {info.width, info.height};
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, s.w, s.h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                             nullptr);
            }
            glPixelStorei(GL_UNPACK_ROW_LENGTH, GST_VIDEO_FRAME_PLANE_STRIDE(&f, 0) / 4);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, s.w, s.h, GL_RGBA, GL_UNSIGNED_BYTE,
                            GST_VIDEO_FRAME_PLANE_DATA(&f, 0));
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            gst_video_frame_unmap(&f);
        }
        gst_sample_unref(sample);
    }
};

struct ScriptLayer {
    lua_State *state = nullptr;
    Drawing data{};
    size_t bytes = 0;
    void reset() {
        if (state)
            lua_close(state);
        state = nullptr;
        bytes = 0;
    }
    ~ScriptLayer() { reset(); }
    static void *allocate(void *context, void *ptr, size_t old, size_t size) {
        auto &used = static_cast<ScriptLayer *>(context)->bytes;
        if (!ptr)
            old = 0;
        if (!size) {
            used -= old;
            std::free(ptr);
            return nullptr;
        }
        if (used - old + size > 4 * 1024 * 1024)
            return nullptr;
        auto p = std::realloc(ptr, size);
        if (p)
            used = used - old + size;
        return p;
    }
    static int put(lua_State *l) {
        auto &cells = static_cast<ScriptLayer *>(lua_touserdata(l, lua_upvalueindex(1)))->data;
        int x = luaL_checkint(l, 1), y = luaL_checkint(l, 2);
        auto str = luaL_checkstring(l, 3);
        if (y >= 0 && y < rows && x >= 0)
            for (; x < columns && *str; ++str, ++x)
                if (*str >= 32 && *str <= 126)
                    cells[y * columns + x] = *str - 32;
        return 0;
    }
    void limit() {
        lua_sethook(
            state, [](lua_State *l, lua_Debug *) { luaL_error(l, "instruction budget exceeded"); },
            LUA_MASKCOUNT, 250000);
    }
    void failure() {
        std::cerr << "Lua: " << lua_tostring(state, -1) << '\n';
        reset();
    }
    void open(const std::string &path) {
        reset();
        if (!fs::is_regular_file(path) || fs::file_size(path) > 128 * 1024)
            return;
        state = lua_newstate(allocate, this);
        if (!state)
            return;
        luaL_requiref(state, "math", luaopen_math, 1);
        lua_pop(state, 1);
        lua_pushlightuserdata(state, this);
        lua_pushcclosure(state, put, 1);
        lua_setglobal(state, "put");
        limit();
        if (luaL_loadfilex(state, path.c_str(), "t") || lua_pcall(state, 0, 0, 0))
            failure();
    }
    const Drawing &draw(float t, float cpu, float ram, float audio) {
        data.fill(0);
        if (state) {
            limit();
            lua_getglobal(state, "draw");
            for (float v : {t, cpu, ram, audio})
                lua_pushnumber(state, v);
            if (lua_pcall(state, 4, 0, 0))
                failure();
        }
        return data;
    }
};
