#include "ui.hpp"

#include "util.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>

namespace {

ImU32 hexColor(unsigned int rgb, int a = 255) {
    return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, a);
}

ImU32 withAlpha(ImU32 c, int a) {
    return (c & ~IM_COL32_A_MASK) | (static_cast<ImU32>(a) << IM_COL32_A_SHIFT);
}

ImU32 mixColor(ImU32 a, ImU32 b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    int ar = (a >> IM_COL32_R_SHIFT) & 0xFF, ag = (a >> IM_COL32_G_SHIFT) & 0xFF, ab = (a >> IM_COL32_B_SHIFT) & 0xFF;
    int br = (b >> IM_COL32_R_SHIFT) & 0xFF, bg = (b >> IM_COL32_G_SHIFT) & 0xFF, bb = (b >> IM_COL32_B_SHIFT) & 0xFF;
    return IM_COL32(static_cast<int>(ar + (br - ar) * t), static_cast<int>(ag + (bg - ag) * t), static_cast<int>(ab + (bb - ab) * t), 255);
}

ImU32 lighten(ImU32 c, float t) { return mixColor(c, IM_COL32(255, 255, 255, 255), t); }
ImU32 darken(ImU32 c, float t) { return mixColor(c, IM_COL32(0, 0, 0, 255), t); }

double nowSec() {
    return ImGui::GetTime();
}

}  // namespace

UI::UI(App& app, HWND hwnd, ID3D11Device* device) : app_(app), hwnd_(hwnd), device_(device) {
    st_.remember_login = app_.config().remember_login;
    st_.person_filter.limit = st_.person_limit;
    st_.att_filter.limit = st_.att_limit;
    std::string today = util::todayDate();
    std::string first = today.substr(0, 8) + "01";
    std::snprintf(st_.report_from, sizeof(st_.report_from), "%s", first.c_str());
    std::snprintf(st_.report_to, sizeof(st_.report_to), "%s", today.c_str());
    std::snprintf(st_.att_date_from, sizeof(st_.att_date_from), "%s", today.c_str());
    std::snprintf(st_.att_date_to, sizeof(st_.att_date_to), "%s", today.c_str());
    st_.att_filter.date_from = today;
    st_.att_filter.date_to = today;
}

UI::~UI() {
    stopSerial();
    clearTextures();
}

void UI::shutdown() {
    stopSerial();
    clearTextures();
}

void UI::clearTextures() {
    for (auto& kv : textures_) {
        if (kv.second.srv) kv.second.srv->Release();
    }
    textures_.clear();
}

void UI::loadFonts() {
    ImGuiIO& io = ImGui::GetIO();
    static ImVector<ImWchar> ranges;
    static bool built = false;
    if (!built) {
        ImFontGlyphRangesBuilder builder;
        builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
        builder.AddText("•–—→←↑↓✓✕×°±");
        builder.BuildRanges(&ranges);
        built = true;
    }
    auto add = [&](const char* file, float size) -> ImFont* {
        ImFont* f = io.Fonts->AddFontFromFileTTF(file, size, nullptr, ranges.Data);
        return f;
    };
    font_body_ = add("C:/Windows/Fonts/segoeui.ttf", 19.0f);
    font_body_sm_ = add("C:/Windows/Fonts/segoeui.ttf", 17.0f);
    font_semibold_ = add("C:/Windows/Fonts/seguisb.ttf", 19.0f);
    font_semibold_sm_ = add("C:/Windows/Fonts/seguisb.ttf", 17.0f);
    font_bold_sm_ = add("C:/Windows/Fonts/segoeuib.ttf", 18.0f);
    font_bold_ = add("C:/Windows/Fonts/segoeuib.ttf", 22.0f);
    font_h2_ = add("C:/Windows/Fonts/segoeuib.ttf", 26.0f);
    font_h1_ = add("C:/Windows/Fonts/segoeuib.ttf", 30.0f);
    font_big_ = add("C:/Windows/Fonts/segoeuib.ttf", 38.0f);
    font_huge_ = add("C:/Windows/Fonts/segoeuib.ttf", 50.0f);
    font_mono_ = add("C:/Windows/Fonts/consola.ttf", 17.0f);
    font_mono_lg_ = add("C:/Windows/Fonts/consolab.ttf", 24.0f);
    font_clock_ = add("C:/Windows/Fonts/segoeuib.ttf", 40.0f);
    if (!font_body_) font_body_ = io.Fonts->AddFontDefault();
    auto fb = [&](ImFont*& f) { if (!f) f = font_body_; };
    fb(font_body_sm_); fb(font_semibold_); fb(font_semibold_sm_); fb(font_bold_sm_); fb(font_bold_);
    fb(font_h2_); fb(font_h1_); fb(font_big_); fb(font_huge_); fb(font_mono_); fb(font_mono_lg_); fb(font_clock_);
    io.FontDefault = font_body_;
}

void UI::applyTheme() {
    const Config& cfg = app_.config();
    if (applied_theme_ == cfg.theme && applied_accent_ == cfg.accent && th_.accent != 0) return;
    applied_theme_ = cfg.theme;
    applied_accent_ = cfg.accent;
    bool dark = cfg.theme == "dark";
    th_ = Theme{};
    th_.dark = dark;

    unsigned int accentHex = 0x2563EB;
    if (cfg.accent == "emerald") accentHex = 0x059669;
    else if (cfg.accent == "violet") accentHex = 0x7C3AED;
    else if (cfg.accent == "amber") accentHex = 0xD97706;
    else if (cfg.accent == "rose") accentHex = 0xE11D48;
    th_.accent = hexColor(accentHex);
    th_.accentHover = dark ? lighten(th_.accent, 0.12f) : darken(th_.accent, 0.10f);
    th_.accentActive = dark ? lighten(th_.accent, 0.20f) : darken(th_.accent, 0.22f);

    if (!dark) {
        th_.sidebarBg = hexColor(0x0B1220);
        th_.sidebarHover = hexColor(0x162033);
        th_.sidebarText = hexColor(0xE2E8F0);
        th_.sidebarMuted = hexColor(0x94A3B8);
        th_.contentBg = hexColor(0xF1F5F9);
        th_.cardBg = hexColor(0xFFFFFF);
        th_.cardAlt = hexColor(0xF8FAFC);
        th_.border = hexColor(0xE2E8F0);
        th_.text = hexColor(0x0F172A);
        th_.textMuted = hexColor(0x64748B);
        th_.textFaint = hexColor(0x94A3B8);
        th_.logBg = hexColor(0x0F172A);
        th_.logText = hexColor(0xE2E8F0);
        th_.logMuted = hexColor(0x94A3B8);
        th_.footerBg = hexColor(0x0B1220);
        th_.footerText = hexColor(0xCBD5E1);
        th_.success = hexColor(0x16A34A);
        th_.warning = hexColor(0xD97706);
        th_.danger = hexColor(0xDC2626);
        th_.info = hexColor(0x2563EB);
        th_.violet = hexColor(0x7C3AED);
    } else {
        th_.sidebarBg = hexColor(0x080D18);
        th_.sidebarHover = hexColor(0x111A2E);
        th_.sidebarText = hexColor(0xE2E8F0);
        th_.sidebarMuted = hexColor(0x64748B);
        th_.contentBg = hexColor(0x0B1220);
        th_.cardBg = hexColor(0x111A2E);
        th_.cardAlt = hexColor(0x162033);
        th_.border = hexColor(0x1E293B);
        th_.text = hexColor(0xF1F5F9);
        th_.textMuted = hexColor(0x94A3B8);
        th_.textFaint = hexColor(0x64748B);
        th_.logBg = hexColor(0x080D18);
        th_.logText = hexColor(0xE2E8F0);
        th_.logMuted = hexColor(0x64748B);
        th_.footerBg = hexColor(0x080D18);
        th_.footerText = hexColor(0x94A3B8);
        th_.success = hexColor(0x4ADE80);
        th_.warning = hexColor(0xFBBF24);
        th_.danger = hexColor(0xF87171);
        th_.info = hexColor(0x60A5FA);
        th_.violet = hexColor(0xA78BFA);
    }
    th_.accentSoft = mixColor(th_.accent, th_.cardBg, dark ? 0.80f : 0.86f);
    th_.accentText = dark ? lighten(th_.accent, 0.25f) : th_.accent;
    th_.successSoft = mixColor(th_.success, th_.cardBg, 0.85f);
    th_.warningSoft = mixColor(th_.warning, th_.cardBg, 0.85f);
    th_.dangerSoft = mixColor(th_.danger, th_.cardBg, 0.85f);
    th_.infoSoft = mixColor(th_.info, th_.cardBg, 0.85f);
    th_.violetSoft = mixColor(th_.violet, th_.cardBg, 0.85f);

    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 0.0f;
    s.ChildRounding = 0.0f;
    s.FrameRounding = 10.0f;
    s.PopupRounding = 14.0f;
    s.ScrollbarRounding = 8.0f;
    s.GrabRounding = 8.0f;
    s.TabRounding = 8.0f;
    s.WindowPadding = ImVec2(0, 0);
    s.FramePadding = ImVec2(12, 9);
    s.ItemSpacing = ImVec2(10, 10);
    s.ItemInnerSpacing = ImVec2(8, 6);
    s.ScrollbarSize = 10.0f;
    s.GrabMinSize = 10.0f;
    s.FrameBorderSize = 1.0f;
    s.PopupBorderSize = 1.0f;
    s.WindowBorderSize = 0.0f;
    s.ChildBorderSize = 0.0f;

    auto& c = s.Colors;
    auto C4 = [](ImU32 v) { return ImGui::ColorConvertU32ToFloat4(v); };
    c[ImGuiCol_Text] = C4(th_.text);
    c[ImGuiCol_TextDisabled] = C4(th_.textFaint);
    c[ImGuiCol_WindowBg] = C4(th_.contentBg);
    c[ImGuiCol_ChildBg] = C4(IM_COL32(0, 0, 0, 0));
    c[ImGuiCol_PopupBg] = C4(th_.cardBg);
    c[ImGuiCol_Border] = C4(th_.border);
    c[ImGuiCol_BorderShadow] = C4(IM_COL32(0, 0, 0, 0));
    c[ImGuiCol_FrameBg] = C4(th_.cardAlt);
    c[ImGuiCol_FrameBgHovered] = C4(th_.cardAlt);
    c[ImGuiCol_FrameBgActive] = C4(th_.cardBg);
    c[ImGuiCol_TitleBg] = C4(th_.cardBg);
    c[ImGuiCol_TitleBgActive] = C4(th_.cardBg);
    c[ImGuiCol_TitleBgCollapsed] = C4(th_.cardBg);
    c[ImGuiCol_ScrollbarBg] = C4(IM_COL32(0, 0, 0, 0));
    c[ImGuiCol_ScrollbarGrab] = C4(withAlpha(th_.textMuted, 90));
    c[ImGuiCol_ScrollbarGrabHovered] = C4(withAlpha(th_.textMuted, 150));
    c[ImGuiCol_ScrollbarGrabActive] = C4(th_.accent);
    c[ImGuiCol_CheckMark] = C4(th_.accent);
    c[ImGuiCol_SliderGrab] = C4(th_.accent);
    c[ImGuiCol_SliderGrabActive] = C4(th_.accentHover);
    c[ImGuiCol_Button] = C4(th_.cardAlt);
    c[ImGuiCol_ButtonHovered] = C4(th_.accentSoft);
    c[ImGuiCol_ButtonActive] = C4(th_.accentSoft);
    c[ImGuiCol_Header] = C4(th_.accentSoft);
    c[ImGuiCol_HeaderHovered] = C4(th_.accentSoft);
    c[ImGuiCol_HeaderActive] = C4(th_.accentSoft);
    c[ImGuiCol_Separator] = C4(th_.border);
    c[ImGuiCol_SeparatorHovered] = C4(th_.accent);
    c[ImGuiCol_SeparatorActive] = C4(th_.accent);
    c[ImGuiCol_ModalWindowDimBg] = C4(IM_COL32(2, 6, 23, dark ? 180 : 120));
    c[ImGuiCol_TextSelectedBg] = C4(withAlpha(th_.accent, 70));
    c[ImGuiCol_NavCursor] = C4(th_.accent);
    c[ImGuiCol_TableHeaderBg] = C4(th_.cardAlt);
    c[ImGuiCol_TableBorderStrong] = C4(th_.border);
    c[ImGuiCol_TableBorderLight] = C4(th_.border);
    c[ImGuiCol_TableRowBg] = C4(IM_COL32(0, 0, 0, 0));
    c[ImGuiCol_TableRowBgAlt] = C4(IM_COL32(0, 0, 0, 0));
}

ImTextureID UI::texture(const std::string& rel_path) {
    if (rel_path.empty()) return 0;
    auto it = textures_.find(rel_path);
    if (it != textures_.end()) return it->second.failed ? 0 : static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(it->second.srv));
    TextureEntry e;
    std::string full = app_.uploadsDir() + "/" + rel_path;
    int w = 0, h = 0, ch = 0;
    unsigned char* data = stbi_load(full.c_str(), &w, &h, &ch, 4);
    if (!data || !device_ || w <= 0 || h <= 0) {
        if (data) stbi_image_free(data);
        e.failed = true;
        textures_[rel_path] = e;
        return 0;
    }
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = static_cast<UINT>(w);
    desc.Height = static_cast<UINT>(h);
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init{};
    init.pSysMem = data;
    init.SysMemPitch = static_cast<UINT>(w * 4);
    ID3D11Texture2D* tex = nullptr;
    HRESULT hr = device_->CreateTexture2D(&desc, &init, &tex);
    stbi_image_free(data);
    if (FAILED(hr) || !tex) {
        e.failed = true;
        textures_[rel_path] = e;
        return 0;
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    hr = device_->CreateShaderResourceView(tex, &srvDesc, &e.srv);
    tex->Release();
    if (FAILED(hr) || !e.srv) {
        e.failed = true;
        textures_[rel_path] = e;
        return 0;
    }
    e.w = w;
    e.h = h;
    textures_[rel_path] = e;
    return static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(e.srv));
}

void UI::drawText(ImDrawList* dl, ImFont* font, ImVec2 pos, ImU32 color, const std::string& text) {
    if (!font) font = font_body_;
    dl->AddText(font, font->FontSize, pos, color, text.c_str());
}

ImVec2 UI::textSize(ImFont* font, const std::string& text) {
    if (!font) font = font_body_;
    return font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, text.c_str());
}

void UI::drawCentered(ImDrawList* dl, ImFont* font, ImVec2 p, ImVec2 size, ImU32 color, const std::string& text) {
    ImVec2 ts = textSize(font, text);
    drawText(dl, font, ImVec2(p.x + (size.x - ts.x) * 0.5f, p.y + (size.y - ts.y) * 0.5f), color, text);
}

void UI::drawCard(ImDrawList* dl, ImVec2 p, ImVec2 size, float rounding, bool shadow, ImU32 bg, ImU32 border) {
    if (bg == 0) bg = th_.cardBg;
    if (border == 0) border = th_.border;
    ImVec2 p2(p.x + size.x, p.y + size.y);
    if (shadow) {
        ImU32 sh = th_.dark ? IM_COL32(0, 0, 0, 45) : IM_COL32(15, 23, 42, 10);
        dl->AddRectFilled(ImVec2(p.x, p.y + 3), ImVec2(p2.x, p2.y + 3), sh, rounding);
        dl->AddRectFilled(ImVec2(p.x + 1, p.y + 1), ImVec2(p2.x - 1, p2.y + 2), withAlpha(sh, th_.dark ? 28 : 6), rounding);
    }
    dl->AddRectFilled(p, p2, bg, rounding);
    dl->AddRect(p, p2, border, rounding, 0, 1.0f);
}

float UI::badgeWidth(const std::string& text, ImFont* font, float height) {
    if (!font) font = font_semibold_sm_;
    ImVec2 ts = textSize(font, text);
    return ts.x + 18.0f;
}

void UI::drawBadge(ImDrawList* dl, ImVec2 pos, const std::string& text, ImU32 bg, ImU32 fg, ImFont* font, float height) {
    if (!font) font = font_semibold_sm_;
    ImVec2 ts = textSize(font, text);
    float w = ts.x + 18.0f;
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + height), bg, height * 0.5f);
    drawText(dl, font, ImVec2(pos.x + 9.0f, pos.y + (height - ts.y) * 0.5f), fg, text);
}

void UI::statusColors(const std::string& status, ImU32& bg, ImU32& fg) {
    if (status == "Hadir" || status == "Aktif") { bg = th_.successSoft; fg = th_.success; }
    else if (status == "Terlambat") { bg = th_.warningSoft; fg = th_.warning; }
    else if (status == "Izin") { bg = th_.infoSoft; fg = th_.info; }
    else if (status == "Sakit") { bg = th_.violetSoft; fg = th_.violet; }
    else if (status == "Alpa") { bg = th_.dangerSoft; fg = th_.danger; }
    else { bg = th_.cardAlt; fg = th_.textMuted; }
}

void UI::drawAvatar(ImDrawList* dl, ImVec2 pos, float size, const std::string& name, const std::string& photo_rel, float rounding) {
    if (rounding < 0.0f) rounding = size * 0.5f;
    ImTextureID tex = texture(photo_rel);
    if (tex) {
        dl->AddImageRounded(tex, pos, ImVec2(pos.x + size, pos.y + size), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, rounding);
        return;
    }
    static const unsigned int palette[] = {0x2563EB, 0x059669, 0x7C3AED, 0xD97706, 0xE11D48, 0x0891B2, 0x4F46E5, 0xDB2777};
    unsigned int h = 2166136261u;
    for (unsigned char c : name) { h ^= c; h *= 16777619u; }
    ImU32 bg = hexColor(palette[h % (sizeof(palette) / sizeof(palette[0]))]);
    ImVec2 p2(pos.x + size, pos.y + size);
    dl->AddRectFilled(pos, p2, bg, rounding);
    dl->AddRectFilled(pos, ImVec2(p2.x, pos.y + size * 0.5f), lighten(bg, 0.10f), rounding, ImDrawFlags_RoundCornersTop);
    std::string initials;
    std::string cur;
    for (char c : name) {
        if (c == ' ') {
            if (!cur.empty() && initials.size() < 2) { initials.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(cur[0])))); cur.clear(); }
        } else if (c != '.' && c != ',') {
            cur.push_back(c);
        }
    }
    if (!cur.empty() && initials.size() < 2) initials.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(cur[0]))));
    if (initials.empty()) initials = "?";
    ImFont* f = font_bold_sm_;
    if (size >= 120) f = font_huge_;
    else if (size >= 72) f = font_big_;
    else if (size >= 48) f = font_bold_;
    else if (size >= 34) f = font_bold_sm_;
    ImVec2 ts = textSize(f, initials);
    drawText(dl, f, ImVec2(pos.x + (size - ts.x) * 0.5f, pos.y + (size - ts.y) * 0.5f), IM_COL32(255, 255, 255, 255), initials);
}

void UI::drawProgress(ImDrawList* dl, ImVec2 pos, float width, float height, double pct, ImU32 color) {
    pct = std::clamp(pct, 0.0, 100.0);
    dl->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), withAlpha(th_.textFaint, 45), height * 0.5f);
    float w = static_cast<float>(width * pct / 100.0);
    if (w > 0.5f) dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + height), color, height * 0.5f);
}

void UI::drawIcon(ImDrawList* dl, Icon icon, ImVec2 p, float size, ImU32 col, float thickness) {
    if (icon == Icon::None) return;
    float h = size * 0.5f;
    float t = thickness * std::max(0.85f, size / 18.0f);
    auto L = [&](float x1, float y1, float x2, float y2) { dl->AddLine(ImVec2(p.x + x1 * h, p.y + y1 * h), ImVec2(p.x + x2 * h, p.y + y2 * h), col, t); };
    auto R = [&](float x1, float y1, float x2, float y2, float r = 0.12f, bool fill = false) {
        ImVec2 a(p.x + x1 * h, p.y + y1 * h), b(p.x + x2 * h, p.y + y2 * h);
        if (fill) dl->AddRectFilled(a, b, col, r * h);
        else dl->AddRect(a, b, col, r * h, 0, t);
    };
    auto C = [&](float x, float y, float r, bool fill = false) {
        ImVec2 c(p.x + x * h, p.y + y * h);
        if (fill) dl->AddCircleFilled(c, r * h, col);
        else dl->AddCircle(c, r * h, col, 0, t);
    };
    auto Poly = [&](std::initializer_list<ImVec2> pts, bool closed = false, bool fill = false) {
        std::vector<ImVec2> v;
        for (auto& q : pts) v.push_back(ImVec2(p.x + q.x * h, p.y + q.y * h));
        if (fill) dl->AddConvexPolyFilled(v.data(), static_cast<int>(v.size()), col);
        else dl->AddPolyline(v.data(), static_cast<int>(v.size()), col, closed ? ImDrawFlags_Closed : 0, t);
    };
    auto Arc = [&](float x, float y, float r, float a0, float a1) {
        dl->PathArcTo(ImVec2(p.x + x * h, p.y + y * h), r * h, a0, a1, 20);
        dl->PathStroke(col, 0, t);
    };
    switch (icon) {
        case Icon::Dashboard:
            R(-0.78f, -0.78f, -0.12f, -0.12f, 0.16f, true);
            R(0.12f, -0.78f, 0.78f, -0.12f, 0.16f, true);
            R(-0.78f, 0.12f, -0.12f, 0.78f, 0.16f, true);
            R(0.12f, 0.12f, 0.78f, 0.78f, 0.16f, true);
            break;
        case Icon::Scan:
            R(-0.82f, -0.56f, 0.12f, 0.56f, 0.16f, false);
            R(-0.56f, -0.22f, -0.14f, 0.22f, 0.08f, true);
            Arc(0.16f, 0.0f, 0.34f, -0.75f, 0.75f);
            Arc(0.16f, 0.0f, 0.62f, -0.75f, 0.75f);
            break;
        case Icon::Person:
        case Icon::User:
            C(0.0f, -0.34f, 0.34f);
            Arc(0.0f, 0.78f, 0.62f, 3.45f, 5.98f);
            break;
        case Icon::People:
            C(-0.28f, -0.34f, 0.28f);
            Arc(-0.28f, 0.66f, 0.52f, 3.45f, 5.98f);
            C(0.48f, -0.18f, 0.24f);
            Arc(0.48f, 0.72f, 0.44f, 3.55f, 5.85f);
            break;
        case Icon::List:
            for (float y : {-0.56f, 0.0f, 0.56f}) {
                C(-0.62f, y, 0.10f, true);
                L(-0.32f, y, 0.72f, y);
            }
            break;
        case Icon::Chart:
            R(-0.72f, 0.02f, -0.42f, 0.68f, 0.06f, true);
            R(-0.22f, -0.42f, 0.08f, 0.68f, 0.06f, true);
            R(0.28f, -0.16f, 0.58f, 0.68f, 0.06f, true);
            L(-0.82f, 0.76f, 0.82f, 0.76f);
            break;
        case Icon::Sliders:
            for (float y : {-0.56f, 0.0f, 0.56f}) L(-0.78f, y, 0.78f, y);
            C(-0.24f, -0.56f, 0.18f, true);
            C(0.34f, 0.0f, 0.18f, true);
            C(-0.42f, 0.56f, 0.18f, true);
            break;
        case Icon::Logout:
            Poly({{-0.18f, -0.72f}, {-0.72f, -0.72f}, {-0.72f, 0.72f}, {-0.18f, 0.72f}});
            L(-0.12f, 0.0f, 0.76f, 0.0f);
            Poly({{0.38f, -0.34f}, {0.76f, 0.0f}, {0.38f, 0.34f}});
            break;
        case Icon::Search:
            C(-0.18f, -0.18f, 0.48f);
            L(0.18f, 0.18f, 0.74f, 0.74f);
            break;
        case Icon::Plus:
            L(-0.66f, 0.0f, 0.66f, 0.0f);
            L(0.0f, -0.66f, 0.0f, 0.66f);
            break;
        case Icon::Edit:
            L(-0.62f, 0.62f, 0.48f, -0.48f);
            L(-0.62f, 0.62f, -0.72f, 0.72f);
            L(0.30f, -0.66f, 0.66f, -0.30f);
            L(0.48f, -0.48f, 0.66f, -0.30f);
            break;
        case Icon::Trash:
            L(-0.66f, -0.48f, 0.66f, -0.48f);
            L(-0.22f, -0.48f, -0.16f, -0.72f);
            L(0.22f, -0.48f, 0.16f, -0.72f);
            L(-0.16f, -0.72f, 0.16f, -0.72f);
            R(-0.50f, -0.34f, 0.50f, 0.72f, 0.12f, false);
            L(-0.18f, -0.08f, -0.18f, 0.46f);
            L(0.18f, -0.08f, 0.18f, 0.46f);
            break;
        case Icon::Close:
            L(-0.58f, -0.58f, 0.58f, 0.58f);
            L(0.58f, -0.58f, -0.58f, 0.58f);
            break;
        case Icon::Check:
            Poly({{-0.68f, 0.04f}, {-0.18f, 0.54f}, {0.72f, -0.54f}});
            break;
        case Icon::Warning:
            Poly({{0.0f, -0.76f}, {0.82f, 0.68f}, {-0.82f, 0.68f}}, true);
            L(0.0f, -0.26f, 0.0f, 0.22f);
            C(0.0f, 0.46f, 0.09f, true);
            break;
        case Icon::Info:
            C(0.0f, 0.0f, 0.76f);
            L(0.0f, -0.06f, 0.0f, 0.46f);
            C(0.0f, -0.42f, 0.09f, true);
            break;
        case Icon::Clock:
            C(0.0f, 0.0f, 0.76f);
            L(0.0f, 0.0f, 0.0f, -0.46f);
            L(0.0f, 0.0f, 0.38f, 0.18f);
            break;
        case Icon::Calendar:
            R(-0.74f, -0.56f, 0.74f, 0.72f, 0.14f, false);
            L(-0.74f, -0.20f, 0.74f, -0.20f);
            L(-0.38f, -0.82f, -0.38f, -0.46f);
            L(0.38f, -0.82f, 0.38f, -0.46f);
            C(-0.34f, 0.18f, 0.08f, true);
            C(0.0f, 0.18f, 0.08f, true);
            C(0.34f, 0.18f, 0.08f, true);
            C(-0.34f, 0.46f, 0.08f, true);
            C(0.0f, 0.46f, 0.08f, true);
            break;
        case Icon::Download:
            L(0.0f, -0.72f, 0.0f, 0.26f);
            Poly({{-0.34f, -0.08f}, {0.0f, 0.28f}, {0.34f, -0.08f}});
            Poly({{-0.72f, 0.26f}, {-0.72f, 0.72f}, {0.72f, 0.72f}, {0.72f, 0.26f}});
            break;
        case Icon::Upload:
            L(0.0f, 0.28f, 0.0f, -0.72f);
            Poly({{-0.34f, -0.38f}, {0.0f, -0.74f}, {0.34f, -0.38f}});
            Poly({{-0.72f, 0.26f}, {-0.72f, 0.72f}, {0.72f, 0.72f}, {0.72f, 0.26f}});
            break;
        case Icon::Refresh:
            Arc(0.0f, 0.0f, 0.66f, -2.5f, 2.1f);
            Poly({{0.28f, -0.68f}, {0.64f, -0.38f}, {0.24f, -0.18f}});
            break;
        case Icon::ChevronLeft:
            Poly({{0.28f, -0.62f}, {-0.34f, 0.0f}, {0.28f, 0.62f}});
            break;
        case Icon::ChevronRight:
            Poly({{-0.28f, -0.62f}, {0.34f, 0.0f}, {-0.28f, 0.62f}});
            break;
        case Icon::ChevronDown:
            Poly({{-0.62f, -0.26f}, {0.0f, 0.36f}, {0.62f, -0.26f}});
            break;
        case Icon::Database:
        case Icon::Mysql:
            dl->AddEllipse(ImVec2(p.x, p.y - 0.46f * h), ImVec2(0.62f * h, 0.22f * h), col, 0, 0, t);
            dl->AddEllipse(ImVec2(p.x, p.y + 0.46f * h), ImVec2(0.62f * h, 0.22f * h), col, 0, 0, t);
            dl->AddEllipse(ImVec2(p.x, p.y), ImVec2(0.62f * h, 0.22f * h), col, 0, 0, t);
            L(-0.62f, -0.46f, -0.62f, 0.46f);
            L(0.62f, -0.46f, 0.62f, 0.46f);
            if (icon == Icon::Mysql) {
                dl->AddCircleFilled(ImVec2(p.x + 0.42f * h, p.y + 0.58f * h), 0.16f * h, col);
            }
            break;
        case Icon::Excel:
            R(-0.58f, -0.74f, 0.58f, 0.74f, 0.14f, false);
            L(-0.24f, -0.30f, 0.24f, 0.30f);
            L(0.24f, -0.30f, -0.24f, 0.30f);
            break;
        case Icon::Palette:
            C(0.0f, 0.0f, 0.74f);
            C(-0.30f, -0.26f, 0.11f, true);
            C(0.08f, -0.38f, 0.11f, true);
            C(0.36f, -0.06f, 0.11f, true);
            C(-0.08f, 0.28f, 0.11f, true);
            break;
        case Icon::Shield:
            Poly({{0.0f, -0.78f}, {0.66f, -0.50f}, {0.58f, 0.20f}, {0.0f, 0.78f}, {-0.58f, 0.20f}, {-0.66f, -0.50f}}, true);
            Poly({{-0.26f, 0.0f}, {-0.04f, 0.22f}, {0.34f, -0.20f}});
            break;
        case Icon::Camera:
            R(-0.78f, -0.42f, 0.78f, 0.62f, 0.16f, false);
            R(-0.28f, -0.64f, 0.28f, -0.42f, 0.08f, false);
            C(0.0f, 0.10f, 0.28f);
            break;
        case Icon::Wifi:
            C(0.0f, 0.56f, 0.12f, true);
            Arc(0.0f, 0.56f, 0.42f, -2.36f, -0.78f);
            Arc(0.0f, 0.56f, 0.78f, -2.36f, -0.78f);
            Arc(0.0f, 0.56f, 1.12f, -2.36f, -0.78f);
            break;
        case Icon::Card:
            R(-0.78f, -0.52f, 0.78f, 0.52f, 0.16f, false);
            R(-0.52f, -0.22f, -0.14f, 0.14f, 0.06f, true);
            L(0.10f, -0.14f, 0.52f, -0.14f);
            L(0.10f, 0.14f, 0.40f, 0.14f);
            break;
        case Icon::Play:
            Poly({{-0.42f, -0.64f}, {0.66f, 0.0f}, {-0.42f, 0.64f}}, true, true);
            break;
        case Icon::Pause:
            R(-0.52f, -0.62f, -0.14f, 0.62f, 0.06f, true);
            R(0.14f, -0.62f, 0.52f, 0.62f, 0.06f, true);
            break;
        case Icon::Fullscreen:
            Poly({{-0.72f, -0.30f}, {-0.72f, -0.72f}, {-0.30f, -0.72f}});
            Poly({{0.30f, -0.72f}, {0.72f, -0.72f}, {0.72f, -0.30f}});
            Poly({{0.72f, 0.30f}, {0.72f, 0.72f}, {0.30f, 0.72f}});
            Poly({{-0.30f, 0.72f}, {-0.72f, 0.72f}, {-0.72f, 0.30f}});
            break;
        case Icon::Volume:
        case Icon::VolumeOff:
            Poly({{-0.72f, -0.22f}, {-0.40f, -0.22f}, {-0.08f, -0.56f}, {-0.08f, 0.56f}, {-0.40f, 0.22f}, {-0.72f, 0.22f}}, true, true);
            if (icon == Icon::Volume) {
                Arc(0.02f, 0.0f, 0.34f, -0.85f, 0.85f);
                Arc(0.02f, 0.0f, 0.62f, -0.85f, 0.85f);
            } else {
                L(0.24f, -0.28f, 0.72f, 0.28f);
                L(0.72f, -0.28f, 0.24f, 0.28f);
            }
            break;
        case Icon::Eye:
        case Icon::EyeOff:
            dl->AddBezierCubic(ImVec2(p.x - 0.78f * h, p.y), ImVec2(p.x - 0.34f * h, p.y - 0.62f * h), ImVec2(p.x + 0.34f * h, p.y - 0.62f * h), ImVec2(p.x + 0.78f * h, p.y), col, t);
            dl->AddBezierCubic(ImVec2(p.x - 0.78f * h, p.y), ImVec2(p.x - 0.34f * h, p.y + 0.62f * h), ImVec2(p.x + 0.34f * h, p.y + 0.62f * h), ImVec2(p.x + 0.78f * h, p.y), col, t);
            C(0.0f, 0.0f, 0.24f);
            if (icon == Icon::EyeOff) L(-0.72f, 0.72f, 0.72f, -0.72f);
            break;
        case Icon::ArrowRight:
            L(-0.72f, 0.0f, 0.72f, 0.0f);
            Poly({{0.28f, -0.42f}, {0.72f, 0.0f}, {0.28f, 0.42f}});
            break;
        case Icon::Menu:
            L(-0.68f, -0.48f, 0.68f, -0.48f);
            L(-0.68f, 0.0f, 0.68f, 0.0f);
            L(-0.68f, 0.48f, 0.68f, 0.48f);
            break;
        case Icon::School:
            Poly({{-0.82f, -0.10f}, {0.0f, -0.78f}, {0.82f, -0.10f}});
            Poly({{-0.62f, -0.10f}, {-0.62f, 0.72f}, {0.62f, 0.72f}, {0.62f, -0.10f}});
            R(-0.16f, 0.24f, 0.16f, 0.72f, 0.04f, false);
            L(-0.36f, 0.10f, -0.36f, 0.10f);
            break;
        case Icon::Lock:
            R(-0.56f, -0.06f, 0.56f, 0.72f, 0.14f, false);
            Arc(0.0f, -0.06f, 0.38f, 3.14159f, 6.28318f);
            C(0.0f, 0.30f, 0.10f, true);
            break;
        case Icon::Print:
            R(-0.42f, -0.76f, 0.42f, -0.34f, 0.06f, false);
            R(-0.74f, -0.34f, 0.74f, 0.34f, 0.12f, false);
            R(-0.42f, 0.34f, 0.42f, 0.76f, 0.06f, false);
            break;
        case Icon::Filter:
            Poly({{-0.72f, -0.58f}, {0.72f, -0.58f}, {0.16f, 0.04f}, {0.16f, 0.68f}, {-0.16f, 0.48f}, {-0.16f, 0.04f}}, true);
            break;
        case Icon::More:
            C(-0.52f, 0.0f, 0.13f, true);
            C(0.0f, 0.0f, 0.13f, true);
            C(0.52f, 0.0f, 0.13f, true);
            break;
        case Icon::CheckCircle:
            C(0.0f, 0.0f, 0.76f);
            Poly({{-0.36f, 0.02f}, {-0.08f, 0.30f}, {0.40f, -0.26f}});
            break;
        case Icon::XCircle:
            C(0.0f, 0.0f, 0.76f);
            L(-0.30f, -0.30f, 0.30f, 0.30f);
            L(0.30f, -0.30f, -0.30f, 0.30f);
            break;
        case Icon::External:
            Poly({{-0.72f, -0.24f}, {-0.72f, 0.72f}, {0.24f, 0.72f}, {0.24f, 0.24f}});
            L(0.0f, 0.0f, 0.72f, -0.72f);
            Poly({{0.24f, -0.72f}, {0.72f, -0.72f}, {0.72f, -0.24f}});
            break;
        case Icon::Save:
            R(-0.72f, -0.72f, 0.72f, 0.72f, 0.12f, false);
            R(-0.40f, -0.72f, 0.34f, -0.28f, 0.04f, false);
            R(-0.42f, 0.08f, 0.42f, 0.72f, 0.04f, false);
            break;
        case Icon::Folder:
            Poly({{-0.78f, -0.52f}, {-0.20f, -0.52f}, {0.02f, -0.28f}, {0.78f, -0.28f}, {0.78f, 0.62f}, {-0.78f, 0.62f}}, true);
            break;
        case Icon::Bolt:
            Poly({{0.18f, -0.82f}, {-0.52f, 0.10f}, {-0.04f, 0.10f}, {-0.20f, 0.82f}, {0.52f, -0.14f}, {0.04f, -0.14f}}, true, true);
            break;
        default:
            break;
    }
}

bool UI::uiButton(const char* label, ImVec2 size, BtnStyle style, Icon icon, bool disabled) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    ImGui::PushID(static_cast<int>(pos.x));
    ImGui::PushID(static_cast<int>(pos.y));
    bool clicked = ImGui::InvisibleButton("##btn", size);
    bool hovered = ImGui::IsItemHovered() && !disabled;
    bool active = ImGui::IsItemActive() && !disabled;
    ImGui::PopID();
    ImGui::PopID();
    ImGui::PopID();
    if (disabled) clicked = false;
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

    ImU32 bg = th_.accent, hoverBg = th_.accentHover, activeBg = th_.accentActive, fg = IM_COL32(255, 255, 255, 255), border = 0;
    switch (style) {
        case BtnStyle::Primary: break;
        case BtnStyle::Secondary: bg = th_.cardBg; hoverBg = th_.cardAlt; activeBg = th_.cardAlt; fg = th_.text; border = th_.border; break;
        case BtnStyle::Ghost: bg = IM_COL32(0, 0, 0, 0); hoverBg = th_.cardAlt; activeBg = th_.cardAlt; fg = th_.textMuted; break;
        case BtnStyle::Danger: bg = th_.danger; hoverBg = darken(th_.danger, 0.12f); activeBg = darken(th_.danger, 0.22f); fg = IM_COL32(255, 255, 255, 255); break;
        case BtnStyle::DangerSoft: bg = th_.dangerSoft; hoverBg = mixColor(th_.danger, th_.cardBg, 0.78f); activeBg = mixColor(th_.danger, th_.cardBg, 0.72f); fg = th_.danger; break;
        case BtnStyle::Warning: bg = th_.warning; hoverBg = darken(th_.warning, 0.10f); activeBg = darken(th_.warning, 0.20f); fg = IM_COL32(255, 255, 255, 255); break;
        case BtnStyle::Dark: bg = th_.sidebarBg; hoverBg = th_.sidebarHover; activeBg = th_.sidebarHover; fg = IM_COL32(255, 255, 255, 255); break;
        case BtnStyle::Success: bg = th_.success; hoverBg = darken(th_.success, 0.10f); activeBg = darken(th_.success, 0.20f); fg = IM_COL32(255, 255, 255, 255); break;
        case BtnStyle::AccentSoft: bg = th_.accentSoft; hoverBg = mixColor(th_.accent, th_.cardBg, 0.76f); activeBg = mixColor(th_.accent, th_.cardBg, 0.70f); fg = th_.accentText; break;
    }
    if (disabled) { bg = th_.cardAlt; hoverBg = bg; activeBg = bg; fg = th_.textFaint; border = th_.border; }
    else if (active) bg = activeBg;
    else if (hovered) bg = hoverBg;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = pos, p2(pos.x + size.x, pos.y + size.y);
    float rounding = std::min(10.0f, size.y * 0.36f);
    if (!disabled && (style == BtnStyle::Primary || style == BtnStyle::Danger || style == BtnStyle::Warning || style == BtnStyle::Success)) {
        dl->AddRectFilled(ImVec2(p.x, p.y + 2.0f), ImVec2(p2.x, p2.y + 2.0f), withAlpha(bg, 45), rounding);
    }
    if ((bg & IM_COL32_A_MASK) != 0) dl->AddRectFilled(p, p2, bg, rounding);
    if (border) dl->AddRect(p, p2, border, rounding, 0, 1.0f);

    ImFont* f = font_semibold_;
    std::string text = label ? label : "";
    ImVec2 ts = textSize(f, text);
    float iconSize = icon != Icon::None ? std::min(18.0f, size.y * 0.48f) : 0.0f;
    float gap = (icon != Icon::None && !text.empty()) ? 8.0f : 0.0f;
    float total = ts.x + (icon != Icon::None ? iconSize + gap : 0.0f);
    float startX = p.x + (size.x - total) * 0.5f;
    float cy = p.y + size.y * 0.5f;
    if (icon != Icon::None) drawIcon(dl, icon, ImVec2(startX + iconSize * 0.5f, cy), iconSize, fg);
    if (!text.empty()) drawText(dl, f, ImVec2(startX + (icon != Icon::None ? iconSize + gap : 0.0f), cy - ts.y * 0.5f), fg, text);
    return clicked;
}

bool UI::uiIconButton(Icon icon, const char* tooltip, float size, BtnStyle style, bool disabled) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(static_cast<int>(pos.x));
    ImGui::PushID(static_cast<int>(pos.y));
    bool clicked = ImGui::InvisibleButton("##ibtn", ImVec2(size, size));
    bool hovered = ImGui::IsItemHovered() && !disabled;
    bool active = ImGui::IsItemActive() && !disabled;
    ImGui::PopID();
    ImGui::PopID();
    if (disabled) clicked = false;
    if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (tooltip && *tooltip) ImGui::SetTooltip("%s", tooltip);
    }
    ImU32 bg = IM_COL32(0, 0, 0, 0), fg = th_.textMuted, border = 0;
    if (style == BtnStyle::Secondary) { bg = th_.cardBg; fg = th_.text; border = th_.border; }
    else if (style == BtnStyle::DangerSoft) { bg = th_.dangerSoft; fg = th_.danger; }
    else if (style == BtnStyle::AccentSoft) { bg = th_.accentSoft; fg = th_.accentText; }
    else if (style == BtnStyle::Dark) { bg = th_.sidebarBg; fg = IM_COL32(255, 255, 255, 255); }
    if (disabled) { fg = th_.textFaint; }
    else if (active) bg = (style == BtnStyle::Ghost) ? th_.border : darken(bg, 0.10f);
    else if (hovered) bg = (style == BtnStyle::Ghost) ? th_.cardAlt : mixColor(bg, th_.text, 0.08f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = pos, p2(pos.x + size, pos.y + size);
    if ((bg & IM_COL32_A_MASK) != 0) dl->AddRectFilled(p, p2, bg, 9.0f);
    if (border) dl->AddRect(p, p2, border, 9.0f, 0, 1.0f);
    drawIcon(dl, icon, ImVec2(p.x + size * 0.5f, p.y + size * 0.5f), size * 0.52f, fg);
    return clicked;
}

bool UI::uiInput(const char* label, const char* hint, char* buf, size_t buf_size, float width, ImGuiInputTextFlags flags) {
    ImVec2 startPos = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    ImGui::PushID(static_cast<int>(startPos.x));
    ImGui::PushID(static_cast<int>(startPos.y));
    if (label && *label) {
        ImGui::PushFont(font_semibold_sm_);
        ImGui::PushStyleColor(ImGuiCol_Text, th_.textMuted);
        ImGui::TextUnformatted(label);
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImVec2 cur = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(ImVec2(startPos.x, cur.y - 2.0f));
    }
    ImGui::SetNextItemWidth(width);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, th_.cardAlt);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, th_.cardAlt);
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, th_.cardBg);
    ImGui::PushStyleColor(ImGuiCol_Border, th_.border);
    ImGui::PushStyleColor(ImGuiCol_Text, th_.text);
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, th_.textFaint);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12, 9));
    bool changed = ImGui::InputTextWithHint("##in", hint ? hint : "", buf, buf_size, flags);
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(6);
    ImGui::PopID();
    ImGui::PopID();
    ImGui::PopID();
    return changed;
}

bool UI::uiCombo(const char* label, const std::vector<std::string>& items, int& index, float width) {
    ImVec2 startPos = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    ImGui::PushID(static_cast<int>(startPos.x));
    ImGui::PushID(static_cast<int>(startPos.y));
    if (label && *label) {
        ImGui::PushFont(font_semibold_sm_);
        ImGui::PushStyleColor(ImGuiCol_Text, th_.textMuted);
        ImGui::TextUnformatted(label);
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImVec2 cur = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(ImVec2(startPos.x, cur.y - 2.0f));
    }
    if (index < 0 || index >= static_cast<int>(items.size())) index = 0;
    const char* preview = items.empty() ? "" : items[index].c_str();
    ImGui::SetNextItemWidth(width);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, th_.cardAlt);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, th_.cardAlt);
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, th_.cardBg);
    ImGui::PushStyleColor(ImGuiCol_Border, th_.border);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, th_.cardBg);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12, 9));
    bool changed = false;
    if (ImGui::BeginCombo("##combo", preview)) {
        for (int i = 0; i < static_cast<int>(items.size()); ++i) {
            bool selected = (i == index);
            if (ImGui::Selectable(items[i].c_str(), selected)) {
                if (i != index) { index = i; changed = true; }
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(5);
    ImGui::PopID();
    ImGui::PopID();
    ImGui::PopID();
    return changed;
}

bool UI::uiToggle(const char* label, bool* value) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 ts = textSize(font_body_, label);
    ImVec2 size(46.0f + 10.0f + ts.x, 28.0f);
    ImGui::PushID(label);
    ImGui::PushID(static_cast<int>(pos.x));
    ImGui::PushID(static_cast<int>(pos.y));
    bool clicked = ImGui::InvisibleButton("##toggle", size);
    bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();
    ImGui::PopID();
    ImGui::PopID();
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (clicked) *value = !*value;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 bg = *value ? th_.accent : withAlpha(th_.textFaint, 110);
    dl->AddRectFilled(pos, ImVec2(pos.x + 46.0f, pos.y + 28.0f), bg, 14.0f);
    float kx = *value ? pos.x + 46.0f - 14.0f : pos.x + 14.0f;
    dl->AddCircleFilled(ImVec2(kx, pos.y + 14.0f), 11.0f, IM_COL32(255, 255, 255, 255));
    drawText(dl, font_body_, ImVec2(pos.x + 56.0f, pos.y + (28.0f - ts.y) * 0.5f), th_.text, label);
    return clicked;
}

bool UI::uiCheckbox(const char* label, bool* value) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 ts = textSize(font_body_, label);
    ImVec2 size(22.0f + 8.0f + ts.x, 26.0f);
    ImGui::PushID(label);
    ImGui::PushID(static_cast<int>(pos.x));
    ImGui::PushID(static_cast<int>(pos.y));
    bool clicked = ImGui::InvisibleButton("##check", size);
    bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();
    ImGui::PopID();
    ImGui::PopID();
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (clicked) *value = !*value;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a = pos, b(pos.x + 22.0f, pos.y + 22.0f);
    if (*value) {
        dl->AddRectFilled(a, b, th_.accent, 5.0f);
        drawIcon(dl, Icon::Check, ImVec2(pos.x + 11.0f, pos.y + 11.0f), 14.0f, IM_COL32(255, 255, 255, 255), 2.2f);
    } else {
        dl->AddRectFilled(a, b, th_.cardAlt, 5.0f);
        dl->AddRect(a, b, th_.border, 5.0f, 0, 1.0f);
    }
    drawText(dl, font_body_, ImVec2(pos.x + 30.0f, pos.y + (26.0f - ts.y) * 0.5f), th_.text, label);
    return clicked;
}

bool UI::uiTab(const char* label, bool active, ImVec2 size) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    ImGui::PushID(static_cast<int>(pos.x));
    ImGui::PushID(static_cast<int>(pos.y));
    bool clicked = ImGui::InvisibleButton("##tab", size);
    bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();
    ImGui::PopID();
    ImGui::PopID();
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p2(pos.x + size.x, pos.y + size.y);
    ImU32 bg = active ? th_.accentSoft : (hovered ? th_.cardAlt : IM_COL32(0, 0, 0, 0));
    ImU32 fg = active ? th_.accentText : th_.textMuted;
    if ((bg & IM_COL32_A_MASK) != 0) dl->AddRectFilled(pos, p2, bg, 9.0f);
    drawCentered(dl, active ? font_semibold_ : font_body_, pos, size, fg, label);
    return clicked;
}

bool UI::beginModal(const char* id, const char* title, ImVec2 size) {
    ImGui::SetNextWindowSize(size, ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, th_.cardBg);
    ImGui::PushStyleColor(ImGuiCol_Border, th_.border);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 16.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24, 20));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    if (!ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(2);
        return false;
    }
    ImVec2 wp = ImGui::GetWindowPos();
    ImVec2 ws = ImGui::GetWindowSize();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawText(dl, font_bold_, ImVec2(wp.x + 24.0f, wp.y + 18.0f), th_.text, title);
    ImGui::SetCursorScreenPos(ImVec2(wp.x + ws.x - 24.0f - 30.0f, wp.y + 14.0f));
    if (uiIconButton(Icon::Close, "Tutup", 30.0f, BtnStyle::Ghost)) ImGui::CloseCurrentPopup();
    dl->AddLine(ImVec2(wp.x + 24.0f, wp.y + 56.0f), ImVec2(wp.x + ws.x - 24.0f, wp.y + 56.0f), th_.border, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 24.0f, wp.y + 70.0f));
    return true;
}

void UI::endModal() {
    ImGui::EndPopup();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

void UI::toast(const std::string& msg, int type) {
    ToastMsg t;
    t.msg = msg;
    t.type = type;
    t.until = nowSec() + 3.8;
    st_.toasts.push_back(t);
    if (st_.toasts.size() > 4) st_.toasts.erase(st_.toasts.begin());
}

void UI::drawToasts() {
    double now = nowSec();
    st_.toasts.erase(std::remove_if(st_.toasts.begin(), st_.toasts.end(), [now](const ToastMsg& t) { return t.until <= now; }), st_.toasts.end());
    if (st_.toasts.empty()) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float y = ds.y - 54.0f;
    for (int i = static_cast<int>(st_.toasts.size()) - 1; i >= 0; --i) {
        const auto& t = st_.toasts[i];
        ImU32 col = th_.info;
        Icon ic = Icon::Info;
        if (t.type == 1) { col = th_.success; ic = Icon::CheckCircle; }
        else if (t.type == 2) { col = th_.warning; ic = Icon::Warning; }
        else if (t.type == 3) { col = th_.danger; ic = Icon::XCircle; }
        ImVec2 ts = textSize(font_semibold_, t.msg);
        float w = std::min(ts.x + 64.0f, ds.x - 60.0f);
        float h = 44.0f;
        ImVec2 p(ds.x - w - 24.0f, y - h);
        dl->AddRectFilled(ImVec2(p.x, p.y + 3.0f), ImVec2(p.x + w, p.y + h + 3.0f), IM_COL32(0, 0, 0, 60), 12.0f);
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), th_.dark ? hexColor(0x1E293B) : hexColor(0x0F172A), 12.0f);
        dl->AddRectFilled(ImVec2(p.x, p.y), ImVec2(p.x + 5.0f, p.y + h), col, 12.0f, ImDrawFlags_RoundCornersLeft);
        drawIcon(dl, ic, ImVec2(p.x + 28.0f, p.y + h * 0.5f), 18.0f, col);
        drawText(dl, font_semibold_, ImVec2(p.x + 48.0f, p.y + (h - ts.y) * 0.5f), IM_COL32(241, 245, 249, 255), t.msg);
        y -= h + 10.0f;
    }
}

void UI::drawPageHeader(const char* title, const char* subtitle) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    drawText(dl, font_h1_, p, th_.text, title);
    drawText(dl, font_body_sm_, ImVec2(p.x, p.y + 36.0f), th_.textMuted, subtitle);
    ImGui::Dummy(ImVec2(10.0f, 58.0f));
}

void UI::drawStatCard(ImVec2 pos, ImVec2 size, const char* title, const std::string& value, const std::string& sub, Icon icon, ImU32 color) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawCard(dl, pos, size);
    ImU32 soft = mixColor(color, th_.cardBg, th_.dark ? 0.80f : 0.86f);
    ImVec2 ip(pos.x + 16.0f, pos.y + 16.0f);
    dl->AddRectFilled(ip, ImVec2(ip.x + 38.0f, ip.y + 38.0f), soft, 10.0f);
    drawIcon(dl, icon, ImVec2(ip.x + 19.0f, ip.y + 19.0f), 19.0f, color);
    drawText(dl, font_semibold_sm_, ImVec2(pos.x + 64.0f, pos.y + 14.0f), th_.textMuted, title);
    drawText(dl, font_big_, ImVec2(pos.x + 16.0f, pos.y + 44.0f), th_.text, value);
    if (!sub.empty()) drawText(dl, font_body_sm_, ImVec2(pos.x + 16.0f, pos.y + size.y - 28.0f), th_.textMuted, sub);
}
