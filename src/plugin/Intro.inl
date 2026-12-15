// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
//
// The intro and the outro (the settings' Look > "Intro and outro"), as the preview's:
//  - the intro: the spell's name rises over the ring, and the song's first bar counts you in (3, 2, 1) before the
//    first rune arrives;
//  - the outro: closing the result fades everything to black before the world comes back.
// All of the drawing is here. Turned off, neither is drawn and the song starts as soon as the rite begins (in Rite.cpp,
// g_intro, kIntro, g_outro and kOutro are all there is of them).
//
// Included inside Rite.cpp's anonymous namespace (from RiteUi.inl).

double IntroStep(double a, double b, double x)
{
	const double t = Clamp((x - a) / (b - a), 0, 1);
	return t * t * (3 - 2 * t);
}

void DrawIntro(ImDrawList* dl)
{
	if (g_phase != Phase::Rite || !g_intro) {
		return;
	}
	const double b = g_rite.beat(), H = g_H, T = H + kIntro;
	if (T < 0 || H > 4 * b + .3) {
		return;
	}
	const float A = static_cast<float>(g_open);
	// the spell's name, rising over the ring
	const float na = static_cast<float>(IntroStep(.15, .55, T) * (1 - IntroStep(kIntro - .1, kIntro + .35, T))) * A;
	if (na > .01f) {
		const float y = static_cast<float>(CY - 178 - 10 * IntroStep(.15, .9, T));
		TextC(dl, F.r52, CX + 1, y + 2, IM_COL32(0, 0, 0, static_cast<int>(200 * na)), Upper(g_spell), .05f);
		TextC(dl, F.r52, CX, y, Alpha(kTextHi, na), Upper(g_spell), .05f);
		TextC(dl, F.r17, CX, y + 62, Alpha(kMuted, na), Upper(TrF("{} · {}", Tr(g_rite.school().key), Tr(g_rite.tier().name))), .18f);
	}
	// the count-in: the first bar's second, third and fourth beats
	for (int k = 1; k <= 3; ++k) {
		if (H >= k * b && H < (k + 1) * b) {
			const double f = (H - k * b) / b;
			const float  ca = static_cast<float>(std::pow(1 - f, 1.5)) * A;
			const auto   n = std::to_string(4 - k);
			if (!Calm()) {
				BeginLight(dl);
				Light(dl, true);
				SoftDot(dl, P(CX, CY), S(90), SC(.3f * ca));
				Light(dl, false);
				EndLight();
			}
			TextC(dl, F.l64, CX + 1, CY - 38 + 2, IM_COL32(0, 0, 0, static_cast<int>(200 * ca)), n);
			TextC(dl, F.l64, CX, CY - 38, Alpha(kBright, ca), n);
		}
	}
}

void DrawOutro(ImDrawList* dl)
{
	if (g_outro < 0) {
		return;
	}
	const float a = static_cast<float>(IntroStep(0, kOutro, g_outro));
	dl->AddRectFilled(ImVec2(0, 0), ImVec2(ScreenW(), ScreenH()), IM_COL32(0, 0, 0, static_cast<int>(255 * a)));
}
