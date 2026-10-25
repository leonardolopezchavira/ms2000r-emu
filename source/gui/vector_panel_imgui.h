// vector_panel_imgui.h - VPanel::Backend on an ImGui draw list (the standalone's thin GUI). Items are ImGui
// InvisibleButtons, so the panel behaves in the standalone exactly as before VST3-2.
#pragma once
#include "imgui.h"
#include "vector_panel.h"
#include <cmath>

namespace VPanel {

struct ImGuiBackend final : Backend {
    ImDrawList* dl = nullptr;
    ImFont* f = nullptr;
    std::function<void(ImVec2, ImVec2)> lcdFn;

    static ImVec2 I(V2 v) { return ImVec2(v.x, v.y); }
    void rectFilled(V2 a, V2 b, uint32_t col, float r) override { dl->AddRectFilled(I(a), I(b), col, r); }
    void rect(V2 a, V2 b, uint32_t col, float r, float t) override { dl->AddRect(I(a), I(b), col, r, 0, t); }
    void circleFilled(V2 c, float r, uint32_t col, int seg) override { dl->AddCircleFilled(I(c), r, col, seg); }
    void circle(V2 c, float r, uint32_t col, int seg, float t) override { dl->AddCircle(I(c), r, col, seg, t); }
    void line(V2 a, V2 b, uint32_t col, float t) override { dl->AddLine(I(a), I(b), col, t); }
    V2 textSize(float px, const char* t) override { const ImVec2 s = f->CalcTextSizeA(px, 1e9f, 0.0f, t); return V2(s.x, s.y); }
    void text(V2 p, float px, uint32_t col, const char* t) override { dl->AddText(f, px, I(p), col, t); }
    Item item(const char* id, V2 a, V2 b) override
    {
        ImGui::SetCursorScreenPos(I(a));
        ImGui::InvisibleButton(id, ImVec2(b.x - a.x, b.y - a.y));
        const ImGuiIO& io = ImGui::GetIO();
        Item it;
        it.active = ImGui::IsItemActive();
        it.hovered = ImGui::IsItemHovered();
        it.dblClick = it.hovered && ImGui::IsMouseDoubleClicked(0);
        it.shift = io.KeyShift;
        it.dragY = it.active ? io.MouseDelta.y : 0.0f;
        it.wheel = it.hovered ? io.MouseWheel : 0.0f;
        return it;
    }
    void tooltip(const char* t) override { ImGui::SetTooltip("%s", t); }
    void lcd(V2 a, V2 b) override { if (lcdFn) lcdFn(I(a), I(b)); }

    // VISUAL-1 -------------------------------------------------------------------------------------------------
    static uint32_t lerp(uint32_t c0, uint32_t c1, float t)
    {
        t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
        uint32_t o = 0;
        for (int sh = 0; sh < 32; sh += 8) {
            const float x = float((c0 >> sh) & 255) + (float((c1 >> sh) & 255) - float((c0 >> sh) & 255)) * t;
            o |= uint32_t(int(x + 0.5f)) << sh;
        }
        return o;
    }
    // A vertical gradient: the shape is drawn by ImGui (anti-aliased rounded corners) and its vertices recoloured
    // by height; the fringe vertices keep their own coverage alpha.
    void rectGrad(V2 a, V2 b, uint32_t top, uint32_t bottom, float r) override
    {
        const int v0 = dl->VtxBuffer.Size;
        dl->AddRectFilled(I(a), I(b), IM_COL32_WHITE, r);
        const float h = b.y - a.y > 0.0f ? b.y - a.y : 1.0f;
        for (int i = v0; i < dl->VtxBuffer.Size; ++i) {
            ImDrawVert& v = dl->VtxBuffer[i];
            const uint32_t c = lerp(top, bottom, (v.pos.y - a.y) / h);
            const uint32_t cov = (v.col >> 24) & 255;
            v.col = (c & 0x00FFFFFFu) | (((((c >> 24) & 255) * cov) / 255) << 24);
        }
    }
    // A radial gradient as a mesh of rings round the focus (inner colour there, outer at r + |focus - c|), clipped to
    // the circle, with a one-pixel fringe ring fading to alpha 0 for a smooth edge.
    void circleGrad(V2 c, float r, uint32_t inner, uint32_t outer, V2 f, int seg) override
    {
        if (r <= 0.5f) return;
        seg = seg < 12 ? 12 : seg > 64 ? 64 : seg;
        const int rings = r < 8.0f ? 3 : r < 20.0f ? 5 : 8;
        const float dx = f.x - c.x, dy = f.y - c.y, maxd = r + std::sqrt(dx * dx + dy * dy);
        const int nv = 1 + seg * (rings + 1), ni = seg * 3 + seg * rings * 6;
        dl->PrimReserve(ni, nv);
        const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
        const ImDrawIdx base = ImDrawIdx(dl->_VtxCurrentIdx);
        dl->PrimWriteVtx(ImVec2(f.x, f.y), uv, inner);
        for (int k = 0; k < seg; ++k) {
            const float an = 6.2831853f * float(k) / float(seg), ux = std::cos(an), uy = std::sin(an);
            // where the ray from the focus meets the circle: |f + t u - c| = r
            const float bq = dx * ux + dy * uy, cq = dx * dx + dy * dy - r * r;
            const float tEdge = -bq + std::sqrt((std::max)(0.0f, bq * bq - cq));
            for (int j = 1; j <= rings; ++j) {
                const float t = tEdge * float(j) / float(rings);
                dl->PrimWriteVtx(ImVec2(f.x + ux * t, f.y + uy * t), uv, lerp(inner, outer, t / maxd));
            }
            const float te = tEdge + 0.75f;   // the fringe
            const uint32_t ce = lerp(inner, outer, tEdge / maxd);
            dl->PrimWriteVtx(ImVec2(f.x + ux * te, f.y + uy * te), uv, ce & 0x00FFFFFFu);
        }
        const int per = rings + 1;
        for (int k = 0; k < seg; ++k) {
            const int k2 = (k + 1) % seg;
            const ImDrawIdx a0 = ImDrawIdx(base + 1 + k * per), b0 = ImDrawIdx(base + 1 + k2 * per);
            dl->PrimWriteIdx(base); dl->PrimWriteIdx(a0); dl->PrimWriteIdx(b0);
            for (int j = 0; j < rings; ++j) {
                const ImDrawIdx p0 = ImDrawIdx(a0 + j), p1 = ImDrawIdx(a0 + j + 1), q0 = ImDrawIdx(b0 + j), q1 = ImDrawIdx(b0 + j + 1);
                dl->PrimWriteIdx(p0); dl->PrimWriteIdx(p1); dl->PrimWriteIdx(q1);
                dl->PrimWriteIdx(p0); dl->PrimWriteIdx(q1); dl->PrimWriteIdx(q0);
            }
        }
    }
};

} // namespace VPanel
