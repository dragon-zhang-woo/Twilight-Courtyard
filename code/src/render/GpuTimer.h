#pragma once
#include <glad/glad.h>
#include <array>
#include <cstddef>
#include <vector>

// Timestamps bracket contiguous work. Never wait for an outstanding GPU query.
class GpuTimer {
public:
    enum Pass { Shadow, Geometry, Occlusion, Lighting, Forward, Bloom, ToneMap, FXAA, Count };
    static constexpr const char* names[Count] = {
        "Shadow", "G-Buffer", "SSAO", "Lighting", "Forward", "Bloom", "Tone map", "FXAA"
    };
    GpuTimer() = default;
    GpuTimer(const GpuTimer&) = delete;
    GpuTimer& operator=(const GpuTimer&) = delete;
    ~GpuTimer() { shutdown(); }
    void init(size_t capacity = 2) {
        shutdown();
        slots.assign(capacity, Slot{});
        cursor = 0;
        reset();
        GLint bits = 0;
        glGetQueryiv(GL_TIMESTAMP,GL_QUERY_COUNTER_BITS,&bits);
        supported = bits >= 32;
        if (supported) for (auto& slot : slots) glGenQueries(Count+1,slot.ids);
    }
    void shutdown() {
        if (supported) for(auto& slot : slots) glDeleteQueries(Count+1,slot.ids);
        supported = false;
    }
    void begin() {
        if (!supported) return;
        cursor = (cursor + 1) % slots.size();
        auto& slot = slots[cursor];
        collect(slot);
        if (slot.pending) return;
        glQueryCounter(slot.ids[0],GL_TIMESTAMP);
    }
    void end(Pass p) {
        auto& slot = slots[cursor];
        if (!supported || slot.pending) return;
        glQueryCounter(slot.ids[p+1], GL_TIMESTAMP);
        if (p == FXAA) slot.pending = true;
    }
    void collectCompleted() {
        if (supported) for (auto& slot : slots) collect(slot);
    }
    void reset() {
        samples = 0;
        total.fill(0);
        for (auto& slot : slots) slot.pending = false;
    }
    std::array<double,Count> smooth{}, total{};
    size_t samples = 0;
    bool supported = false;
private:
    struct Slot { GLuint ids[Count+1]{}; bool pending=false; };
    void collect(Slot& slot) {
        if (slot.pending) {
            GLint ready = 0;
            glGetQueryObjectiv(slot.ids[Count],GL_QUERY_RESULT_AVAILABLE,&ready);
            if (!ready) return;
            GLuint64 stamps[Count+1];
            for (int i=0; i<=Count; ++i)
                glGetQueryObjectui64v(slot.ids[i], GL_QUERY_RESULT, &stamps[i]);
            slot.pending = false;
            if (stamps[Count] >= stamps[0] && stamps[Count]-stamps[0] < 1000000000ULL) {
                for (int i=0; i<Count; ++i) {
                    double ms = double(stamps[i+1]-stamps[i])*1e-6;
                    smooth[i] = samples ? 0.9*smooth[i]+0.1*ms : ms;
                    total[i] += ms;
                }
                ++samples;
            }
        }
    }
    std::vector<Slot> slots;
    size_t cursor = 0;
};
