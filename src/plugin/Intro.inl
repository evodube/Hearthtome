// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
//
// The intro and the outro (the settings' Look > "Intro and outro"), as the preview's:
//  - the intro: the tome opens in the ring's middle, its lines of script lift off its pages as light, the spell's name
//    rises over it, and the song's first bar counts you in (3, 2, 1) before the first rune arrives;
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

// the tome: a page to the right of the spine, its cover swinging open to the left, script on both
void DrawBook(ImDrawList* dl, double T, float A)
{
	const double open = IntroStep(.25, 1.05, T);
	const float  a = static_cast<float>(IntroStep(0, .25, T) * (1 - IntroStep(1.45, 1.9, T))) * A;
	if (a < .01f) {
		return;
	}
	constexpr float bw = 150, bh = 190;
	const float     cx = CX, cy = CY + 6;
	const float     lw = static_cast<float>(bw * open), lift = static_cast<float>(bh * .05 * std::sin(open * kPi));  // (its outer edge nearer)
	const ImVec2    right[4] = { P(cx, cy - bh / 2), P(cx + bw, cy - bh / 2), P(cx + bw, cy + bh / 2), P(cx, cy + bh / 2) };
	const ImVec2    left[4] = { P(cx - lw, cy - bh / 2 - lift), P(cx, cy - bh / 2), P(cx, cy + bh / 2), P(cx - lw, cy + bh / 2 + lift) };
	for (const auto* q : { right, left }) {
		if (q == left && lw < 2) {
			continue;
		}
		dl->AddQuadFilled(q[0], q[1], q[2], q[3], IM_COL32(6, 5, 5, static_cast<int>(.85f * 255 * a)));
		GlowLine(dl, q, 4, SC(.85f * a), 2, 12, SC(a), true);
	}
	dl->AddLine(P(cx, cy - bh / 2), P(cx, cy + bh / 2), IM_COL32(196, 148, 106, static_cast<int>(.7f * 255 * a)), S(2));
	// the script: eight lines a page, written in as it opens, then lifting off the page as light
	const double write = IntroStep(.6, 1.05, T), rise = std::max(0.0, T - 1.15);
	if (write <= 0) {
		return;
	}
	static const float kLen[16] = { .82f, .64f, .9f, .74f, .58f, .86f, .7f, .48f, .78f, .9f, .62f, .84f, .72f, .9f, .56f, .68f };
	Light(dl, true);
	for (int side = 0; side < 2; ++side) {
		for (int i = 0; i < 8; ++i) {
			const float  frac = side ? 1.0f : static_cast<float>(open);
			const float  x0 = side ? cx + 16 : cx - lw + 14 * frac, len = (bw - 30) * kLen[side * 8 + i] * frac;
			const double up = rise * (60 + i * 9), fade = 1 - IntroStep(0, .55, rise - i * .025);
			const float  y = static_cast<float>(cy - bh / 2 + 26 + i * 19 - up);
			const float  la = static_cast<float>(write * fade) * a;
			if (la < .01f || len < 2) {
				continue;
			}
			const ImVec2 pts[2] = { P(x0, y), P(x0 + len, y) };
			SoftLine(dl, pts, 2, SC(.6f * la), S(4 + static_cast<float>(rise) * 6), false);
			dl->AddLine(pts[0], pts[1], IM_COL32(255, 243, 226, static_cast<int>(.5f * 255 * la)), S(1.4f));
		}
	}
	// the page's light let go
	if (!Calm() && T > 1.05 && T < 1.75) {
		const double k = (T - 1.05) / .7;
		SoftDot(dl, P(cx, cy), S(static_cast<float>(140 + 120 * k)), SC(static_cast<float>(.32 * (1 - k)) * A));
	}
	Light(dl, false);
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
	BeginLight(dl);
	DrawBook(dl, T, A);
	EndLight();
	// the spell's name, rising over the tome
	const float na = static_cast<float>(IntroStep(.55, .95, T) * (1 - IntroStep(kIntro - .1, kIntro + .35, T))) * A;
	if (na > .01f) {
		const float y = static_cast<float>(CY - 178 - 10 * IntroStep(.55, 1.2, T));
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
