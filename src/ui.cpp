// The trainer menu: its own borderless window (D3D11 + Dear ImGui). The widgets follow the shadcn/ui look
// (cards, switches, badges, buttons, toasts) with Lucide icons.
#include "ui.hpp"

#include <d3d11.h>
#include <dwmapi.h>
#include <shellapi.h>

#define VITRAINER_VERSION "v1.0.0"
#define VITRAINER_URL "https://github.com/IkBrian/VI-Trainer"

#include <algorithm>
#include <initializer_list>
#include <atomic>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "features.hpp"
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "imgui_internal.h"
#include "runtime.hpp"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace ui {
namespace {

const unsigned char kLucideFont[] = {
#include "lucide_font.inc"
};

// ---------- Lucide icons (codepoints from lucide-static 1.93.0) ----------
struct Icon {
    char s[4];
};
constexpr Icon icon(unsigned cp) {
    return {{static_cast<char>(0xE0 | (cp >> 12)), static_cast<char>(0x80 | ((cp >> 6) & 0x3F)), static_cast<char>(0x80 | (cp & 0x3F)), 0}};
}
constexpr ImWchar kIconRanges[] = {0xE000, 0xE5FF, 0};
namespace ic {
constexpr Icon user = icon(0xe19f), map_pin = icon(0xe111), car = icon(0xe1d5), warehouse = icon(0xe3e6), sun = icon(0xe178),
               settings = icon(0xe154), shield = icon(0xe158), heart = icon(0xe0f2), zap = icon(0xe1b4), navigation = icon(0xe123),
               wrench = icon(0xe1b1), rotate = icon(0xe148), gauge = icon(0xe1bf), clock = icon(0xe087), rain = icon(0xe08e),
               power = icon(0xe140), search = icon(0xe151), x = icon(0xe1b2), save = icon(0xe14d), trash = icon(0xe18e),
               check = icon(0xe06c), alert = icon(0xe193), move = icon(0xe2e5), cloud = icon(0xe088), lightning = icon(0xe08c),
               wind = icon(0xe1b0), fog = icon(0xe214), drizzle = icon(0xe08a), hail = icon(0xe08b), snow = icon(0xe165),
               sunrise = icon(0xe179), sunset = icon(0xe17a), moon = icon(0xe11e), rocket = icon(0xe286), keyboard = icon(0xe284),
               folder = icon(0xe0d7), timer = icon(0xe1e0), cloud_sun = icon(0xe216), swords = icon(0xe2b4), cash = icon(0xe052),
               crosshair = icon(0xe0ac), package = icon(0xe129), users = icon(0xe1a4), arrow_up = icon(0xe04a), lightbulb = icon(0xe1c2), activity = icon(0xe038),
               sparkles = icon(0xe412), droplet = icon(0xe0b4), flame = icon(0xe0d2), chart = icon(0xe2a3), key = icon(0xe0fd),
               door_open = icon(0xe3d6), door_closed = icon(0xe3d5), lightbulb_off = icon(0xe208), bell = icon(0xe059), bell_off = icon(0xe05a);
}

// ---------- GTA VI palette: Leonida night purple, Vice City pink, sunset orange ----------
ImVec4 rgb(int hex, float a = 1.0f) {
    return ImVec4(((hex >> 16) & 0xFF) / 255.0f, ((hex >> 8) & 0xFF) / 255.0f, (hex & 0xFF) / 255.0f, a);
}
// The GTA VI palette: Deep Violet #3B146B, Purple #7B208F, Magenta #C9349B, Coral Pink #F36A78, Coral #F87572,
// Orange #FF9B55, Warm Yellow #FFB458. Surfaces are darker violets so text stays readable.
const ImVec4 kViolet = rgb(0x3b146b), kPurple = rgb(0x7b208f), kMagenta = rgb(0xc9349b), kCoralPink = rgb(0xf36a78),
             kCoral = rgb(0xf87572), kOrange = rgb(0xff9b55), kYellow = rgb(0xffb458);
const ImVec4 kPage = rgb(0x12081f), kCard = rgb(0x1c0d33), kRaised = rgb(0x281347), kAccentBg = rgb(0x351862);
const ImVec4 kBorder = rgb(0x3a1d63), kText = rgb(0xfff4ee), kMuted = rgb(0xc3abd8), kInk = rgb(0x1d0a33);  // ink: text on the gradient
const ImVec4 kBrand = kCoralPink, kBrandHover = kCoral;
const ImVec4 kDanger = rgb(0xff5a6e), kGood = rgb(0x4fe0a6), kWarn = kYellow;

ImU32 col(const ImVec4& c, float alpha = 1.0f) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w * alpha)); }
ImVec4 lerp(const ImVec4& a, const ImVec4& b, float t) { return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t); }

// A rounded rectangle filled with a gradient through the given stops (left to right, or top to bottom).
// ImGui has no rounded gradients, so it draws a white rounded rect and recolours its vertices,
// keeping each vertex's own alpha (the anti-aliased edge).
void gradient_rect(ImDrawList* dl, ImVec2 a, ImVec2 b, std::initializer_list<ImVec4> stops, float rounding, float alpha = 1.0f, bool vertical = false) {
    const int start = dl->VtxBuffer.Size;
    dl->AddRectFilled(a, b, IM_COL32_WHITE, rounding);
    const std::vector<ImVec4> c(stops);
    for (int i = start; i < dl->VtxBuffer.Size; ++i) {
        ImDrawVert& v = dl->VtxBuffer[i];
        const float span = vertical ? b.y - a.y : b.x - a.x;
        const float t = std::clamp(span > 0 ? ((vertical ? v.pos.y - a.y : v.pos.x - a.x) / span) : 0.0f, 0.0f, 1.0f) * (c.size() - 1);
        const std::size_t k = std::min(static_cast<std::size_t>(t), c.size() - 2);
        ImVec4 out = lerp(c[k], c[k + 1], t - k);
        out.w = alpha * ((v.col >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f;
        v.col = ImGui::ColorConvertFloat4ToU32(out);
    }
}
void sunset(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, float alpha = 1.0f) { gradient_rect(dl, a, b, {kMagenta, kCoralPink, kOrange}, rounding, alpha); }

constexpr float kWidth = 1080, kHeight = 640, kSidebar = 228, kHeader = 72;

HWND g_window{}, g_game{};
ID3D11Device* g_device{};
ID3D11DeviceContext* g_context{};
IDXGISwapChain* g_swap{};
ID3D11RenderTargetView* g_target{};
ImFont *g_body{}, *g_bold{}, *g_title{}, *g_small{}, *g_icon{};
bool g_visible{}, g_drag_zone{}, g_quit{};

// game connection
bool g_started{}, g_gave_up{};
bool g_preview{};  // preview.exe: no game, sample values for screenshots
ULONGLONG g_image_seen{}, g_first_try{};

enum class Page { Player, Weapons, Teleport, Vehicles, Spawner, World, Settings };
Page g_page = Page::Player;

// ---------- toast (sonner-style), one per new status line ----------
std::string g_toast, g_last_status;
ULONGLONG g_toast_at{};

void draw_toast() {
    const std::string s = rt::status();
    if (s != g_last_status) {
        g_last_status = s;
        g_toast = s;
        g_toast_at = GetTickCount64();
    }
    const float age = (GetTickCount64() - g_toast_at) / 1000.0f;
    if (g_toast.empty() || age > 4.0f) return;
    const float alpha = age < 0.15f ? age / 0.15f : age > 3.6f ? (4.0f - age) / 0.4f : 1.0f;
    const float slide = age < 0.15f ? (1 - age / 0.15f) * 12 : 0;
    bool bad = false;
    for (const char* word : {"Couldn't", "isn't", "imed out", "refused", "first", "No room", "Gave up", "failed"})
        bad = bad || g_toast.find(word) != std::string::npos;
    auto* dl = ImGui::GetForegroundDrawList();
    const float w = 340;
    const ImVec2 text = g_small->CalcTextSizeA(g_small->FontSize, FLT_MAX, w - 60, g_toast.c_str());
    const float h = std::max(48.0f, text.y + 28);
    const ImVec2 a(kWidth - w - 18, kHeight - h - 18 + slide), b(kWidth - 18, kHeight - 18 + slide);
    dl->AddRectFilled(ImVec2(a.x, a.y + 3), ImVec2(b.x, b.y + 5), col(rgb(0x000000, 0.45f), alpha), 10);  // shadow
    dl->AddRectFilled(a, b, col(kCard, alpha), 10);
    dl->AddRect(a, b, col(kBorder, alpha), 10);
    dl->AddText(g_icon, 16, ImVec2(a.x + 16, a.y + h / 2 - 8), col(bad ? kWarn : kGood, alpha), bad ? ic::alert.s : ic::check.s);
    dl->AddText(g_small, g_small->FontSize, ImVec2(a.x + 44, a.y + (h - text.y) / 2), col(kText, alpha), g_toast.c_str(), nullptr, w - 60);
}

// ---------- components ----------

enum class Variant { Default, Secondary, Outline, Destructive, Ghost };

bool item_disabled() { return (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0; }

// shadcn <Button> with an optional leading icon; a label starting with "##" draws only the icon
bool button(const char* label, Variant v = Variant::Secondary, float width = 0, const Icon* lead = nullptr, float height = 36) {
    ImGui::PushID(label);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const char* end = ImGui::FindRenderedTextEnd(label);
    ImFont* font = v == Variant::Default ? g_bold : g_body;
    const float label_w = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0, label, end).x;
    const float content = label_w + (lead ? (label_w > 0 ? 24.0f : 16.0f) : 0.0f);
    const float w = width > 0 ? width : content + 32;
    const bool pressed = ImGui::InvisibleButton("##b", ImVec2(w, height));
    const bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive(), disabled = item_disabled();
    const float fade = disabled ? 0.45f : 1.0f;
    ImVec4 bg{0, 0, 0, 0}, fg = kText, border{0, 0, 0, 0};
    switch (v) {
        case Variant::Default: fg = kInk; break;  // drawn as the sunset gradient below
        case Variant::Secondary: bg = hovered ? kAccentBg : kRaised; break;
        case Variant::Outline: bg = hovered ? kRaised : ImVec4(0, 0, 0, 0), border = kBorder; break;
        case Variant::Destructive: bg = rgb(0xff5a5f, hovered ? 0.3f : 0.16f), fg = kDanger; break;
        case Variant::Ghost: bg = hovered ? kRaised : ImVec4(0, 0, 0, 0), fg = hovered ? kText : kMuted; break;
    }
    if (held) bg.w *= 0.8f;
    auto* dl = ImGui::GetWindowDrawList();
    const ImVec2 b(p.x + w, p.y + height);
    if (v == Variant::Default && disabled) {  // flat when it can't be pressed, so it doesn't look active
        dl->AddRectFilled(p, b, col(kRaised), 7);
        fg = kMuted;
    } else if (v == Variant::Default) {
        sunset(dl, p, b, 7, fade * (held ? 0.85f : 1.0f));
        if (hovered && !disabled) dl->AddRectFilled(p, b, col(rgb(0xffffff), 0.10f), 7);
    } else if (bg.w > 0) {
        dl->AddRectFilled(p, b, col(bg, fade), 7);
    }
    if (border.w > 0) dl->AddRect(p, b, col(border, fade), 7);
    float x = p.x + (w - content) / 2;
    if (lead) {
        dl->AddText(g_icon, 16, ImVec2(x, p.y + (height - 16) / 2), col(fg, fade), lead->s);
        x += 24;
    }
    if (label_w > 0) dl->AddText(font, font->FontSize, ImVec2(x, p.y + (height - font->FontSize) / 2 - 1), col(fg, fade), label, end);
    ImGui::PopID();
    return pressed && !disabled;
}

// shadcn <Badge>
void badge(const char* text, const ImVec4& color, bool dot = false) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const ImVec2 size = g_small->CalcTextSizeA(g_small->FontSize, FLT_MAX, 0, text);
    const float w = size.x + 18 + (dot ? 12 : 0), h = 22;
    auto* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), col(color, 0.12f), h / 2);
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), col(color, 0.35f), h / 2);
    float x = p.x + 9;
    if (dot) {
        dl->AddCircleFilled(ImVec2(x + 3, p.y + h / 2), 3.5f, col(color));
        x += 12;
    }
    dl->AddText(g_small, g_small->FontSize, ImVec2(x, p.y + (h - size.y) / 2), col(color), text);
    ImGui::Dummy(ImVec2(w, h));
}

// a settings row: title + description on the left, shadcn <Switch> on the right. Returns true when flipped.
bool switch_row(const char* label, const char* description, std::atomic<bool>& value, bool divider = true) {
    ImGui::PushID(label);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float row = ImGui::GetContentRegionAvail().x, height = description ? 46.0f : 34.0f;
    const bool clicked = ImGui::InvisibleButton("##row", ImVec2(row, height)) && !item_disabled();
    bool v = value.load();
    if (clicked) value = v = !v;
    const bool hovered = ImGui::IsItemHovered();
    const float fade = item_disabled() ? 0.45f : 1.0f;
    auto* dl = ImGui::GetWindowDrawList();
    const float ty = description ? p.y + 4 : p.y + (height - g_body->FontSize) / 2;
    dl->AddText(g_body, g_body->FontSize, ImVec2(p.x, ty), col(kText, fade), label);
    if (description) dl->AddText(g_small, g_small->FontSize, ImVec2(p.x, ty + 22), col(kMuted, fade), description);
    const float sw = 42, sh = 24;
    const ImVec2 a(p.x + row - sw, p.y + (height - sh) / 2), b(a.x + sw, a.y + sh);
    if (v) sunset(dl, a, b, sh / 2, fade);
    else dl->AddRectFilled(a, b, col(hovered ? kAccentBg : kRaised, fade), sh / 2);
    if (!v) dl->AddRect(a, b, col(kBorder, fade), sh / 2);
    dl->AddCircleFilled(ImVec2(v ? b.x - sh / 2 : a.x + sh / 2, a.y + sh / 2), sh / 2 - 3, col(v ? rgb(0xffffff) : kMuted, fade));
    if (divider) {
        ImGui::Dummy(ImVec2(0, 2));
        const ImVec2 q = ImGui::GetCursorScreenPos();
        dl->AddLine(ImVec2(q.x, q.y - 6), ImVec2(q.x + row, q.y - 6), col(kBorder, 0.6f));
    }
    ImGui::PopID();
    return clicked;
}

int g_preview_scroll{-2};  // preview only: scroll position to start at (0 = bottom), -2 = off
float g_force_height{};    // set by card_pair: the next card gets this height
float g_natural_height{};  // what the last card needed for its content

// shadcn <Card> with a header: tinted icon square, title, description
void begin_card(const char* id, const Icon& glyph, const char* title, const char* description = nullptr) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kCard);
    ImGui::PushStyleColor(ImGuiCol_Border, kBorder);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18, 16));
    const float forced = g_force_height;
    g_force_height = 0;
    ImGui::BeginChild(id, ImVec2(0, forced), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding | (forced > 0 ? 0 : ImGuiChildFlags_AutoResizeY));
    auto* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    gradient_rect(dl, p, ImVec2(p.x + 34, p.y + 34), {kMagenta, kOrange}, 8, 0.16f);
    dl->AddText(g_icon, 18, ImVec2(p.x + 8, p.y + 8), col(kBrand), glyph.s);
    dl->AddText(g_bold, g_bold->FontSize, ImVec2(p.x + 46, p.y + (description ? -1.0f : 8.0f)), col(kText), title);
    if (description) {
        const float wrap = ImGui::GetContentRegionAvail().x - 46;
        dl->AddText(g_small, g_small->FontSize, ImVec2(p.x + 46, p.y + 19), col(kMuted), description, nullptr, wrap);
        const float h = g_small->CalcTextSizeA(g_small->FontSize, FLT_MAX, wrap, description).y;
        ImGui::Dummy(ImVec2(0, std::max(34.0f, 19 + h)));
    } else {
        ImGui::Dummy(ImVec2(0, 34));
    }
    ImGui::Dummy(ImVec2(0, 4));
}
void end_card() {
    g_natural_height = ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y + 16;
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    ImGui::Dummy(ImVec2(0, 2));
}

void muted(const char* text) {
    ImGui::PushFont(g_small);
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

// admin panel stat card: label, value, tinted icon
void stat_card(const char* id, const Icon& glyph, const char* label, const std::string& value, const ImVec4& tint, float width) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(width, 78));
    (void)id;
    auto* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + width, p.y + 78), col(kCard), 10);
    dl->AddRect(p, ImVec2(p.x + width, p.y + 78), col(kBorder), 10);
    dl->AddText(g_small, g_small->FontSize, ImVec2(p.x + 14, p.y + 13), col(kMuted), label);
    dl->AddRectFilled(ImVec2(p.x + width - 42, p.y + 12), ImVec2(p.x + width - 12, p.y + 42), col(tint, 0.12f), 7);
    dl->AddText(g_icon, 16, ImVec2(p.x + width - 35, p.y + 19), col(tint), glyph.s);
    dl->AddText(g_title, 21, ImVec2(p.x + 14, p.y + 40), col(kText), value.c_str());
}

// text input with a leading icon
bool icon_input(const char* id, const Icon& glyph, const char* hint, char* buffer, std::size_t size, float width, ImGuiInputTextFlags flags = 0) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(36, 9));
    ImGui::SetNextItemWidth(width);
    const bool r = ImGui::InputTextWithHint(id, hint, buffer, size, flags);
    ImGui::PopStyleVar();
    ImGui::GetWindowDrawList()->AddText(g_icon, 16, ImVec2(p.x + 12, p.y + (ImGui::GetItemRectSize().y - 16) / 2), col(kMuted), glyph.s);
    return r;
}

// two cards side by side with the same height (the taller one's, measured on the previous frame)
template <class L, class R>
void card_pair(const char* id, L left, R right) {
    static std::vector<std::pair<ImGuiID, float>> heights;
    ImGui::PushID(id);
    const ImGuiID key = ImGui::GetID("h");
    auto it = std::find_if(heights.begin(), heights.end(), [&](const auto& e) { return e.first == key; });
    if (it == heights.end()) it = heights.insert(heights.end(), {key, 0.0f});
    const float w = (ImGui::GetContentRegionAvail().x - 12) / 2;
    float natural[2]{};
    ImGui::BeginChild("l", ImVec2(w, 0), ImGuiChildFlags_AutoResizeY);
    g_force_height = it->second;
    left();
    natural[0] = g_natural_height;
    ImGui::EndChild();
    ImGui::SameLine(0, 12);
    ImGui::BeginChild("r", ImVec2(w, 0), ImGuiChildFlags_AutoResizeY);
    g_force_height = it->second;
    right();
    natural[1] = g_natural_height;
    ImGui::EndChild();
    it->second = std::max(natural[0], natural[1]);
    ImGui::PopID();
}

// shadcn <Slider>: label and value above a thin track with a round thumb. Same height as a button (36).
bool slider(const char* id, const char* label, float& v, float lo, float hi, const char* fmt, float width = 0, const char* text = nullptr) {
    ImGui::PushID(id);
    const float w = width > 0 ? width : ImGui::GetContentRegionAvail().x;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##s", ImVec2(w, 36));
    const bool disabled = item_disabled(), hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive() && !disabled;
    const float old = v;
    const float pad = 8;  // the thumb stays inside the row
    if (active) v = lo + std::clamp((ImGui::GetIO().MousePos.x - p.x - pad) / (w - 2 * pad), 0.0f, 1.0f) * (hi - lo);
    const float t = std::clamp((v - lo) / (hi - lo), 0.0f, 1.0f), fade = disabled ? 0.45f : 1.0f;
    auto* dl = ImGui::GetWindowDrawList();
    dl->AddText(g_small, g_small->FontSize, ImVec2(p.x, p.y), col(kMuted, fade), label);
    char value[32];
    if (text) std::snprintf(value, sizeof(value), "%s", text);
    else std::snprintf(value, sizeof(value), fmt, v);
    const ImVec2 vs = g_small->CalcTextSizeA(g_small->FontSize, FLT_MAX, 0, value);
    dl->AddText(g_small, g_small->FontSize, ImVec2(p.x + w - vs.x, p.y), col(kText, fade), value);
    const float ty = p.y + 27, x0 = p.x + pad, x1 = p.x + w - pad, tx = x0 + (x1 - x0) * t;
    dl->AddRectFilled(ImVec2(x0, ty - 3), ImVec2(x1, ty + 3), col(kRaised, fade), 3);
    if (tx > x0 + 1) sunset(dl, ImVec2(x0, ty - 3), ImVec2(tx, ty + 3), 3, fade);
    if (hovered || active) dl->AddCircleFilled(ImVec2(tx, ty), 12, col(kBrand, 0.15f * fade));
    dl->AddCircleFilled(ImVec2(tx, ty), 8, col(kText, fade));
    dl->AddCircle(ImVec2(tx, ty), 8, col(lerp(kMagenta, kOrange, t), fade), 0, 2);
    ImGui::PopID();
    return v != old;
}
bool slider_int(const char* id, const char* label, int& v, int lo, int hi, const char* fmt, float width = 0) {
    float f = static_cast<float>(v);
    char text[32];
    std::snprintf(text, sizeof(text), fmt, v);
    const bool changed = slider(id, label, f, static_cast<float>(lo), static_cast<float>(hi), nullptr, width, text);
    v = static_cast<int>(std::lround(f));
    return changed;
}

// ---------- pages ----------

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}


void page_player(const features::Snapshot& s) {
    const float tile = (ImGui::GetContentRegionAvail().x - 3 * 10) / 4;
    stat_card("hp", ic::heart, "Health", s.in_game ? std::to_string(s.health) + " / " + std::to_string(s.max_health) : "-", kDanger, tile);
    ImGui::SameLine(0, 10);
    stat_card("wanted", ic::alert, "Wanted", s.in_game ? (s.wanted ? std::to_string(s.wanted) + " stars" : "None") : "-", s.wanted ? kWarn : kGood, tile);
    ImGui::SameLine(0, 10);
    std::string money = std::to_string(s.cash);
    for (int i = static_cast<int>(money.size()) - 3; i > 0; i -= 3) money.insert(static_cast<std::size_t>(i), ",");
    stat_card("cash", ic::cash, "Money", s.in_game && s.cash >= 0 ? "$" + money : "-", kGood, tile);
    ImGui::SameLine(0, 10);
    char pos[48];
    std::snprintf(pos, sizeof(pos), "%.0f, %.0f", s.x, s.y);
    stat_card("pos", ic::map_pin, "Position", s.in_game ? pos : "-", rgb(0xa78bfa), tile);

    card_pair("p1",
        [] {
            begin_card("prot", ic::shield, "Protection", "Stays on until you switch it off");
            switch_row("God mode", "Nothing can hurt you", features::god_mode);
            switch_row("Never wanted", "Police never come after you", features::never_wanted);
            switch_row("Infinite stamina", "Run and swim forever", features::infinite_stamina);
            switch_row("Invisible", "Your character can't be seen", features::invisible, false);
            end_card();
        },
        [] {
            begin_card("noclip", ic::move, "Noclip", "Fly through walls and terrain");
            switch_row("Noclip", "Turn on, then hide the menu to fly", features::noclip);
            float speed = features::noclip_speed;
            if (slider("speed", "Flying speed", speed, 2, 40, "%.0f m/s")) features::noclip_speed = speed;
            ImGui::Dummy(ImVec2(0, 2));
            muted("WASD to move, Space up, Ctrl down, Shift 3x faster. Turn on Invisible too for a freecam-like view.");
            end_card();
        });
    card_pair("p2",
        [] {
            begin_card("quick", ic::zap, "Quick actions", "One-off fixes for your character");
            const float bw = (ImGui::GetContentRegionAvail().x - 8) / 2;
            if (button("Heal + armour", Variant::Default, bw, &ic::heart)) features::heal();
            ImGui::SameLine(0, 8);
            if (button("Clear wanted", Variant::Outline, bw, &ic::alert)) features::clear_wanted();
            if (button("Refill armour", Variant::Outline, bw, &ic::shield)) features::refill_armour();
            ImGui::SameLine(0, 8);
            if (button("Clean up", Variant::Outline, bw, &ic::droplet)) features::clean_character();
            if (button("Bring the other character to me", Variant::Outline, ImGui::GetContentRegionAvail().x, &ic::users))
                features::bring_other_character();
            end_card();
        },
        [] {
            begin_card("fun", ic::flame, "Explosions", "Set one off in front of you");
            static int type = 0;
            slider_int("boom", "Explosion type", type, 0, 80, "%d");
            ImGui::Dummy(ImVec2(0, 4));
            if (button("Explode 12 m ahead", Variant::Destructive, ImGui::GetContentRegionAvail().x, &ic::flame)) features::explode_ahead(type);
            muted("Each type is a different blast. God mode keeps you safe from your own.");
            end_card();
        });
    card_pair("p3",
        [] {
            begin_card("move", ic::rocket, "Movement", "Jump higher, run faster, stay on your feet");
            switch_row("Super jump", "Press Space on foot (menu hidden)", features::super_jump);
            switch_row("No gravity", "Float off the ground; jump to drift up", features::no_gravity);
            switch_row("No ragdoll", "You don't fall over when hit", features::no_ragdoll);
            float rate = features::move_rate;
            if (slider("rate", "Run & swim speed", rate, 1.0f, 3.0f, "x%.1f")) features::move_rate = rate;
            end_card();
        },
        [] {
            begin_card("body", ic::shield, "Health & police", "Stays on until you switch it off");
            switch_row("Auto heal", "Health comes back 10x faster", features::auto_heal);
            switch_row("Police ignore you", "Cops leave you alone", features::police_ignore);
            switch_row("Everyone ignores you", "Nobody reacts to what you do", features::everyone_ignore, false);
            end_card();
        });
    begin_card("money", ic::cash, "Money", "Added in steps the game confirms, up to $10,000,000 at a time");
    struct Amount {
        const char* label;
        long long value;
    };
    static const Amount amounts[] = {{"+ $10K", 10000}, {"+ $100K", 100000}, {"+ $1M", 1000000}, {"+ $10M", 10000000}};
    static int custom = 50000;
    const float input_w = 200, add_w = 110, gap = 8;
    const float mw = (ImGui::GetContentRegionAvail().x - input_w - add_w - 5 * gap - 12) / 4;
    for (int i = 0; i < 4; ++i) {
        if (i) ImGui::SameLine(0, gap);
        if (button(amounts[i].label, Variant::Outline, mw)) features::give_cash(amounts[i].value);
    }
    ImGui::SameLine(0, gap + 12);
    ImGui::SetNextItemWidth(input_w);
    ImGui::InputInt("##custom", &custom, 0, 0);
    custom = std::clamp(custom, 1, 10000000);
    ImGui::SameLine(0, gap);
    if (button("Add", Variant::Default, add_w, &ic::cash)) features::give_cash(custom);
    end_card();

    begin_card("progress", ic::chart, "Character progress", "Stat ranks, criminal record and Lucia & Jason's relationship. These are saved with your game.");
    static int who = 0;
    static int ranks[2][4] = {{100, 100, 100, 100}, {100, 100, 100, 100}};
    static int relation = 100;
    const float seg = 110;
    for (int c = 0; c < 2; ++c) {
        if (c) ImGui::SameLine(0, 6);
        ImGui::PushID(c);
        if (button(c ? "Jason" : "Lucia", who == c ? Variant::Default : Variant::Secondary, seg, &ic::user)) who = c;
        ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(0, 4));
    static const char* const names[] = {"Max health", "Max stamina", "Melee stamina", "Focus"};
    const float sw = (ImGui::GetContentRegionAvail().x - 4 * 16 - 140) / 4;
    for (int a = 0; a < 4; ++a) {
        if (a) ImGui::SameLine(0, 16);
        ImGui::PushID(a);
        slider_int("rank", names[a], ranks[who][a], 0, 100, "%d", sw);
        ImGui::PopID();
    }
    ImGui::SameLine(0, 16);
    if (button("Apply stats", Variant::Default, 140, &ic::check)) features::set_stats(who, ranks[who]);
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::PushFont(g_small);
    ImGui::TextColored(kMuted, "Criminal record (%s)", who ? "Jason" : "Lucia");
    ImGui::PopFont();
    static const char* const records[] = {"Clean", "Low", "Medium", "High"};
    const float half = (ImGui::GetContentRegionAvail().x - 24) / 2, rw = (half - 3 * 6) / 4;
    for (int l = 0; l < 4; ++l) {
        if (l) ImGui::SameLine(0, 6);
        ImGui::PushID(100 + l);
        if (button(records[l], Variant::Outline, rw)) features::set_criminal_record(who, l);
        ImGui::PopID();
    }
    ImGui::SameLine(0, 24);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 22);
    slider_int("rel", "Relationship (both)", relation, 0, 100, "%d", half - 108);
    ImGui::SameLine(0, 8);
    if (button("Apply", Variant::Outline, 100, &ic::heart)) features::set_relationship(relation);
    end_card();
}

void page_weapons() {
    std::size_t count = 0;
    const auto* weapons = features::weapon_list(count);
    static char search[64] = "";
    static int selected = -1, ammo = 250;
    begin_card("ammo", ic::crosshair, "Ammo", "Stays on until you switch it off");
    const float third = (ImGui::GetContentRegionAvail().x - 2 * 24) / 3;
    ImGui::BeginChild("a1", ImVec2(third, 0), ImGuiChildFlags_AutoResizeY);
    switch_row("Infinite ammo", "Never run out", features::infinite_ammo, false);
    ImGui::EndChild();
    ImGui::SameLine(0, 24);
    ImGui::BeginChild("a2", ImVec2(third, 0), ImGuiChildFlags_AutoResizeY);
    switch_row("No reload", "Magazine stays full", features::no_reload, false);
    ImGui::EndChild();
    ImGui::SameLine(0, 24);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 5);
    if (button("Refill ammo now", Variant::Outline, third, &ic::package)) features::refill_ammo();
    end_card();

    begin_card("modes", ic::zap, "Gun modes", "Hide the menu, then aim and shoot as usual");
    {
        const float third = (ImGui::GetContentRegionAvail().x - 2 * 24) / 3;
        ImGui::BeginChild("g1", ImVec2(third, 0), ImGuiChildFlags_AutoResizeY);
        if (switch_row("Teleport gun", "Shoot to land where it hits", features::teleport_gun, false) && features::teleport_gun)
            features::gravity_gun = false;
        ImGui::EndChild();
        ImGui::SameLine(0, 24);
        ImGui::BeginChild("g2", ImVec2(third, 0), ImGuiChildFlags_AutoResizeY);
        if (switch_row("Gravity gun", "Right mouse grabs, left click throws", features::gravity_gun, false) && features::gravity_gun)
            features::teleport_gun = false;
        ImGui::EndChild();
        ImGui::SameLine(0, 24);
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 5);
        float launch = features::launch_speed;
        if (slider("launch", "Throw strength", launch, 20, 150, "%.0f m/s", third)) features::launch_speed = launch;
    }
    muted("Gravity gun: aim at a person or vehicle and hold right mouse to grab it. It floats where you look. Left click "
          "sends it flying, let go of right mouse to drop it.");
    end_card();

    begin_card("give", ic::swords, "Give weapons & equipment", "Pick one, set the ammo, then Give. Double-click a row to give it.");
    icon_input("##wsearch", ic::search, "Search weapons, sports and equipment...", search, sizeof(search), ImGui::GetContentRegionAvail().x);
    slider_int("ammo", "Ammo to give", ammo, 1, 999, "%d", ImGui::GetContentRegionAvail().x - 3 * 128);
    ImGui::BeginDisabled(selected < 0);
    ImGui::SameLine(0, 8);
    if (button("Give", Variant::Default, 120, &ic::swords) && selected >= 0) features::give_weapon(weapons[selected], ammo);
    ImGui::SameLine(0, 8);
    if (button("Equip", Variant::Outline, 120, &ic::crosshair) && selected >= 0) features::equip_weapon(weapons[selected]);
    ImGui::EndDisabled();
    ImGui::SameLine(0, 8);
    if (button("Give all", Variant::Secondary, 112, &ic::package)) features::give_all_weapons(ammo);
    const std::string needle = lower(search);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kPage);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6, 6));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 2));
    ImGui::BeginChild("wlist", ImVec2(0, 230), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    int shown = 0;
    for (std::size_t i = 0; i < count; ++i) {
        if (!needle.empty() && lower(std::string(weapons[i].name) + " " + weapons[i].category).find(needle) == std::string::npos) continue;
        ++shown;
        ImGui::PushID(static_cast<int>(i));
        const bool is_sel = selected == static_cast<int>(i);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float row = ImGui::GetContentRegionAvail().x;
        if (ImGui::InvisibleButton("##w", ImVec2(row, 32))) selected = static_cast<int>(i);
        const bool hovered = ImGui::IsItemHovered();
        if (hovered && ImGui::IsMouseDoubleClicked(0)) features::give_weapon(weapons[i], ammo);
        auto* dl = ImGui::GetWindowDrawList();
        if (is_sel || hovered) dl->AddRectFilled(p, ImVec2(p.x + row, p.y + 32), col(is_sel ? kAccentBg : kRaised), 6);
        dl->AddText(g_icon, 15, ImVec2(p.x + 10, p.y + 8), col(is_sel ? kBrand : kMuted), ic::crosshair.s);
        dl->AddText(is_sel ? g_bold : g_body, g_body->FontSize, ImVec2(p.x + 36, p.y + 6), col(is_sel ? kBrand : kText), weapons[i].name);
        const ImVec2 cs = g_small->CalcTextSizeA(g_small->FontSize, FLT_MAX, 0, weapons[i].category);
        dl->AddText(g_small, g_small->FontSize, ImVec2(p.x + row - cs.x - 10, p.y + 9), col(kMuted), weapons[i].category);
        ImGui::PopID();
    }
    if (!shown) muted("Nothing matches your search.");
    ImGui::EndChild();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
    muted("Equipment (camera, flashlight, binoculars...) and sports items are in the list too. Weapons this build doesn't have are skipped.");
    end_card();
}

void page_teleport() {
    card_pair("t1",
        [] {
            begin_card("wp", ic::navigation, "Waypoint", "Set a waypoint on the map first");
            if (button("Teleport to waypoint", Variant::Default, ImGui::GetContentRegionAvail().x, &ic::navigation)) features::teleport_to_waypoint();
            ImGui::Dummy(ImVec2(0, 2));
            muted("Far trips take a few seconds while the game loads the area around the waypoint.");
            end_card();
        },
        [] {
            begin_card("quicktp", ic::zap, "Quick teleports", "Short hops from where you are");
            const float w = ImGui::GetContentRegionAvail().x;
            if (button("To the other character", Variant::Outline, w, &ic::users)) features::teleport_to_other_character();
            const float hw = (w - 8) / 2;
            if (button("50 m forward", Variant::Outline, hw, &ic::navigation)) features::teleport_forward(50);
            ImGui::SameLine(0, 8);
            if (button("Skydive +500 m", Variant::Outline, hw, &ic::arrow_up)) features::teleport_up(500);
            end_card();
        });
    begin_card("saved", ic::map_pin, "Saved locations", "Save where you stand and come back any time");
    static char name[64] = "";
    const bool enter = icon_input("##name", ic::save, "Name this spot, e.g. Safehouse", name, sizeof(name), ImGui::GetContentRegionAvail().x - 150,
                                  ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine(0, 8);
    if ((button("Save spot", Variant::Secondary, 142, &ic::save) || enter) && name[0]) {
        features::save_current_location(name);
        name[0] = 0;
    }
    const auto list = features::locations();
    if (list.empty()) muted("No saved locations yet.");
    for (std::size_t i = 0; i < list.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float row = ImGui::GetContentRegionAvail().x;
        auto* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, ImVec2(p.x + row, p.y + 46), col(kRaised, 0.55f), 8);
        dl->AddText(g_icon, 16, ImVec2(p.x + 14, p.y + 15), col(kBrand), ic::map_pin.s);
        dl->AddText(g_body, g_body->FontSize, ImVec2(p.x + 42, p.y + 6), col(kText), list[i].name.c_str());
        char where[64];
        std::snprintf(where, sizeof(where), "%.0f, %.0f, %.0f", list[i].x, list[i].y, list[i].z);
        dl->AddText(g_small, g_small->FontSize, ImVec2(p.x + 42, p.y + 25), col(kMuted), where);
        ImGui::SetCursorScreenPos(ImVec2(p.x + row - 132, p.y + 7));
        if (button("Go", Variant::Default, 76, &ic::navigation, 32)) features::teleport_to(list[i]);
        ImGui::SameLine(0, 6);
        if (button("##del", Variant::Destructive, 38, &ic::trash, 32)) features::delete_location(i);
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 52));
        ImGui::Dummy(ImVec2(0, 0));
        ImGui::PopID();
    }
    end_card();
}

void page_vehicles() {
    card_pair("v1",
        [] {
            begin_card("yours", ic::car, "Your vehicle", "Works on the vehicle you're sitting in");
            switch_row("Vehicle god mode", "Your current vehicle can't be damaged", features::vehicle_god);
            const float bw = (ImGui::GetContentRegionAvail().x - 8) / 2;
            if (button("Repair", Variant::Default, bw, &ic::wrench)) features::repair_vehicle();
            ImGui::SameLine(0, 8);
            if (button("Flip upright", Variant::Outline, bw, &ic::rotate)) features::flip_vehicle();
            end_card();
        },
        [] {
            begin_card("boost", ic::rocket, "Boost", "Launch forward at the chosen speed");
            static float speed = 40;
            slider("boost", "Launch speed", speed, 10, 120, "%.0f m/s");
            ImGui::Dummy(ImVec2(0, 4));
            if (button("Boost", Variant::Default, ImGui::GetContentRegionAvail().x, &ic::gauge)) features::boost_vehicle(speed);
            end_card();
        });
    card_pair("v2",
        [] {
            begin_card("upgrades", ic::package, "Upgrades & care", "Follows you into every vehicle you drive");
            switch_row("Nitro", "Fits nitro and keeps it full", features::nitro);
            switch_row("Bulletproof tyres", "Tyres never pop", features::bulletproof_tyres);
            switch_row("Infinite fuel", "The tank stays full", features::infinite_fuel);
            switch_row("Auto-repair", "Fixes itself when damaged", features::auto_repair);
            switch_row("Auto-flip", "Lands back on its wheels", features::auto_flip, false);
            end_card();
        },
        [] {
            begin_card("perf", ic::gauge, "Performance", "Engine power and speed limit");
            float power = features::engine_power, speed = features::top_speed;
            if (slider("power", "Engine power", power, 1.0f, 10.0f, "x%.1f")) features::engine_power = power;
            char top[32];
            std::snprintf(top, sizeof(top), speed > 0 ? "%.0f m/s" : "Stock", speed);
            if (slider("top", "Top speed", speed, 0.0f, 200.0f, nullptr, 0, top)) features::top_speed = speed < 5 ? 0.0f : speed;
            ImGui::Dummy(ImVec2(0, 4));
            switch_row("Burnout", "Spin the rear wheels on the spot", features::burnout);
            switch_row("Handbrake", "Holds the handbrake on", features::handbrake, false);
            if (button("Back to stock", Variant::Secondary, ImGui::GetContentRegionAvail().x, &ic::rotate)) {
                features::engine_power = 1.0f;
                features::top_speed = 0.0f;
            }
            end_card();
        });
    card_pair("v3",
        [] {
            begin_card("controls", ic::key, "Controls", "Doors, lights and alarm of your vehicle");
            const float bw = (ImGui::GetContentRegionAvail().x - 8) / 2, tw = (ImGui::GetContentRegionAvail().x - 16) / 3;
            if (button("Open doors", Variant::Outline, bw, &ic::door_open)) features::vehicle_doors(true);
            ImGui::SameLine(0, 8);
            if (button("Close doors", Variant::Outline, bw, &ic::door_closed)) features::vehicle_doors(false);
            if (button("Lights on", Variant::Outline, tw, &ic::lightbulb)) features::vehicle_lights(2);
            ImGui::SameLine(0, 8);
            if (button("Lights off", Variant::Outline, tw, &ic::lightbulb_off)) features::vehicle_lights(1);
            ImGui::SameLine(0, 8);
            if (button("Normal", Variant::Outline, tw, &ic::rotate)) features::vehicle_lights(0);
            if (button("Alarm on", Variant::Outline, bw, &ic::bell)) features::vehicle_alarm(true);
            ImGui::SameLine(0, 8);
            if (button("Alarm off", Variant::Outline, bw, &ic::bell_off)) features::vehicle_alarm(false);
            end_card();
        },
        [] {
            begin_card("looks", ic::sparkles, "Looks & physics", "Your current vehicle");
            switch_row("Invisible vehicle", "Nobody can see your ride", features::car_invisible);
            switch_row("No gravity", "Your vehicle floats", features::car_no_gravity, false);
            const float bw = (ImGui::GetContentRegionAvail().x - 8) / 2;
            if (button("Clean", Variant::Outline, bw, &ic::droplet)) features::vehicle_dirt(0.0f);
            ImGui::SameLine(0, 8);
            if (button("Make dirty", Variant::Outline, bw, &ic::cloud)) features::vehicle_dirt(1.0f);
            end_card();
        });
}

void page_spawner() {
    std::size_t count = 0;
    const auto* models = features::vehicle_models(count);
    static char search[64] = "";
    static int selected = -1;
    begin_card("spawn", ic::warehouse, "Spawn a vehicle", "It appears a few metres in front of you. Double-click a row to spawn it.");
    switch_row("Put me in it", "Sit in the driver's seat as soon as it appears", features::auto_enter);
    icon_input("##search", ic::search, "Search vehicles...", search, sizeof(search), ImGui::GetContentRegionAvail().x - 130);
    ImGui::SameLine(0, 8);
    ImGui::BeginDisabled(selected < 0);
    if (button("Spawn", Variant::Default, 122, &ic::car) && selected >= 0) features::spawn_vehicle(models[selected]);
    ImGui::EndDisabled();
    const std::string needle = lower(search);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kPage);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6, 6));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 2));
    ImGui::BeginChild("list", ImVec2(0, 250), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    int shown = 0;
    for (std::size_t i = 0; i < count; ++i) {
        if (!needle.empty() && lower(std::string(models[i].name) + " " + models[i].model).find(needle) == std::string::npos) continue;
        ++shown;
        ImGui::PushID(static_cast<int>(i));
        const bool is_sel = selected == static_cast<int>(i);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float row = ImGui::GetContentRegionAvail().x;
        if (ImGui::InvisibleButton("##v", ImVec2(row, 32))) selected = static_cast<int>(i);
        const bool hovered = ImGui::IsItemHovered();
        if (hovered && ImGui::IsMouseDoubleClicked(0)) features::spawn_vehicle(models[i]);
        auto* dl = ImGui::GetWindowDrawList();
        if (is_sel || hovered) dl->AddRectFilled(p, ImVec2(p.x + row, p.y + 32), col(is_sel ? kAccentBg : kRaised), 6);
        dl->AddText(g_icon, 15, ImVec2(p.x + 10, p.y + 8), col(is_sel ? kBrand : kMuted), ic::car.s);
        dl->AddText(is_sel ? g_bold : g_body, g_body->FontSize, ImVec2(p.x + 36, p.y + 6), col(is_sel ? kBrand : kText), models[i].name);
        const ImVec2 ms = g_small->CalcTextSizeA(g_small->FontSize, FLT_MAX, 0, models[i].model);
        dl->AddText(g_small, g_small->FontSize, ImVec2(p.x + row - ms.x - 10, p.y + 9), col(kMuted), models[i].model);
        ImGui::PopID();
    }
    if (!shown) muted("No vehicles match your search.");
    ImGui::EndChild();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
    char info[96];
    std::snprintf(info, sizeof(info), "%d of %zu vehicles. Boats and aircraft need water or open space around you.", shown, count);
    muted(info);
    end_card();
}

const Icon& weather_icon(const std::string& name) {
    const auto has = [&](const char* w) { return name.find(w) != std::string::npos; };
    if (has("Thunder") || has("Storm")) return ic::lightning;
    if (has("Hurricane") || has("Wind")) return ic::wind;
    if (has("Hail")) return ic::hail;
    if (has("Shower") || has("Drizzle")) return ic::drizzle;
    if (has("Rain")) return ic::rain;
    if (has("Fog") || has("Mist") || has("Haze") || has("Smog")) return ic::fog;
    if (has("Snow") || has("Blizzard") || has("Xmas")) return ic::snow;
    if (has("Cloud") || has("Overcast")) return ic::cloud;
    return ic::sun;
}

void page_world(const features::Snapshot& s) {
    begin_card("time", ic::clock, "Time of day", "Jump to any time or freeze the clock");
    static int hour = 12, minute = 0;
    const float w = (ImGui::GetContentRegionAvail().x - 2 * 16 - 122) / 2;
    slider_int("h", "Hour", hour, 0, 23, "%02d", w);
    ImGui::SameLine(0, 16);
    slider_int("m", "Minute", minute, 0, 59, "%02d", w);
    ImGui::SameLine(0, 16);
    if (button("Set time", Variant::Default, 122, &ic::check)) features::set_time(hour, minute);
    struct Preset {
        const char* name;
        int h, m;
        const Icon* glyph;
    };
    static const Preset presets[] = {{"Sunrise", 6, 30, &ic::sunrise}, {"Morning", 9, 0, &ic::cloud_sun}, {"Noon", 12, 0, &ic::sun},
                                     {"Sunset", 19, 30, &ic::sunset}, {"Midnight", 0, 0, &ic::moon}};
    const float pw = (ImGui::GetContentRegionAvail().x - 4 * 8) / 5;
    for (int i = 0; i < 5; ++i) {
        if (i) ImGui::SameLine(0, 8);
        if (button(presets[i].name, Variant::Outline, pw, presets[i].glyph)) {
            hour = presets[i].h, minute = presets[i].m;
            features::set_time(hour, minute);
        }
    }
    static std::atomic<bool> frozen{false};
    char now[80];
    std::snprintf(now, sizeof(now), "Stops the clock where it is (game time now %02d:%02d)", s.hour, s.minute);
    if (switch_row("Freeze time", now, frozen, false)) features::set_clock_paused(frozen);
    end_card();

    card_pair("w1",
        [] {
            begin_card("pop", ic::activity, "Game speed & population", "Slow motion, traffic and people");
            float scale = features::time_scale, traffic = features::traffic_density, peds = features::ped_density;
            if (slider("scale", "Game speed", scale, 0.1f, 1.0f, "x%.2f")) features::time_scale = scale;
            if (slider("traffic", "Traffic", traffic, 0.0f, 1.0f, "x%.2f")) features::traffic_density = traffic;
            if (slider("peds", "People on the streets", peds, 0.0f, 1.0f, "x%.2f")) features::ped_density = peds;
            switch_row("Blackout", "Distant city lights off", features::blackout, false);
            if (button("Reset to normal", Variant::Secondary, ImGui::GetContentRegionAvail().x, &ic::rotate)) {
                features::time_scale = features::traffic_density = features::ped_density = 1.0f;
                features::blackout = false;
            }
            end_card();
        },
        [] {
            begin_card("weather", ic::cloud_sun, "Weather", "Stays until you press Back to normal");
            static std::vector<std::uint32_t> types;
            if (types.empty()) {
                types = features::weather_types();
                std::erase_if(types, [](std::uint32_t h) { return features::weather_name(h).empty(); });  // only named ones
            }
            if (types.empty()) muted("Couldn't read the game's weather list.");
            const int per_row = 2;
            const float bw = (ImGui::GetContentRegionAvail().x - (per_row - 1) * 8) / per_row;
            for (std::size_t i = 0; i < types.size(); ++i) {
                if (i % per_row) ImGui::SameLine(0, 8);
                ImGui::PushID(static_cast<int>(i));
                const std::string name = features::weather_name(types[i]);
                if (button(name.c_str(), Variant::Outline, bw, &weather_icon(name), 40)) features::set_weather(types[i]);
                ImGui::PopID();
            }
            if (button("Back to normal", Variant::Secondary, ImGui::GetContentRegionAvail().x, &ic::rotate)) features::reset_weather();
            end_card();
        });
}

void page_settings() {
    begin_card("keys", ic::keyboard, "Keys");
    struct Row {
        const char* key;
        const char* what;
    };
    static const Row rows[] = {{"Insert", "Show or hide this menu"}, {"W A S D", "Noclip: move (menu hidden)"},
                               {"Space / Ctrl", "Noclip: up / down"}, {"Shift", "Noclip: 3x speed"}};
    const float col_w = ImGui::GetContentRegionAvail().x / 2;
    for (int i = 0; i < 4; ++i) {
        const float x = ImGui::GetCursorPosX() + (i % 2) * col_w;
        if (i % 2) ImGui::SameLine(x);
        badge(rows[i].key, kMuted);
        ImGui::SameLine(x + 120);
        ImGui::TextUnformatted(rows[i].what);
    }
    end_card();
    card_pair("s1",
        [] {
            begin_card("files", ic::folder, "Files", "The log and your saved locations");
            badge("%LOCALAPPDATA%\\VITrainer", kBrand);
            ImGui::Dummy(ImVec2(0, 2));
            if (button("Open folder", Variant::Outline, ImGui::GetContentRegionAvail().x, &ic::folder)) {
                wchar_t path[MAX_PATH];
                if (ExpandEnvironmentStringsW(L"%LOCALAPPDATA%\\VITrainer", path, MAX_PATH)) ShellExecuteW(nullptr, L"open", path, nullptr, nullptr, SW_SHOWNORMAL);
            }
            end_card();
        },
        [] {
            begin_card("unload", ic::power, "Unload trainer", "Switches everything off and unhooks until the next start");
            if (button("Unload trainer", Variant::Destructive, ImGui::GetContentRegionAvail().x, &ic::power)) g_quit = true;
            end_card();
        });

    begin_card("credits", ic::heart, "Credits", "VI Trainer " VITRAINER_VERSION ", free and open source");
    struct Credit {
        const char* name;
        const char* what;
    };
    static const Credit credits[] = {
        {"IkBrian", "Made the trainer"},
        {"oakboat / gta6master", "Native and memory research for this game build"},
    };
    const float half = (ImGui::GetContentRegionAvail().x - 24) / 2;
    for (int i = 0; i < 2; ++i) {
        if (i) ImGui::SameLine(0, 24);
        ImGui::BeginGroup();
        ImGui::PushFont(g_bold);
        ImGui::TextUnformatted(credits[i].name);
        ImGui::PopFont();
        ImGui::PushFont(g_small);
        ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
        ImGui::TextUnformatted(credits[i].what);
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(half, 4));
        ImGui::EndGroup();
    }
    if (button("Open the GitHub page", Variant::Outline, ImGui::GetContentRegionAvail().x, &ic::navigation))
        ShellExecuteW(nullptr, L"open", L"" VITRAINER_URL, nullptr, nullptr, SW_SHOWNORMAL);
    end_card();
}

// ---------- layout ----------

struct NavItem {
    Page page;
    const char* label;
    const char* subtitle;
    const Icon* glyph;
};
const NavItem kNav[] = {
    {Page::Player, "Player", "Health, protection and movement", &ic::user},
    {Page::Weapons, "Weapons", "Weapons, ammo and equipment", &ic::swords},
    {Page::Teleport, "Teleport", "Waypoint, quick jumps and saved spots", &ic::map_pin},
    {Page::Vehicles, "Vehicles", "Tools for the vehicle you're in", &ic::car},
    {Page::Spawner, "Spawner", "Spawn any vehicle in front of you", &ic::warehouse},
    {Page::World, "World", "Time of day and weather", &ic::sun},
    {Page::Settings, "Settings", "Keys, files, unloading and credits", &ic::settings},
};

void draw_sidebar() {
    auto* dl = ImGui::GetWindowDrawList();
    const ImVec2 o = ImGui::GetWindowPos();
    dl->AddRectFilledMultiColor(o, ImVec2(o.x + kSidebar, o.y + kHeight), col(kCard), col(kCard), col(rgb(0x2a0f4f)), col(rgb(0x2a0f4f)));
    dl->AddLine(ImVec2(o.x + kSidebar, o.y), ImVec2(o.x + kSidebar, o.y + kHeight), col(kBorder));
    // brand: sunset gradient square with a soft glow
    for (int i = 3; i >= 1; --i)
        dl->AddRectFilled(ImVec2(o.x + 20 - i * 2.0f, o.y + 20 - i * 2.0f), ImVec2(o.x + 54 + i * 2.0f, o.y + 54 + i * 2.0f), col(kMagenta, 0.07f), 10 + i * 2.0f);
    gradient_rect(dl, ImVec2(o.x + 20, o.y + 20), ImVec2(o.x + 54, o.y + 54), {kPurple, kMagenta, kOrange}, 10);
    const ImVec2 vi = g_title->CalcTextSizeA(18, FLT_MAX, 0, "VI");
    dl->AddText(g_title, 18, ImVec2(o.x + 37 - vi.x / 2, o.y + 37 - vi.y / 2), col(rgb(0xffffff)), "VI");
    dl->AddText(g_bold, g_bold->FontSize, ImVec2(o.x + 66, o.y + 19), col(kText), "VI Trainer");
    dl->AddText(g_small, g_small->FontSize, ImVec2(o.x + 66, o.y + 38), col(kMuted), "GTA VI  \xC2\xB7  Story Mode");

    dl->AddText(g_small, g_small->FontSize, ImVec2(o.x + 24, o.y + 84), col(kMuted, 0.7f), "NAVIGATION");
    float y = 106;
    for (const auto& it : kNav) {
        ImGui::SetCursorPos(ImVec2(12, y));
        ImGui::PushID(it.label);
        const bool active = g_page == it.page;
        if (ImGui::InvisibleButton("##nav", ImVec2(kSidebar - 24, 38))) g_page = it.page;
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        if (active) gradient_rect(dl, a, b, {kMagenta, kPurple}, 8, 0.22f);
        else if (hovered) dl->AddRectFilled(a, b, col(kRaised), 8);
        if (active) gradient_rect(dl, ImVec2(a.x - 12, a.y + 8), ImVec2(a.x - 9, b.y - 8), {kMagenta, kOrange}, 2, 1.0f, true);
        const ImVec4 fg = active ? kBrand : (hovered ? kText : kMuted);
        dl->AddText(g_icon, 17, ImVec2(a.x + 12, a.y + 10.5f), col(fg), it.glyph->s);
        dl->AddText(active ? g_bold : g_body, g_body->FontSize, ImVec2(a.x + 40, a.y + 9), col(active ? kText : fg), it.label);
        ImGui::PopID();
        y += 40;
    }
    // connection card at the bottom
    const ImVec4 c = g_started ? kGood : g_gave_up ? kDanger : kWarn;
    const char* title = g_started ? "Connected" : g_gave_up ? "Not connected" : "Waiting for game";
    const char* sub = g_started ? "Hooked into the game" : g_gave_up ? "See the log for why" : "Hooks in ~20s after start";
    const ImVec2 a(o.x + 12, o.y + kHeight - 68), b(o.x + kSidebar - 12, o.y + kHeight - 12);
    dl->AddRectFilled(a, b, col(kRaised, 0.7f), 10);
    dl->AddRect(a, b, col(kBorder), 10);
    dl->AddCircleFilled(ImVec2(a.x + 20, a.y + 28), 8, col(c, 0.18f));
    dl->AddCircleFilled(ImVec2(a.x + 20, a.y + 28), 4, col(c));
    dl->AddText(g_bold, g_bold->FontSize, ImVec2(a.x + 38, a.y + 9), col(kText), title);
    dl->AddText(g_small, g_small->FontSize, ImVec2(a.x + 38, a.y + 29), col(kMuted), sub);
}

void draw_frame() {
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(kWidth, kHeight));
    ImGui::Begin("##root", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    draw_sidebar();

    const NavItem* nav = &kNav[0];
    for (const auto& it : kNav)
        if (it.page == g_page) nav = &it;
    auto* dl = ImGui::GetWindowDrawList();
    const ImVec2 o = ImGui::GetWindowPos();
    // header: title with its description underneath, the palette strip along the bottom; its empty part drags the window
    const float hx = o.x + kSidebar + 20;  // lines up with the cards
    dl->AddText(g_title, g_title->FontSize, ImVec2(hx, o.y + 12), col(kText), nav->label);
    dl->AddText(g_small, g_small->FontSize, ImVec2(hx, o.y + 42), col(kMuted), nav->subtitle);
    gradient_rect(dl, ImVec2(o.x + kSidebar, o.y + kHeader - 1), ImVec2(o.x + kWidth, o.y + kHeader + 1),
                  {kViolet, kPurple, kMagenta, kCoralPink, kCoral, kOrange, kYellow}, 0);
    ImGui::SetCursorPos(ImVec2(kWidth - 54, 19));
    if (button("##hide", Variant::Ghost, 34, &ic::x, 34)) g_visible = false;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Hide (Insert)");

    // content
    ImGui::SetCursorPos(ImVec2(kSidebar + 20, kHeader + 18));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 6);
    const float page_w = kWidth - kSidebar - 40;  // same 20 px margin left and right
    ImGui::BeginChild("content", ImVec2(page_w + 14, kHeight - kHeader - 18), 0);
    if (g_preview_scroll >= 0) {  // preview.exe screenshots: VITRAINER_SCROLL=<px>, -1 = bottom
        ImGui::SetScrollY(g_preview_scroll > 0 ? g_preview_scroll : ImGui::GetScrollMaxY());
        if (ImGui::GetFrameCount() > 30) g_preview_scroll = -2;
    }
    ImGui::BeginChild("page", ImVec2(page_w, 0), ImGuiChildFlags_AutoResizeY);
    features::Snapshot snap = features::snapshot();
    if (g_preview) snap = {true, 200, 200, 0, false, -812.0f, 1964.0f, 31.0f, 18, 45, 2450000};
    const bool locked = !g_started && g_page != Page::Settings;
    if (locked) {
        begin_card("waiting", g_gave_up ? ic::alert : ic::timer, g_gave_up ? "Couldn't connect to the game" : "Waiting for the game",
                   g_gave_up ? "Check the log in %LOCALAPPDATA%\\VITrainer" : "The trainer hooks in about 20 seconds after the game starts");
        end_card();
    }
    ImGui::BeginDisabled(locked);
    switch (g_page) {
        case Page::Player: page_player(snap); break;
        case Page::Weapons: page_weapons(); break;
        case Page::Teleport: page_teleport(); break;
        case Page::Vehicles: page_vehicles(); break;
        case Page::Spawner: page_spawner(); break;
        case Page::World: page_world(snap); break;
        case Page::Settings: page_settings(); break;
    }
    ImGui::EndDisabled();
    ImGui::Dummy(ImVec2(0, 10));
    ImGui::EndChild();
    ImGui::EndChild();
    ImGui::PopStyleVar();

    const ImVec2 m = ImGui::GetIO().MousePos;
    g_drag_zone = !ImGui::IsAnyItemHovered() && m.y >= 0 && m.y < kHeader && m.x >= 0 && m.x < kWidth;
    draw_toast();
    ImGui::End();
}

void apply_style() {
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowPadding = ImVec2(0, 0);
    st.WindowBorderSize = 0;
    st.ChildBorderSize = 1;
    st.FrameRounding = 7;
    st.GrabRounding = 6;
    st.GrabMinSize = 14;
    st.ChildRounding = 10;
    st.PopupRounding = 8;
    st.ScrollbarRounding = 6;
    st.FramePadding = ImVec2(12, 9);
    st.ItemSpacing = ImVec2(8, 10);
    st.FrameBorderSize = 1;
    auto& c = st.Colors;
    c[ImGuiCol_WindowBg] = kPage;
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = kCard;
    c[ImGuiCol_Border] = kBorder;
    c[ImGuiCol_Text] = kText;
    c[ImGuiCol_TextDisabled] = kMuted;
    c[ImGuiCol_FrameBg] = kPage;
    c[ImGuiCol_FrameBgHovered] = kCard;
    c[ImGuiCol_FrameBgActive] = kCard;
    c[ImGuiCol_SliderGrab] = kCoralPink;
    c[ImGuiCol_SliderGrabActive] = kCoral;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = kBorder;
    c[ImGuiCol_ScrollbarGrabHovered] = kAccentBg;
    c[ImGuiCol_ScrollbarGrabActive] = kAccentBg;
    c[ImGuiCol_TextSelectedBg] = rgb(0x35d7ff, 0.35f);
    c[ImGuiCol_NavCursor] = kBrand;
}

// ---------- window + D3D11 ----------

void create_target() {
    ID3D11Texture2D* back = nullptr;
    g_swap->GetBuffer(0, IID_PPV_ARGS(&back));
    if (back) {
        g_device->CreateRenderTargetView(back, nullptr, &g_target);
        back->Release();
    }
}

bool create_device(HWND w) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = w;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL got;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &sd, &g_swap,
                                               &g_device, &got, &g_context);
    if (FAILED(hr))  // no usable GPU path for a second device: software rendering is fine for a menu
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &sd, &g_swap, &g_device,
                                           &got, &g_context);
    if (FAILED(hr)) return false;
    create_target();
    return true;
}

void destroy_device() {
    if (g_target) g_target->Release();
    if (g_swap) g_swap->Release();
    if (g_context) g_context->Release();
    if (g_device) g_device->Release();
    g_target = nullptr, g_swap = nullptr, g_context = nullptr, g_device = nullptr;
}

LRESULT CALLBACK wnd_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(w, msg, wp, lp)) return TRUE;
    switch (msg) {
        case WM_NCHITTEST: {
            const LRESULT hit = DefWindowProcW(w, msg, wp, lp);
            return (hit == HTCLIENT && g_drag_zone) ? HTCAPTION : hit;
        }
        case WM_CLOSE:
            g_visible = false;
            return 0;
        case WM_SYSCOMMAND:
            if ((wp & 0xFFF0) == SC_KEYMENU) return 0;
            break;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

bool ours(HWND w) {
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

void show(bool visible) {
    if (visible) {
        const HWND fg = GetForegroundWindow();
        if (fg != g_window) g_game = fg;
        ShowWindow(g_window, SW_SHOW);
        SetForegroundWindow(g_window);
    } else {
        ShowWindow(g_window, SW_HIDE);
        if (g_game && IsWindow(g_game)) SetForegroundWindow(g_game);
    }
}

// Finds the game, then hooks it once it has been loaded for a while (the runner is still setting
// the image up right after mapping it).
void try_start() {
    if (g_started || g_gave_up) return;
    rt::Image img;
    if (!rt::find_live_image(img)) {
        if (GetTickCount64() - g_first_try > 10 * 60 * 1000) {
            g_gave_up = true;
            rt::set_status("Gave up: no GTA VI 1.0.2.1 image showed up in 10 minutes.");
        }
        return;
    }
    if (!g_image_seen) {
        g_image_seen = GetTickCount64();
        rt::set_status("Game found. Waiting for it to finish loading...");
    }
    if (GetTickCount64() - g_image_seen < 20000) return;
    std::string error;
    if (rt::start(error)) {
        g_started = true;
        rt::set_tick(&features::tick);
        rt::set_status("Connected. Press Insert to open or hide this menu.");
    } else {
        g_gave_up = true;
        rt::set_status("Couldn't start: " + error);
    }
}

std::string font_path(const char* file) {
    char windir[MAX_PATH];
    GetWindowsDirectoryA(windir, MAX_PATH);
    return std::string(windir) + "\\Fonts\\" + file;
}

ImFont* add_font(const char* file, float size) {
    ImGuiIO& io = ImGui::GetIO();
    ImFont* f = io.Fonts->AddFontFromFileTTF(font_path(file).c_str(), size);
    return f ? f : io.Fonts->AddFontDefault();
}

}  // namespace

void run(HMODULE module, bool start_visible) {
    g_first_try = GetTickCount64();
    g_visible = start_visible;
    if (start_visible) {
        g_started = true;  // preview.exe: draw the menu as if connected (nothing is hooked)
        char page[8] = "";
        if (GetEnvironmentVariableA("VITRAINER_PAGE", page, sizeof(page))) g_page = static_cast<Page>(std::atoi(page) % 7);
        char scroll[8] = "";
        if (GetEnvironmentVariableA("VITRAINER_SCROLL", scroll, sizeof(scroll))) g_preview_scroll = std::max(0, std::atoi(scroll));
    }
    rt::log("VI Trainer loaded.");
    g_preview = start_visible;
    rt::set_status(start_visible ? "" : "Waiting for the game...");  // the preview has no game to wait for

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = module;
    wc.lpszClassName = L"VITrainerPanel";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);
    g_window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, wc.lpszClassName, L"VI Trainer", WS_POPUP, 80, 80, static_cast<int>(kWidth),
                               static_cast<int>(kHeight), nullptr, nullptr, module, nullptr);
    const DWORD round = 2;  // DWMWCP_ROUND on Windows 11
    DwmSetWindowAttribute(g_window, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &round, sizeof(round));

    const bool have_device = create_device(g_window);
    if (!have_device) rt::log("Couldn't create a Direct3D 11 device for the menu.");
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    g_body = add_font("segoeui.ttf", 15.5f);
    g_bold = add_font("seguisb.ttf", 15.5f);
    g_title = add_font("segoeuib.ttf", 22);
    g_small = add_font("segoeui.ttf", 13);
    ImFontConfig icons;
    icons.FontDataOwnedByAtlas = false;
    g_icon = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(kLucideFont), sizeof(kLucideFont), 18, &icons, kIconRanges);
    io.FontDefault = g_body;
    apply_style();
    ImGui_ImplWin32_Init(g_window);
    if (have_device) ImGui_ImplDX11_Init(g_device, g_context);

    bool insert_was_down = false;
    ULONGLONG last_start_try = 0;
    while (!g_quit) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        const ULONGLONG now = GetTickCount64();
        if (now - last_start_try >= 1000) {
            last_start_try = now;
            try_start();
        }
        const bool insert_down = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
        if (insert_down && !insert_was_down && ours(GetForegroundWindow())) g_visible = !g_visible;
        insert_was_down = insert_down;
        if (g_visible != (IsWindowVisible(g_window) != FALSE)) show(g_visible);
        const HWND fg = GetForegroundWindow();
        features::keys_to_game = !g_visible && fg && fg != g_window && ours(fg);

        if (!g_visible || !have_device) {
            Sleep(16);
            continue;
        }
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        draw_frame();
        ImGui::Render();
        const float clear[4] = {kPage.x, kPage.y, kPage.z, 1};
        g_context->OMSetRenderTargets(1, &g_target, nullptr);
        g_context->ClearRenderTargetView(g_target, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_swap->Present(1, 0);  // vsync keeps this window cheap
    }

    // Unload: put the game back the way it was, then unhook
    if (g_started && !start_visible) {
        features::shutdown();
        Sleep(1000);  // a few frames for the queued switch-off to run
        rt::stop();
    }
    if (have_device) ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    destroy_device();
    DestroyWindow(g_window);
    UnregisterClassW(wc.lpszClassName, module);
    rt::log("VI Trainer unloaded.");
}

}  // namespace ui
