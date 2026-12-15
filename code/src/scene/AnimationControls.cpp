#include "scene/AnimationControls.h"
#include <imgui.h>

void AnimationControls::draw(const char* behavior) {
    Animator& a = animator;
    if (!a.clipCount()) {
        ImGui::TextDisabled("Animation unavailable");
        return;
    }
    ImGui::PushID(this);
    ImGui::Checkbox(behavior, &automatic);
    ImGui::SameLine();
    ImGui::Checkbox("Pause", &a.paused);
    ImGui::TextDisabled("%d bones   /   %d clips", a.boneCount(), a.clipCount());
    ImGui::PushItemWidth(-6.f * ImGui::GetFontSize());
    if (ImGui::BeginCombo("Clip", a.clipName(a.currentClip()).c_str())) {
        for (int i = 0; i < a.clipCount(); ++i) {
            ImGui::PushID(i);
            if (ImGui::Selectable(a.clipName(i).c_str(), i == a.currentClip())) {
                automatic = false;
                // Explicit selection while paused previews frame zero immediately.
                if (a.paused) {
                    a.playClip(i, true);
                    a.seekSeconds(0.f);
                } else a.crossfadeTo(i, fade);
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ImGui::SliderFloat("Speed", &a.speed, .1f, 3.f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Fade", &fade, 0.f, 2.f, "%.2f s", ImGuiSliderFlags_AlwaysClamp);
    float time = a.timeSeconds();
    const float end = a.durationSeconds();
    auto preview = [&](float t) {
        automatic = false;
        a.paused = true;
        a.seekSeconds(t);
    };
    if (ImGui::SliderFloat("Timeline", &time, 0.f, end, "%.3f s", ImGuiSliderFlags_AlwaysClamp))
        preview(time);
    ImGui::PopItemWidth();
    if (ImGui::Button("Replay")) {
        automatic = false;
        a.seekSeconds(0.f);
        a.paused = false;
    }
    ImGui::SameLine();
    if (ImGui::Button("-1 frame")) preview(time - 1.f / 30.f);
    ImGui::SameLine();
    if (ImGui::Button("+1 frame")) preview(time + 1.f / 30.f);
    ImGui::SameLine();
    ImGui::TextDisabled("30 Hz");
    ImGui::Text("%.2f / %.2f s   %3.0f%%", a.timeSeconds(), end,
                end > 0.f ? 100.f * a.timeSeconds() / end : 0.f);
    if (a.sourceClip() >= 0)
        ImGui::Text("%s -> %s", a.clipName(a.sourceClip()).c_str(), a.clipName(a.currentClip()).c_str());
    ImGui::TextDisabled("Target weight");
    ImGui::SameLine();
    ImGui::ProgressBar(a.blendWeight(), ImVec2(-1.f, 0.f));
    ImGui::PopID();
}
