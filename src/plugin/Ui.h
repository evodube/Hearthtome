// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>

// The preview's interface, drawn with ImGui: the Dear Diary look (bronze-framed black pages, warm text, Barlow
// Condensed in capitals on labels). Laid out on the preview's 1920 x 1080 stage, fitted to the screen as the preview
// fits it to the window (the whole stage shown, in the middle).
namespace Ui
{
	struct Fonts
	{
		// Barlow Condensed: Light (300), Regular (400), Medium (500), at the preview's sizes (px on the stage)
		ImFont *l17 = nullptr, *l19 = nullptr, *l64 = nullptr;
		ImFont *r14 = nullptr, *r15 = nullptr, *r17 = nullptr, *r20 = nullptr, *r22 = nullptr, *r24 = nullptr, *r30 = nullptr, *r40 = nullptr,
			   *r46 = nullptr, *r52 = nullptr;
		ImFont *m20 = nullptr, *m26 = nullptr;
	};
	extern Fonts F;

	// the interface's colours: the Dear Diary look's, or (SetLook) another style's in their places
	inline ImU32 kText = IM_COL32(0xe7, 0xc8, 0xa6, 255), kTextHi = IM_COL32(0xfb, 0xe3, 0xc6, 255), kBright = IM_COL32(0xff, 0xf0, 0xdc, 255),
						   kMuted = IM_COL32(0xb8, 0x98, 0x7a, 255), kFaint = IM_COL32(0x7d, 0x67, 0x56, 255), kBronze = IM_COL32(0x8a, 0x64, 0x46, 255),
						   kBronzeHi = IM_COL32(0xc4, 0x94, 0x6a, 255), kBronzeLo = IM_COL32(0x6e, 0x50, 0x38, 255), kFrame = IM_COL32(0x3b, 0x2b, 0x1f, 255),
						   kWell = IM_COL32(0x4a, 0x36, 0x26, 255), kRed = IM_COL32(0x8c, 0x1a, 0x12, 255), kRedHi = IM_COL32(0xb8, 0x28, 0x1c, 255),
						   kRedEdge = IM_COL32(0xa0, 0x40, 0x2c, 255), kGood = IM_COL32(0x4c, 0xbb, 0x4c, 255), kHot = IM_COL32(0xe8, 0x90, 0x7c, 255);

	// the interface style: 0 Forged (the Hearth mods' own bands and bone text), 1 Dear Diary (this mod's own), 2 Skyrim
	// (the game's own bands and white type), 3 SkyUI (flat black panels in thin grey lines); its colours into the k* above
	void SetLook(int a_style);
	int  Look();

	// the stage: 1920 x 1080 fitted to the screen
	void   SetStage(float a_w, float a_h);
	float  K();                   // stage px to screen px
	ImVec2 P(float a_x, float a_y);  // a stage point on the screen
	float  S(float a_px);         // a stage length on the screen
	ImVec2 Stage(ImVec2 a_screen);  // a screen point on the stage
	float  ScreenW();
	float  ScreenH();
	void   SetShake(float a_dx, float a_dy);  // the stage shaken (a missed rune): stage px

	void  Setup(float a_screenH);  // the fonts, at the screen's size
	ImU32 Alpha(ImU32 a_col, float a_a);
	ImU32 Rgba(const int (&a_rgb)[3], float a_a);
	std::string Upper(std::string a_s);

	// text at stage positions; a_track: letter spacing (em)
	float Measure(ImFont* a_f, const std::string& a_s, float a_track = 0.0f);  // (stage px)
	float Text(ImDrawList* a_dl, ImFont* a_f, float a_x, float a_y, ImU32 a_col, const std::string& a_s, float a_track = 0.0f, float a_shadow = 0.0f);
	void  TextC(ImDrawList* a_dl, ImFont* a_f, float a_cx, float a_y, ImU32 a_col, const std::string& a_s, float a_track = 0.0f, float a_shadow = 0.0f);
	void  TextR(ImDrawList* a_dl, ImFont* a_f, float a_rx, float a_y, ImU32 a_col, const std::string& a_s, float a_track = 0.0f, float a_shadow = 0.0f);
	// a paragraph wrapped to a width (stage px): its height; a_center: each line centred on x + wrap / 2
	float Para(ImDrawList* a_dl, ImFont* a_f, float a_x, float a_y, float a_wrap, ImU32 a_col, const std::string& a_s, float a_lineH = 1.45f, bool a_center = false,
		bool a_draw = true);

	// the Dear Diary pieces
	void Page(ImDrawList* a_dl, float a_x, float a_y, float a_w, float a_h, float a_a = 1.0f);  // a framed page, its corners
	void Head(ImDrawList* a_dl, float a_x, float a_y, float a_w, const std::string& a_s, float a_a = 1.0f);  // a section head and its knotted rule
	void Knot(ImDrawList* a_dl, float a_x, float a_y, float a_w, float a_a = 1.0f);  // the knotted rule alone
	void Key(ImDrawList* a_dl, float a_x, float a_y, const std::string& a_k, float a_a = 1.0f, float* a_w = nullptr);  // a key in its bronze outline

	// buttons (inside an area): true when clicked
	bool BeginArea(const char* a_id);
	void EndArea();
	bool Clicked(const char* a_id, float a_x, float a_y, float a_w, float a_h, bool* a_hovered = nullptr, bool a_enabled = true);
	bool Button(const char* a_id, const std::string& a_label, float a_x, float a_y, float a_w, bool a_main, bool a_enabled = true, float a_h = 44, ImFont* a_f = nullptr);
	float ButtonWidth(const std::string& a_label, ImFont* a_f = nullptr, float a_pad = 24);
	// a segmented choice (the difficulty): the one picked, or -1
	int  Seg(const char* a_id, float a_x, float a_y, const std::vector<std::string>& a_items, int a_on, float* a_w = nullptr);
	bool Hovering();  // the pointer is over a button

	void Cursor();  // the pointer (when the game's own isn't shown)
	void SetClickSound(void (*a_f)());
}
