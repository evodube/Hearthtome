// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Ui.h"

#include <fstream>
#include "Lang.h"

#include "Config.h"
#include "Overlay.h"

namespace Ui
{
	Fonts F;

	namespace
	{
		float   g_k = 1.0f, g_ox = 0.0f, g_oy = 0.0f, g_w = 1920.0f, g_h = 1080.0f, g_sx = 0.0f, g_sy = 0.0f;
		ImGuiID g_hoverId = 0;
		bool    g_hovering = false;
		void (*g_click)() = nullptr;

		ImU32 Mix(ImU32 a, ImU32 b, float t)
		{
			auto ch = [&](int s) {
				const float x = static_cast<float>((a >> s) & 0xFF), y = static_cast<float>((b >> s) & 0xFF);
				return static_cast<ImU32>(std::clamp(x + (y - x) * t, 0.0f, 255.0f)) << s;
			};
			return ch(0) | ch(8) | ch(16) | ch(24);
		}
	}

	void SetStage(float a_w, float a_h)
	{
		g_w = std::max(1.0f, a_w), g_h = std::max(1.0f, a_h);
		g_k = std::min(g_w / 1920.0f, g_h / 1080.0f);
		g_ox = (g_w - 1920.0f * g_k) * 0.5f;
		g_oy = (g_h - 1080.0f * g_k) * 0.5f;
	}
	float  K() { return g_k; }
	ImVec2 P(float a_x, float a_y) { return ImVec2(g_ox + (a_x + g_sx) * g_k, g_oy + (a_y + g_sy) * g_k); }
	void   SetShake(float a_dx, float a_dy) { g_sx = a_dx, g_sy = a_dy; }
	float  S(float a_px) { return a_px * g_k; }
	ImVec2 Stage(ImVec2 a_s) { return ImVec2((a_s.x - g_ox) / g_k, (a_s.y - g_oy) / g_k); }
	float  ScreenW() { return g_w; }
	float  ScreenH() { return g_h; }
	void   SetClickSound(void (*a_f)()) { g_click = a_f; }
	bool   Hovering() { return g_hovering; }

	ImU32 Alpha(ImU32 a_col, float a_a)
	{
		const int a = static_cast<int>(((a_col >> IM_COL32_A_SHIFT) & 0xFF) * std::clamp(a_a, 0.0f, 1.0f));
		return (a_col & ~IM_COL32_A_MASK) | (static_cast<ImU32>(a) << IM_COL32_A_SHIFT);
	}
	ImU32 Rgba(const int (&c)[3], float a) { return IM_COL32(c[0], c[1], c[2], static_cast<int>(std::clamp(a, 0.0f, 1.0f) * 255)); }

	std::string Upper(std::string a_s)
	{
		for (auto& c : a_s) {
			c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
		}
		return a_s;
	}

	// Letters beyond Latin-1 (a Japanese or Chinese game's names, say) come from a Windows font merged into ours. Each
	// such font file is read once and shared by every size (ImGui would otherwise keep a copy of a 20 MB font per
	// size), and the letters are only merged into sizes while the font atlas stays within the graphics card's limit:
	// a few thousand Japanese letters at every size made an atlas tens of thousands of pixels tall, and the game hung
	// building it the first time the interface opened.
	namespace FontMerge
	{
		inline std::vector<std::unique_ptr<std::pair<std::string, std::vector<char>>>> g_files;
		inline double                                                              g_area = 0.0;
		inline int                                                                 g_skipped = 0;
		inline constexpr double                                                    kBudget = 4096.0 * 6144.0;

		inline int Glyphs(const ImWchar* a_r)
		{
			int n = 0;
			for (; a_r && a_r[0]; a_r += 2) {
				n += static_cast<int>(a_r[1]) - static_cast<int>(a_r[0]) + 1;
			}
			return n;
		}

		inline const std::vector<char>* Bytes(const std::string& a_path)
		{
			for (auto& f : g_files) {
				if (f->first == a_path) {
					return f->second.empty() ? nullptr : &f->second;
				}
			}
			auto          f = std::make_unique<std::pair<std::string, std::vector<char>>>(a_path, std::vector<char>{});
			std::ifstream in(a_path, std::ios::binary | std::ios::ate);
			if (in) {
				const auto n = static_cast<std::size_t>(in.tellg());
				f->second.resize(n);
				in.seekg(0);
				if (!in.read(f->second.data(), static_cast<std::streamsize>(n))) {
					f->second.clear();
				}
			}
			g_files.push_back(std::move(f));
			return g_files.back()->second.empty() ? nullptr : &g_files.back()->second;
		}

		inline bool Merge(ImGuiIO& a_io, const std::string& a_path, float a_px, ImFontConfig* a_cfg, const ImWchar* a_ranges)
		{
			const double over = static_cast<double>(a_cfg->OversampleH > 0 ? a_cfg->OversampleH : 1) * (a_cfg->OversampleV > 0 ? a_cfg->OversampleV : 1);
			const double area = Glyphs(a_ranges) * (a_px + 2.0) * (a_px + 2.0) * over;
			if (area > kBudget / 8.0 || g_area + area > kBudget) {
				++g_skipped;
				return false;
			}
			const auto* b = Bytes(a_path);
			if (!b) {
				return false;
			}
			a_cfg->FontDataOwnedByAtlas = false;  // (ours, kept for the atlas's life)
			if (!a_io.Fonts->AddFontFromMemoryTTF(const_cast<char*>(b->data()), static_cast<int>(b->size()), a_px, a_cfg, a_ranges)) {
				return false;
			}
			g_area += area;
			return true;
		}
	}

	void Setup(float a_screenH)
	{
		(void)a_screenH;
		auto& io = ImGui::GetIO();
		FontMerge::g_area = 0.0;
		FontMerge::g_skipped = 0;
		io.Fonts->Clear();
		char windir[MAX_PATH]{};
		::GetWindowsDirectoryA(windir, MAX_PATH);
		const std::string ours = "Data\\SKSE\\Plugins\\Hearthtome\\Fonts\\";
		const std::string sys = std::string(windir) + "\\Fonts\\";
		std::error_code   ec;
		static const ImWchar kText[] = { 0x0020, 0x00FF, 0x00D7, 0x00D7, 0x2013, 0x2014, 0x2018, 0x201E, 0x2022, 0x2022, 0x2026, 0x2026, 0 };
		// the letters beyond Latin-1 in the spells' names (any language) and the translation, from a Windows font that has them
		std::vector<ImWchar> extra;
		{
			std::set<ImWchar>        cps;
			std::vector<std::string> names;
			if (auto* dh = RE::TESDataHandler::GetSingleton()) {
				for (auto* f : dh->GetFormArray<RE::SpellItem>()) {
					if (f && f->GetName() && *f->GetName()) {
						names.emplace_back(f->GetName());
					}
				}
			}
			for (auto& t : Lang::AllText()) {
				names.push_back(std::move(t));
			}
			names.emplace_back("\xE2\x96\xB3\xE2\x96\xA1\xE2\x97\x8B");  // (the PlayStation buttons' marks)
			for (const auto& n : names) {
				const int wn = ::MultiByteToWideChar(CP_UTF8, 0, n.data(), static_cast<int>(n.size()), nullptr, 0);
				if (wn <= 0) {
					continue;
				}
				std::wstring w(static_cast<size_t>(wn), L'\0');
				::MultiByteToWideChar(CP_UTF8, 0, n.data(), static_cast<int>(n.size()), w.data(), wn);
				for (const wchar_t c : w) {
					if (c > 0xFF && !(c >= 0xD800 && c <= 0xDFFF) && !(c >= 0x2013 && c <= 0x2026)) {
						cps.insert(static_cast<ImWchar>(c));
					}
				}
			}
			extra.assign(cps.begin(), cps.end());
		}
		spdlog::info("Building the interface's fonts: {} letters beyond Latin-1", extra.size());
		struct Fallback
		{
			std::vector<const char*> files;
			ImVector<ImWchar>        ranges;
		};
		std::vector<Fallback> fallbacks;
		{
			auto script = [](ImWchar c) -> int {
				if ((c >= 0xAC00 && c <= 0xD7A3) || (c >= 0x1100 && c <= 0x11FF) || (c >= 0x3130 && c <= 0x318F)) {
					return 0;
				}
				if ((c >= 0x2E80 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFF00 && c <= 0xFFEF)) {
					return 1;
				}
				if (c >= 0x0E00 && c <= 0x0E7F) {
					return 2;
				}
				if (c >= 0x2190 && c <= 0x2BFF) {
					return 4;  // symbols (the controller's marks)
				}
				return 3;
			};
			const std::vector<const char*> files[5] = { { "malgun.ttf", "gulim.ttc" }, { "msyh.ttc", "YuGothM.ttc", "meiryo.ttc", "simsun.ttc", "msgothic.ttc" },
				{ "tahoma.ttf", "leelawui.ttf" }, { "arial.ttf", "segoeui.ttf", "tahoma.ttf" }, { "seguisym.ttf", "segoeui.ttf", "arialuni.ttf" } };
			ImFontGlyphRangesBuilder b[5];
			bool                     any[5]{};
			for (const ImWchar c : extra) {
				const int k = script(c);
				b[k].AddChar(c);
				any[k] = true;
			}
			for (int k = 0; k < 5; ++k) {
				if (any[k]) {
					Fallback f;
					f.files = files[k];
					b[k].BuildRanges(&f.ranges);
					fallbacks.push_back(std::move(f));
				}
			}
		}
		static std::vector<ImVector<ImWchar>> s_ranges;
		s_ranges.clear();
		for (auto& f : fallbacks) {
			s_ranges.push_back(f.ranges);
		}
		auto load = [&](const char* a_file, const char* a_fallback, float a_size) -> ImFont* {
			std::string p = ours + a_file;
			if (!std::filesystem::exists(p, ec)) {
				p = sys + a_fallback;
				if (!std::filesystem::exists(p, ec)) {
					return nullptr;
				}
			}
			ImFontConfig fc;
			fc.OversampleH = 2;
			fc.OversampleV = 1;
			ImFont* font = io.Fonts->AddFontFromFileTTF(p.c_str(), std::max(6.0f, a_size * g_k), &fc, kText);
			if (font) {
				for (size_t i = 0; i < fallbacks.size(); ++i) {
					for (const char* file : fallbacks[i].files) {
						const std::string fp = sys + file;
						if (!std::filesystem::exists(fp, ec)) {
							continue;
						}
						ImFontConfig mc;
						mc.MergeMode = true;
						mc.PixelSnapH = true;
						FontMerge::Merge(io, fp, std::max(6.0f, a_size * g_k), &mc, s_ranges[i].Data);
						break;
					}
				}
			}
			return font;
		};
		F.l17 = load("BarlowCondensed-Light.ttf", "arialn.ttf", 17);
		F.l19 = load("BarlowCondensed-Light.ttf", "arialn.ttf", 19);
		F.l64 = load("BarlowCondensed-Light.ttf", "arialn.ttf", 64);
		F.r14 = load("BarlowCondensed-Regular.ttf", "arialn.ttf", 14);
		F.r15 = load("BarlowCondensed-Regular.ttf", "arialn.ttf", 15);
		F.r17 = load("BarlowCondensed-Regular.ttf", "arialn.ttf", 17);
		F.r20 = load("BarlowCondensed-Regular.ttf", "arialn.ttf", 20);
		F.r22 = load("BarlowCondensed-Regular.ttf", "arialn.ttf", 22);
		F.r24 = load("BarlowCondensed-Regular.ttf", "arialn.ttf", 24);
		F.r30 = load("BarlowCondensed-Regular.ttf", "arialn.ttf", 30);
		F.r40 = load("BarlowCondensed-Regular.ttf", "arialn.ttf", 40);
		F.r46 = load("BarlowCondensed-Regular.ttf", "arialn.ttf", 46);
		F.r52 = load("BarlowCondensed-Regular.ttf", "arialn.ttf", 52);
		F.m20 = load("BarlowCondensed-Medium.ttf", "arialn.ttf", 20);
		F.m26 = load("BarlowCondensed-Medium.ttf", "arialn.ttf", 26);
		ImFont* any = F.r17 ? F.r17 : io.Fonts->AddFontDefault();
		ImFont** const own[] = { &F.l17, &F.l19, &F.l64, &F.r14, &F.r15, &F.r17, &F.r20, &F.r22, &F.r24, &F.r30, &F.r40, &F.r46, &F.r52, &F.m20, &F.m26 };
		for (ImFont** f : own) {
			if (!*f) {
				*f = any;
			}
		}
		// Letters a size went without (too many to build at it) are drawn from the nearest size that has them, stretched: a
		// little soft, but there, not a row of question marks.
		int borrowed = 0;
		if (io.Fonts->Build()) {
			const auto& want = extra;
			std::vector<std::pair<ImFont*, std::vector<std::pair<ImFont*, ImWchar>>>> gaps;
			for (ImFont** f : own) {
				if (std::any_of(gaps.begin(), gaps.end(), [&](const auto& g) { return g.first == *f; })) {
					continue;
				}
				gaps.push_back({ *f, {} });
				for (const ImWchar c : want) {
					if ((*f)->FindGlyphNoFallback(c)) {
						continue;
					}
					ImFont* from = nullptr;
					for (ImFont** o : own) {
						if ((*o)->FindGlyphNoFallback(c) && (!from || std::abs((*o)->FontSize - (*f)->FontSize) < std::abs(from->FontSize - (*f)->FontSize))) {
							from = *o;
						}
					}
					if (from) {
						gaps.back().second.emplace_back(from, c);
					}
				}
			}
			// (each lender looked up above, before any was lent: a borrowed one is never lent on)
			for (auto& [f, list] : gaps) {
				for (const auto& [from, c] : list) {
					const ImFontGlyph g = *from->FindGlyphNoFallback(c);
					const float       k = f->FontSize / from->FontSize;
					f->AddGlyph(nullptr, c, g.X0 * k, g.Y0 * k, g.X1 * k, g.Y1 * k, g.U0, g.V0, g.U1, g.V1, g.AdvanceX * k);
					++borrowed;
				}
				if (!list.empty()) {
					f->BuildLookupTable();
				}
			}
		} else {
			spdlog::error("Interface: the fonts couldn't be built");
		}
		io.FontDefault = F.r17;
		auto& st = ImGui::GetStyle();
		st.WindowRounding = 0.0f;
		st.WindowBorderSize = 0.0f;
		st.WindowPadding = ImVec2(0, 0);
		st.Colors[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);
		if (borrowed) {
			spdlog::info("Interface: {} letters at the larger sizes drawn from a smaller size's, to keep the font atlas within the graphics card's limit", borrowed);
		}
		spdlog::info("Interface: stage x{:.3f} on {:.0f}x{:.0f}, fonts {}; {} letters beyond Latin-1 in the spells' names", g_k, g_w, g_h,
			std::filesystem::exists(ours + "BarlowCondensed-Regular.ttf", ec) ? "ours" : "Windows'", extra.size());
	}

	// ---------------------------------------------------------------- text
	float Measure(ImFont* a_f, const std::string& a_s, float a_track)
	{
		if (!a_f) {
			return 0.0f;
		}
		const float size = a_f->FontSize;
		float       w = 0.0f;
		const char* p = a_s.c_str();
		const char* end = p + a_s.size();
		int         n = 0;
		while (p < end) {
			const unsigned char c = static_cast<unsigned char>(*p);
			const int           len = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
			w += a_f->CalcTextSizeA(size, FLT_MAX, 0.0f, p, (std::min)(p + len, end)).x;
			p += len;
			++n;
		}
		w += a_track * size * std::max(0, n - 1);
		return w / g_k;
	}

	float Text(ImDrawList* a_dl, ImFont* a_f, float a_x, float a_y, ImU32 a_col, const std::string& a_s, float a_track, float a_shadow)
	{
		if (!a_f) {
			return 0.0f;
		}
		const float  size = a_f->FontSize;
		const ImVec2 at = P(a_x, a_y);
		float        x = at.x;
		const char*  p = a_s.c_str();
		const char*  end = p + a_s.size();
		while (p < end) {
			const unsigned char c = static_cast<unsigned char>(*p);
			const int           len = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
			const char*         q = (std::min)(p + len, end);
			if (a_shadow > 0.0f) {
				const ImU32 sh = Alpha(IM_COL32(0, 0, 0, 255), a_shadow * (((a_col >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f));
				a_dl->AddText(a_f, size, ImVec2(x, at.y + S(2)), sh, p, q);
				a_dl->AddText(a_f, size, ImVec2(x + S(1), at.y + S(1)), Alpha(sh, 0.5f), p, q);
			}
			a_dl->AddText(a_f, size, ImVec2(x, at.y), a_col, p, q);
			x += a_f->CalcTextSizeA(size, FLT_MAX, 0.0f, p, q).x + a_track * size;
			p = q;
		}
		return (x - at.x) / g_k;
	}

	void TextC(ImDrawList* a_dl, ImFont* a_f, float a_cx, float a_y, ImU32 a_col, const std::string& a_s, float a_track, float a_shadow)
	{
		Text(a_dl, a_f, a_cx - Measure(a_f, a_s, a_track) * 0.5f, a_y, a_col, a_s, a_track, a_shadow);
	}
	void TextR(ImDrawList* a_dl, ImFont* a_f, float a_rx, float a_y, ImU32 a_col, const std::string& a_s, float a_track, float a_shadow)
	{
		Text(a_dl, a_f, a_rx - Measure(a_f, a_s, a_track), a_y, a_col, a_s, a_track, a_shadow);
	}

	float Para(ImDrawList* a_dl, ImFont* a_f, float a_x, float a_y, float a_wrap, ImU32 a_col, const std::string& a_s, float a_lineH, bool a_center, bool a_draw)
	{
		// word wrapped (by spaces), as the browser wraps it
		std::vector<std::string> lines;
		std::string              cur;
		std::size_t              i = 0;
		while (i <= a_s.size()) {
			const auto  sp = a_s.find(' ', i);
			const auto  word = a_s.substr(i, sp == std::string::npos ? std::string::npos : sp - i);
			const auto  tryLine = cur.empty() ? word : cur + " " + word;
			if (!cur.empty() && Measure(a_f, tryLine) > a_wrap) {
				lines.push_back(cur);
				cur = word;
			} else {
				cur = tryLine;
			}
			if (sp == std::string::npos) {
				break;
			}
			i = sp + 1;
		}
		if (!cur.empty()) {
			lines.push_back(cur);
		}
		const float size = a_f->FontSize / g_k, lh = size * a_lineH;
		float       y = a_y + (lh - size) * 0.5f;
		if (a_draw) {
			for (const auto& l : lines) {
				if (a_center) {
					TextC(a_dl, a_f, a_x + a_wrap * 0.5f, y, a_col, l);
				} else {
					Text(a_dl, a_f, a_x, y, a_col, l);
				}
				y += lh;
			}
		}
		return lh * static_cast<float>(lines.size());
	}

	// ---------------------------------------------------------------- the interface styles
	namespace
	{
		int g_look = 1;
		struct Tones
		{
			ImU32 text, textHi, bright, muted, faint, bronze, bronzeHi, bronzeLo, frame, well, red, redHi, redEdge, good, hot;
		};
		const Tones kTones[4] = {
			// Forged: bone text, the bronze of the Hearth mods' plates, ember for what's chosen
			{ IM_COL32(235, 229, 214, 255), IM_COL32(245, 240, 228, 255), IM_COL32(255, 255, 255, 255), IM_COL32(166, 159, 143, 255), IM_COL32(110, 105, 95, 255),
				IM_COL32(201, 164, 107, 255), IM_COL32(220, 160, 100, 255), IM_COL32(168, 112, 60, 255), IM_COL32(120, 98, 64, 255), IM_COL32(60, 56, 50, 255),
				IM_COL32(90, 56, 30, 255), IM_COL32(255, 179, 90, 255), IM_COL32(220, 160, 100, 255), IM_COL32(159, 211, 138, 255), IM_COL32(255, 122, 92, 255) },
			// Dear Diary
			{ IM_COL32(0xe7, 0xc8, 0xa6, 255), IM_COL32(0xfb, 0xe3, 0xc6, 255), IM_COL32(0xff, 0xf0, 0xdc, 255), IM_COL32(0xb8, 0x98, 0x7a, 255), IM_COL32(0x7d, 0x67, 0x56, 255),
				IM_COL32(0x8a, 0x64, 0x46, 255), IM_COL32(0xc4, 0x94, 0x6a, 255), IM_COL32(0x6e, 0x50, 0x38, 255), IM_COL32(0x3b, 0x2b, 0x1f, 255), IM_COL32(0x4a, 0x36, 0x26, 255),
				IM_COL32(0x8c, 0x1a, 0x12, 255), IM_COL32(0xb8, 0x28, 0x1c, 255), IM_COL32(0xa0, 0x40, 0x2c, 255), IM_COL32(0x4c, 0xbb, 0x4c, 255), IM_COL32(0xe8, 0x90, 0x7c, 255) },
			// Skyrim: off-white type, grey, white for what's chosen
			{ IM_COL32(241, 238, 232, 255), IM_COL32(250, 248, 244, 255), IM_COL32(255, 255, 255, 255), IM_COL32(158, 155, 150, 255), IM_COL32(105, 103, 99, 255),
				IM_COL32(200, 197, 190, 255), IM_COL32(255, 255, 255, 255), IM_COL32(120, 118, 114, 255), IM_COL32(90, 88, 84, 255), IM_COL32(60, 60, 58, 255),
				IM_COL32(70, 70, 68, 255), IM_COL32(236, 233, 226, 255), IM_COL32(200, 200, 196, 255), IM_COL32(140, 196, 128, 255), IM_COL32(214, 96, 80, 255) },
			// SkyUI: white type, grey labels, a light grey bar for what's chosen
			{ IM_COL32(236, 236, 236, 255), IM_COL32(255, 255, 255, 255), IM_COL32(255, 255, 255, 255), IM_COL32(150, 150, 150, 255), IM_COL32(100, 100, 100, 255),
				IM_COL32(130, 130, 130, 255), IM_COL32(210, 210, 210, 255), IM_COL32(90, 90, 90, 255), IM_COL32(80, 80, 80, 255), IM_COL32(56, 56, 56, 255),
				IM_COL32(78, 78, 78, 255), IM_COL32(230, 230, 230, 255), IM_COL32(170, 170, 170, 255), IM_COL32(118, 196, 96, 255), IM_COL32(214, 82, 72, 255) },
		};
		// a band that fades at its ends, hairlines over and under it that fade too (the game's menus; the Forged look)
		void BandP(ImDrawList* dl, float x, float y, float w, float h, float a, float a_dark = 0.8f)
		{
			const float e = w * 0.16f;
			const ImU32 c0 = IM_COL32(0, 0, 0, 0), c1 = Alpha(IM_COL32(0, 0, 0, 255), a_dark * a);
			dl->AddRectFilledMultiColor(P(x - e, y), P(x, y + h), c0, c1, c1, c0);
			dl->AddRectFilled(P(x, y), P(x + w, y + h), c1);
			dl->AddRectFilledMultiColor(P(x + w, y), P(x + w + e, y + h), c1, c0, c0, c1);
			const ImU32 l0 = Alpha(IM_COL32(235, 229, 214, 0), a), l1 = Alpha(IM_COL32(235, 229, 214, 255), 0.6f * a);
			for (const float yy : { y, y + h - 1 }) {
				dl->AddRectFilledMultiColor(P(x - e * 0.4f, yy), P(x + w * 0.5f, yy + 1), l0, l1, l1, l0);
				dl->AddRectFilledMultiColor(P(x + w * 0.5f, yy), P(x + w + e * 0.4f, yy + 1), l1, l0, l0, l1);
			}
		}
	}
	void SetLook(int a_style)
	{
		g_look = std::clamp(a_style, 0, 3);
		const auto& t = kTones[g_look];
		kText = t.text, kTextHi = t.textHi, kBright = t.bright, kMuted = t.muted, kFaint = t.faint, kBronze = t.bronze, kBronzeHi = t.bronzeHi, kBronzeLo = t.bronzeLo;
		kFrame = t.frame, kWell = t.well, kRed = t.red, kRedHi = t.redHi, kRedEdge = t.redEdge, kGood = t.good, kHot = t.hot;
	}
	int Look() { return g_look; }

	// ---------------------------------------------------------------- the pieces, by the style (Dear Diary's the mod's own)
	void Page(ImDrawList* dl, float x, float y, float w, float h, float a)
	{
		if (g_look == 0) {  // Forged: a soft shadow, dark iron, a bronze edge and a fainter line inside it
			for (int k = 3; k >= 1; --k) {
				dl->AddRectFilled(P(x - 2.0f * k, y + 2.0f * k), P(x + w + 2.0f * k, y + h + 4.0f * k), Alpha(IM_COL32(0, 0, 0, 255), 0.13f * a));
			}
			dl->AddRectFilled(P(x, y), P(x + w, y + h), Alpha(IM_COL32(12, 10, 8, 255), 0.88f * a));
			dl->AddRect(P(x, y), P(x + w, y + h), Alpha(IM_COL32(201, 164, 107, 255), 0.55f * a), 0, 0, S(1));
			dl->AddRect(P(x + 4, y + 4), P(x + w - 4, y + h - 4), Alpha(IM_COL32(201, 164, 107, 255), 0.2f * a), 0, 0, S(1));
			return;
		}
		if (g_look == 2) {  // Skyrim: the game's band
			BandP(dl, x, y, w, h, a);
			return;
		}
		if (g_look == 3) {  // SkyUI: flat near-black, a thin grey line, square corners
			dl->AddRectFilled(P(x, y), P(x + w, y + h), Alpha(IM_COL32(0, 0, 0, 255), 0.82f * a));
			dl->AddRect(P(x, y), P(x + w, y + h), Alpha(IM_COL32(255, 255, 255, 255), 0.25f * a), 0, 0, S(1));
			dl->AddRectFilled(P(x + 1, y + 1), P(x + w - 1, y + 3), Alpha(IM_COL32(255, 255, 255, 255), 0.05f * a));
			return;
		}
		// its shadow (0 30px 80px rgba(0,0,0,.85))
		for (int k = 8; k >= 1; --k) {
			const float g = 80.0f * k / 8.0f;
			dl->AddRectFilled(P(x - g * 0.5f, y + 30 - g * 0.5f), P(x + w + g * 0.5f, y + h + 30 + g * 0.5f), Alpha(IM_COL32(0, 0, 0, 255), 0.85f * a / 8.0f), S(g * 0.6f));
		}
		// the page: a radial gradient (ellipse at 55% 35%: #1a1817, #0f0e0e at 55%, #080808)
		const int   nx = 10, ny = 8;
		auto        col = [&](float u, float v) {
            const float dx = (u - 0.55f) / 0.7f, dy = (v - 0.35f) / 0.75f, d = std::sqrt(dx * dx + dy * dy);
            const ImU32 c0 = IM_COL32(0x1a, 0x18, 0x17, 255), c1 = IM_COL32(0x0f, 0x0e, 0x0e, 255), c2 = IM_COL32(0x08, 0x08, 0x08, 255);
            const ImU32 c = d < 0.55f ? Mix(c0, c1, d / 0.55f) : Mix(c1, c2, std::min(1.0f, (d - 0.55f) / 0.45f));
            return Alpha(c, a);
		};
		for (int j = 0; j < ny; ++j) {
			for (int i = 0; i < nx; ++i) {
				const float u0 = static_cast<float>(i) / nx, u1 = static_cast<float>(i + 1) / nx, v0 = static_cast<float>(j) / ny, v1 = static_cast<float>(j + 1) / ny;
				dl->AddRectFilledMultiColor(P(x + w * u0, y + h * v0), P(x + w * u1, y + h * v1), col(u0, v0), col(u1, v0), col(u1, v1), col(u0, v1));
			}
		}
		// its frame: a black line outside, the bronze-brown border, 3 px of black inside, a faint bronze line
		dl->AddRect(P(x - 1, y - 1), P(x + w + 1, y + h + 1), Alpha(IM_COL32(0, 0, 0, 255), a), 0, 0, S(1));
		dl->AddRect(P(x, y), P(x + w, y + h), Alpha(kFrame, a), S(2), 0, S(1));
		dl->AddRect(P(x + 1, y + 1), P(x + w - 1, y + h - 1), Alpha(IM_COL32(0, 0, 0, 255), a), 0, 0, S(3));
		dl->AddRect(P(x + 3.5f, y + 3.5f), P(x + w - 3.5f, y + h - 3.5f), Alpha(IM_COL32(160, 118, 84, 255), 0.45f * a), 0, 0, S(1));
		// the bracket corners: an L, an inner L, a red dot at the bend
		for (int c = 0; c < 4; ++c) {
			const float sx = (c & 1) ? -1.0f : 1.0f, sy = (c & 2) ? -1.0f : 1.0f;
			const float ox = (c & 1) ? x + w + 2 : x - 2, oy = (c & 2) ? y + h + 2 : y - 2;
			auto        q = [&](float px, float py) { return P(ox + px * sx, oy + py * sy); };
			const ImVec2 l1[3] = { q(3, 28), q(3, 3), q(28, 3) }, l2[3] = { q(7, 20), q(7, 7), q(20, 7) };
			dl->AddPolyline(l1, 3, Alpha(IM_COL32(0x9a, 0x72, 0x50, 255), a), 0, S(1.5f));
			dl->AddPolyline(l2, 3, Alpha(kBronzeLo, a), 0, S(1.0f));
			dl->AddCircleFilled(q(3, 3), S(2.4f), Alpha(IM_COL32(0xa3, 0x24, 0x1a, 255), a), 12);
		}
	}

	void Knot(ImDrawList* dl, float x, float y, float w, float a)
	{
		if (g_look != 1) {  // the others: a hairline (Forged's fades out, with a small diamond at its start; SkyUI's plain)
			if (w <= 0) {
				return;
			}
			const ImU32 c1 = g_look == 3 ? Alpha(IM_COL32(255, 255, 255, 255), 0.18f * a) : Alpha(kText, 0.6f * a), c0 = g_look == 3 ? c1 : Alpha(kText, 0.0f);
			dl->AddRectFilledMultiColor(P(x, y + 6), P(x + w, y + 7), c1, c0, c0, c1);
			if (g_look == 0) {
				const float r = 4;
				dl->AddQuad(P(x + r, y + 6.5f - r), P(x + 2 * r, y + 6.5f), P(x + r, y + 6.5f + r), P(x, y + 6.5f), Alpha(kText, 0.8f * a), S(1));
			}
			return;
		}
		// (the knot is 26 x 14, its rule two lines at 5 and 8 from x + 24)
		const ImU32  c = Alpha(kBronze, a);
		auto         q = [&](float px, float py) { return P(x + px, y + py); };
		const ImVec2 ch1[3] = { q(2, 2), q(9, 7), q(2, 12) }, ch2[3] = { q(8, 2), q(15, 7), q(8, 12) };
		dl->AddPolyline(ch1, 3, c, 0, S(1.4f));
		dl->AddPolyline(ch2, 3, c, 0, S(1.4f));
		dl->AddBezierQuadratic(q(2, 2), q(6, 7), q(2, 12), Alpha(kBronze, 0.7f * a), S(1.4f), 8);
		dl->AddCircle(q(15.5f, 7), S(1.6f), c, 10, S(1.4f));
		if (w > 24) {
			dl->AddRectFilled(q(24, 5), q(w, 6), c);
			dl->AddRectFilled(q(24, 8), q(w, 9), c);
		}
	}

	void Head(ImDrawList* dl, float x, float y, float w, const std::string& s, float a)
	{
		const auto  t = Upper(s);
		const float tw = t.empty() ? -10.0f : Text(dl, F.r17, x, y, Alpha(kTextHi, a), t, 0.14f);
		Knot(dl, x + tw + 10, y + 3, w - tw - 10, a);
	}

	void Key(ImDrawList* dl, float x, float y, const std::string& k, float a, float* a_w)
	{
		const auto  t = Upper(k);
		const float w = std::max(24.0f, Measure(F.r15, t, 0.04f) + 14);
		if (g_look == 1) {
			dl->AddRect(P(x, y), P(x + w, y + 24), Alpha(kBronze, a), S(5), 0, S(1));
		} else if (g_look == 3) {  // SkyUI's: a filled dark grey cap
			dl->AddRectFilled(P(x, y), P(x + w, y + 24), Alpha(IM_COL32(52, 52, 52, 255), 0.92f * a), S(3));
			dl->AddRect(P(x, y), P(x + w, y + 24), Alpha(IM_COL32(255, 255, 255, 255), 0.16f * a), S(3), 0, S(1));
		} else {  // the game's: a light outline on a dark cap
			dl->AddRectFilled(P(x, y), P(x + w, y + 24), Alpha(IM_COL32(0, 0, 0, 255), 0.45f * a), S(3));
			dl->AddRect(P(x, y), P(x + w, y + 24), Alpha(IM_COL32(235, 229, 214, 255), 0.55f * a), S(3), 0, S(1));
		}
		TextC(dl, F.r15, x + w * 0.5f, y + 3, Alpha(g_look == 1 ? kText : IM_COL32(255, 255, 255, 255), a), t, 0.04f);
		if (a_w) {
			*a_w = w;
		}
	}

	// ---------------------------------------------------------------- buttons
	namespace
	{
		const ImGuiWindowFlags kBare = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
		                               ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus;
	}

	bool BeginArea(const char* a_id)
	{
		g_hovering = false;
		ImGui::SetNextWindowPos(ImVec2(0, 0));
		ImGui::SetNextWindowSize(ImVec2(g_w, g_h));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
		const bool open = ImGui::Begin(a_id, nullptr, kBare);
		ImGui::PopStyleVar(2);
		return open;
	}
	void EndArea() { ImGui::End(); }

	bool Clicked(const char* a_id, float x, float y, float w, float h, bool* a_hovered, bool a_enabled)
	{
		ImGui::SetCursorScreenPos(P(x, y));
		const bool r = ImGui::InvisibleButton(a_id, ImVec2(std::max(1.0f, S(w)), std::max(1.0f, S(h))));
		const bool hv = ImGui::IsItemHovered();
		const auto id = ImGui::GetItemID();
		if (hv && a_enabled) {
			g_hovering = true;
			g_hoverId = id;
		} else if (g_hoverId == id) {
			g_hoverId = 0;
		}
		if (a_hovered) {
			*a_hovered = hv && a_enabled;
		}
		if (r && a_enabled && g_click) {
			g_click();
		}
		return r && a_enabled;
	}

	float ButtonWidth(const std::string& a_label, ImFont* a_f, float a_pad) { return Measure(a_f ? a_f : F.r17, Upper(a_label), 0.1f) + a_pad * 2; }

	bool Button(const char* a_id, const std::string& a_label, float x, float y, float w, bool a_main, bool a_enabled, float h, ImFont* a_f)
	{
		auto*      dl = ImGui::GetWindowDrawList();
		bool       hov = false;
		const bool r = Clicked(a_id, x, y, w, h, &hov, a_enabled);
		const float a = a_enabled ? 1.0f : 0.55f;
		if (g_look != 1) {  // the other styles' buttons
			ImFont*     f = a_f ? a_f : F.r17;
			const float fs = f->FontSize / K();
			ImU32       tc = kText;
			if (g_look == 0) {  // Forged: dark with a hairline; the main one ember-brown
				if (a_main) {
					dl->AddRectFilledMultiColor(P(x, y), P(x + w, y + h), Alpha(IM_COL32(58, 36, 20, 255), a), Alpha(IM_COL32(58, 36, 20, 255), a), Alpha(IM_COL32(34, 21, 12, 255), a),
						Alpha(IM_COL32(34, 21, 12, 255), a));
					dl->AddRect(P(x, y), P(x + w, y + h), Alpha(hov ? IM_COL32(220, 160, 100, 255) : IM_COL32(168, 112, 60, 255), a), S(2), 0, S(1));
				} else {
					dl->AddRectFilled(P(x, y), P(x + w, y + h), Alpha(IM_COL32(10, 9, 8, 255), 0.66f * a), S(2));
					dl->AddRect(P(x, y), P(x + w, y + h), Alpha(IM_COL32(235, 229, 214, 255), (hov ? 0.6f : 0.28f) * a), S(2), 0, S(1));
				}
			} else if (g_look == 2) {  // Skyrim: the word on the band, lit under the pointer with a faint band and a hairline
				if (hov) {
					const ImU32 c0 = IM_COL32(255, 255, 255, 0), c1 = Alpha(IM_COL32(255, 255, 255, 255), 0.1f * a);
					dl->AddRectFilledMultiColor(P(x, y), P(x + w * 0.5f, y + h), c0, c1, c1, c0);
					dl->AddRectFilledMultiColor(P(x + w * 0.5f, y), P(x + w, y + h), c1, c0, c0, c1);
					dl->AddRectFilled(P(x, y + h - 1), P(x + w, y + h), Alpha(IM_COL32(235, 229, 214, 255), 0.5f * a));
				}
				tc = hov ? kBright : a_main ? kText : kMuted;
			} else {  // SkyUI: flat, a thin grey line, lit under the pointer
				dl->AddRectFilled(P(x, y), P(x + w, y + h), hov ? Alpha(IM_COL32(255, 255, 255, 255), 0.16f * a) : a_main ? Alpha(IM_COL32(255, 255, 255, 255), 0.06f * a) : Alpha(IM_COL32(0, 0, 0, 255), 0.6f * a));
				dl->AddRect(P(x, y), P(x + w, y + h), Alpha(IM_COL32(255, 255, 255, 255), (hov ? 0.55f : 0.25f) * a), 0, 0, S(1));
				tc = hov || a_main ? kBright : kText;
			}
			TextC(dl, f, x + w * 0.5f + 0.05f * fs, y + (h - fs) * 0.5f - 1, Alpha(tc, a), Upper(a_label), 0.1f);
			return r;
		}
		if (hov) {
			for (int k = 3; k >= 1; --k) {
				dl->AddRect(P(x - k * 2.5f, y - k * 2.5f), P(x + w + k * 2.5f, y + h + k * 2.5f),
					a_main ? IM_COL32(163, 36, 26, static_cast<int>(0.45f * 255 / (k + 1))) : IM_COL32(160, 118, 84, static_cast<int>(0.25f * 255 / (k + 1))), S(4 + k), 0, S(2.5f));
			}
		}
		ImU32 top = IM_COL32(0x17, 0x13, 0x13, 255), bot = IM_COL32(0x0b, 0x09, 0x09, 255), edge = IM_COL32(0x5a, 0x42, 0x30, 255), tc = kText;
		if (a_main) {
			top = hov ? IM_COL32(0xa3, 0x24, 0x1a, 255) : IM_COL32(0x8a, 0x1c, 0x12, 255);
			bot = hov ? IM_COL32(0x6a, 0x13, 0x0c, 255) : IM_COL32(0x56, 0x0f, 0x0a, 255);
			edge = IM_COL32(0xb0, 0x56, 0x3c, 255);
			tc = kTextHi;
		} else if (hov) {
			edge = kBronzeHi, tc = kBright;
		}
		dl->AddRectFilledMultiColor(P(x, y), P(x + w, y + h), Alpha(top, a), Alpha(top, a), Alpha(bot, a), Alpha(bot, a));
		dl->AddRect(P(x, y), P(x + w, y + h), Alpha(edge, a), S(3), 0, S(1));
		ImFont* f = a_f ? a_f : F.r17;
		const float fs = f->FontSize / K();
		TextC(dl, f, x + w * 0.5f + 0.05f * fs, y + (h - fs) * 0.5f - 1, Alpha(tc, a), Upper(a_label), 0.1f);
		return r;
	}

	int Seg(const char* a_id, float x, float y, const std::vector<std::string>& a_items, int a_on, float* a_w)
	{
		auto*              dl = ImGui::GetWindowDrawList();
		std::vector<float> ws;
		float              total = 4;
		for (const auto& s : a_items) {
			ws.push_back(Measure(F.r15, Upper(s), 0.06f) + 24);
			total += ws.back();
		}
		const float h = 15 * 1.2f + 14 + 4;
		dl->AddRectFilled(P(x, y), P(x + total, y + h), IM_COL32(5, 5, 5, 255));
		dl->AddRect(P(x, y), P(x + total, y + h), kWell, S(2), 0, S(1));
		float bx = x + 2;
		int   hit = -1;
		for (std::size_t i = 0; i < a_items.size(); ++i) {
			ImGui::PushID(static_cast<int>(i));
			bool hov = false;
			if (Clicked(a_id, bx, y + 2, ws[i], h - 4, &hov)) {
				hit = static_cast<int>(i);
			}
			ImGui::PopID();
			const bool on = static_cast<int>(i) == a_on;
			if (on && g_look == 1) {
				dl->AddRectFilledMultiColor(P(bx, y + 2), P(bx + ws[i], y + h - 2), IM_COL32(0x7a, 0x18, 0x10, 255), IM_COL32(0x7a, 0x18, 0x10, 255),
					IM_COL32(0x4e, 0x0e, 0x09, 255), IM_COL32(0x4e, 0x0e, 0x09, 255));
				dl->AddRect(P(bx, y + 2), P(bx + ws[i], y + h - 2), kRedEdge, 0, 0, S(1));
			} else if (on) {  // (the others: ember-brown, the game's white outline, SkyUI's light bar)
				dl->AddRectFilled(P(bx, y + 2), P(bx + ws[i], y + h - 2), g_look == 0 ? IM_COL32(90, 56, 30, 255) : g_look == 2 ? IM_COL32(255, 255, 255, 30) : IM_COL32(255, 255, 255, 46));
				if (g_look != 3) {
					dl->AddRect(P(bx, y + 2), P(bx + ws[i], y + h - 2), g_look == 0 ? IM_COL32(220, 160, 100, 255) : IM_COL32(255, 255, 255, 200), 0, 0, S(1));
				}
			}
			TextC(dl, F.r15, bx + ws[i] * 0.5f + 0.5f, y + 2 + 7, on || hov ? kTextHi : kMuted, Upper(a_items[i]), 0.06f);
			bx += ws[i];
		}
		if (a_w) {
			*a_w = total;
		}
		return hit;
	}

	void Cursor()
	{
		auto&        io = ImGui::GetIO();
		auto*        dl = ImGui::GetForegroundDrawList();
		const ImVec2 m = io.MousePos;
		const float  s = std::max(0.7f, K());
		const ImVec2 p[7] = { { m.x, m.y }, { m.x, m.y + 22 * s }, { m.x + 5.5f * s, m.y + 17 * s }, { m.x + 9.5f * s, m.y + 25 * s },
			{ m.x + 12.5f * s, m.y + 23.5f * s }, { m.x + 8.5f * s, m.y + 15.5f * s }, { m.x + 15.5f * s, m.y + 15.5f * s } };
		dl->AddTriangleFilled(p[0], p[1], p[6], kTextHi);
		dl->AddQuadFilled(p[2], p[3], p[4], p[5], kTextHi);
		dl->AddPolyline(p, 7, IM_COL32(20, 16, 12, 255), ImDrawFlags_Closed, 1.4f * s);
	}
}
