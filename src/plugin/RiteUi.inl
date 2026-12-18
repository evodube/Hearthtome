// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
//
// What the preview draws, drawn with ImGui on its 1920 x 1080 stage: the ring, the lanes and their gates, the runes
// falling in (a hold's ribbon behind it), the spell's sigil writing itself, sparks and the words for each rune; the HUD
// (the spell, the comprehension and the chain, the Magicka, the keys); and the pages (the tome's menu, the calibration,
// the pause, the result) in the Dear Diary look.
//
// Included inside Rite.cpp's anonymous namespace.

// ---------------------------------------------------------------- shapes
ImU32 SC(float a)  // the school's colour
{
	return Rgba(ht::SchoolOf(g_school).rgb, a);
}
// a lane's colour: the school's, or (the settings' "A colour for each lane") four told apart with colour blindness
// (Okabe and Ito's: sky blue, orange, bluish green, reddish purple)
ImU32 LC(int l, float a)
{
	static const int kLane[4][3] = { { 86, 180, 233 }, { 230, 159, 0 }, { 0, 158, 115 }, { 204, 121, 167 } };
	if (Config::Get().laneColors != 1 || l < 0 || l > 3) {
		return SC(a);
	}
	return Rgba(kLane[l], a);
}

// ---- the light: the glows are drawn on a channel of their own, added (as light is), and soft: each is a feathered
// strip or a feathered dot whose brightness falls away smoothly to nothing at its edge (the canvas's shadowBlur, which a
// few hard-edged strokes only stepped toward)
ImDrawListSplitter g_split;
bool               g_inLight = false;
ImDrawList*        g_splitDl = nullptr;
void BeginLight(ImDrawList* dl)
{
	g_splitDl = dl;
	g_split.Split(dl, 2);
	g_split.SetCurrentChannel(dl, 1);
	Overlay::AddLight(dl);
	g_split.SetCurrentChannel(dl, 0);
	g_inLight = true;
}
void EndLight()
{
	if (!g_inLight) {
		return;
	}
	g_split.SetCurrentChannel(g_splitDl, 1);
	Overlay::ResetBlend(g_splitDl);
	g_split.Merge(g_splitDl);
	g_inLight = false;
}
// what follows goes to the light (on) or back to the shapes (off)
void Light(ImDrawList* dl, bool on)
{
	if (g_inLight) {
		g_split.SetCurrentChannel(dl, on ? 1 : 0);
	}
}

// The glow's falloff: a bell (a gaussian, 0 at the rim), sampled finely so it has no visible steps
constexpr int kBell = 9;  // samples from the middle (0) to the rim (1)
float         BellAt(int i) { return i >= kBell - 1 ? 0.0f : std::exp(-std::pow(i / float(kBell - 1) * 2.1f, 2.0f)); }
float         BellX(int i) { return i / float(kBell - 1); }

// a glow's colour at a strength: on the light channel (where it's blended by "lighten", the brighter wins) its colour
// is premultiplied; elsewhere (the calibration's page) an ordinary see-through colour
ImU32 LightCol(ImU32 col, float k)
{
	const float a = ((col >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f * k;
	if (!g_inLight) {
		return Alpha(col, k);
	}
	const int r = static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * a), g = static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * a),
			  b = static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * a);
	return IM_COL32(r, g, b, 255);
}

// one run of a feathered strip: rows across of the bell, mitred at gentle bends, a round end (the same bell) at each
// end that isn't joined round
void SoftRun(ImDrawList* dl, const ImVec2* pts, int n, ImU32 col, float h, bool closed)
{
	if (n < 2) {
		return;
	}
	constexpr int K = kBell * 2 - 1;  // across: rim .. middle .. rim
	const ImVec2  uv = ImGui::GetFontTexUvWhitePixel();
	auto          off = [](int k) { return k < kBell ? -BellX(kBell - 1 - k) : BellX(k - (kBell - 1)); };
	auto          amt = [](int k) { return BellAt(std::abs(k - (kBell - 1))); };
	auto          dir = [&](int a, int b) {
        ImVec2      d(pts[b].x - pts[a].x, pts[b].y - pts[a].y);
        const float l = std::sqrt(d.x * d.x + d.y * d.y);
        return l > 1e-4f ? ImVec2(d.x / l, d.y / l) : ImVec2(0, 0);
	};
	const int segs = closed ? n : n - 1;
	dl->PrimReserve(segs * (K - 1) * 6, n * K);
	const auto base = static_cast<ImDrawIdx>(dl->_VtxCurrentIdx);
	for (int i = 0; i < n; ++i) {
		ImVec2 d0 = i > 0 ? dir(i - 1, i) : (closed ? dir(n - 1, 0) : dir(0, 1));
		ImVec2 d1 = i < n - 1 ? dir(i, i + 1) : (closed ? dir(n - 1, 0) : dir(n - 2, n - 1));
		if (d0.x == 0 && d0.y == 0) {
			d0 = d1;
		}
		if (d1.x == 0 && d1.y == 0) {
			d1 = d0;
		}
		ImVec2      t(d0.x + d1.x, d0.y + d1.y);
		const float tl = std::sqrt(t.x * t.x + t.y * t.y);
		t = tl > 1e-4f ? ImVec2(t.x / tl, t.y / tl) : d1;
		const ImVec2 nn(-t.y, t.x);
		const float  m = h / std::max(.7f, nn.x * -d1.y + nn.y * d1.x);
		for (int k = 0; k < K; ++k) {
			dl->PrimWriteVtx(ImVec2(pts[i].x + nn.x * m * off(k), pts[i].y + nn.y * m * off(k)), uv, LightCol(col, amt(k)));
		}
	}
	for (int i = 0; i < segs; ++i) {
		const int a = i, b = (i + 1) % n;
		for (int k = 0; k < K - 1; ++k) {
			const auto p0 = static_cast<ImDrawIdx>(base + a * K + k), p1 = static_cast<ImDrawIdx>(base + a * K + k + 1), q0 = static_cast<ImDrawIdx>(base + b * K + k),
					   q1 = static_cast<ImDrawIdx>(base + b * K + k + 1);
			dl->PrimWriteIdx(p0), dl->PrimWriteIdx(p1), dl->PrimWriteIdx(q1);
			dl->PrimWriteIdx(p0), dl->PrimWriteIdx(q1), dl->PrimWriteIdx(q0);
		}
	}
	if (closed) {
		return;
	}
	// the round ends: half a disc of the same bell
	auto cap = [&](ImVec2 c, ImVec2 out) {
		constexpr int A = 14;
		dl->PrimReserve(A * 3 + A * (kBell - 2) * 6, 1 + (A + 1) * (kBell - 1));
		const auto b0 = static_cast<ImDrawIdx>(dl->_VtxCurrentIdx);
		dl->PrimWriteVtx(c, uv, LightCol(col, 1.0f));
		const float a0 = std::atan2(out.y, out.x) - 1.5707963f;
		for (int r = 1; r < kBell; ++r) {
			for (int j = 0; j <= A; ++j) {
				const float a = a0 + 3.1415926f * j / A;
				dl->PrimWriteVtx(ImVec2(c.x + std::cos(a) * h * BellX(r), c.y + std::sin(a) * h * BellX(r)), uv, LightCol(col, BellAt(r)));
			}
		}
		auto at = [&](int r, int j) { return static_cast<ImDrawIdx>(b0 + 1 + (r - 1) * (A + 1) + j); };
		for (int j = 0; j < A; ++j) {
			dl->PrimWriteIdx(b0), dl->PrimWriteIdx(at(1, j)), dl->PrimWriteIdx(at(1, j + 1));
		}
		for (int r = 1; r + 1 < kBell; ++r) {
			for (int j = 0; j < A; ++j) {
				dl->PrimWriteIdx(at(r, j)), dl->PrimWriteIdx(at(r, j + 1)), dl->PrimWriteIdx(at(r + 1, j + 1));
				dl->PrimWriteIdx(at(r, j)), dl->PrimWriteIdx(at(r + 1, j + 1)), dl->PrimWriteIdx(at(r + 1, j));
			}
		}
	};
	const ImVec2 ds = dir(0, 1), de = dir(n - 2, n - 1);
	cap(pts[0], ImVec2(-ds.x, -ds.y));
	cap(pts[n - 1], de);
}

// a feathered strip along a line (screen points): its middle this colour, falling away in a bell to nothing at a_half
// (screen px) either side; bent sharply (a triangle's corner, a star's point) it's taken apart there and each piece
// given round ends, so a corner glows round instead of in a point
void SoftLine(ImDrawList* dl, const ImVec2* pts, int n, ImU32 col, float a_half, bool closed)
{
	if (n < 2 || a_half <= 0.1f || ((col >> IM_COL32_A_SHIFT) & 0xFF) == 0) {
		return;
	}
	auto sharp = [&](int i) {  // the bend at point i (closed: any point; open: inner points)
		const ImVec2 a = pts[(i - 1 + n) % n], b = pts[i], c = pts[(i + 1) % n];
		ImVec2       u(b.x - a.x, b.y - a.y), v(c.x - b.x, c.y - b.y);
		const float  lu = std::sqrt(u.x * u.x + u.y * u.y), lv = std::sqrt(v.x * v.x + v.y * v.y);
		if (lu < 1e-4f || lv < 1e-4f) {
			return false;
		}
		return (u.x * v.x + u.y * v.y) / (lu * lv) < 0.77f;  // (turning more than 40 degrees)
	};
	// (a closed line that comes back to its start: the repeated end point dropped)
	if (closed && n > 2 && std::abs(pts[0].x - pts[n - 1].x) < .01f && std::abs(pts[0].y - pts[n - 1].y) < .01f) {
		--n;
	}
	std::vector<int> cuts;
	for (int i = closed ? 0 : 1; i < (closed ? n : n - 1); ++i) {
		if (sharp(i)) {
			cuts.push_back(i);
		}
	}
	if (cuts.empty()) {
		SoftRun(dl, pts, n, col, a_half, closed);
		return;
	}
	std::vector<ImVec2> run;
	if (closed) {
		for (std::size_t c = 0; c < cuts.size(); ++c) {
			run.clear();
			const int from = cuts[c], to = cuts[(c + 1) % cuts.size()];
			for (int i = from;; i = (i + 1) % n) {
				run.push_back(pts[i]);
				if (i == to && run.size() > 1) {
					break;
				}
			}
			SoftRun(dl, run.data(), static_cast<int>(run.size()), col, a_half, false);
		}
	} else {
		int from = 0;
		for (const int c : cuts) {
			SoftRun(dl, pts + from, c - from + 1, col, a_half, false);
			from = c;
		}
		SoftRun(dl, pts + from, n - from, col, a_half, false);
	}
}

// a feathered dot (screen): bright in the middle, falling away in the same bell to nothing at its rim
void SoftDot(ImDrawList* dl, ImVec2 c, float r, ImU32 col)
{
	if (r <= 0.3f || ((col >> IM_COL32_A_SHIFT) & 0xFF) == 0) {
		return;
	}
	constexpr int N = 32;
	const ImVec2  uv = ImGui::GetFontTexUvWhitePixel();
	dl->PrimReserve(N * 3 + N * (kBell - 2) * 6, 1 + N * (kBell - 1));
	const auto base = static_cast<ImDrawIdx>(dl->_VtxCurrentIdx);
	dl->PrimWriteVtx(c, uv, LightCol(col, 1.0f));
	for (int k = 1; k < kBell; ++k) {
		for (int i = 0; i < N; ++i) {
			const float a = i / static_cast<float>(N) * 6.2831853f;
			dl->PrimWriteVtx(ImVec2(c.x + std::cos(a) * r * BellX(k), c.y + std::sin(a) * r * BellX(k)), uv, LightCol(col, BellAt(k)));
		}
	}
	auto at = [&](int k, int i) { return static_cast<ImDrawIdx>(base + 1 + (k - 1) * N + (i % N)); };
	for (int i = 0; i < N; ++i) {
		dl->PrimWriteIdx(base), dl->PrimWriteIdx(at(1, i)), dl->PrimWriteIdx(at(1, i + 1));
	}
	for (int k = 1; k + 1 < kBell; ++k) {
		for (int i = 0; i < N; ++i) {
			dl->PrimWriteIdx(at(k, i)), dl->PrimWriteIdx(at(k, i + 1)), dl->PrimWriteIdx(at(k + 1, i + 1));
			dl->PrimWriteIdx(at(k, i)), dl->PrimWriteIdx(at(k + 1, i + 1)), dl->PrimWriteIdx(at(k + 1, i));
		}
	}
}

// a stroke with its soft glow (the canvas's shadowBlur: a_glow its blur, in stage px)
void GlowLine(ImDrawList* dl, const ImVec2* pts, int n, ImU32 col, float w, float glow, ImU32 glowCol, bool closed = false)
{
	if (glow > 0) {
		Light(dl, true);
		SoftLine(dl, pts, n, Alpha(glowCol, .42f), S(w * .5f + glow * 1.15f), closed);
		SoftLine(dl, pts, n, Alpha(glowCol, .7f), S(w * .5f + glow * .3f + 2), closed);
		Light(dl, false);
	}
	dl->AddPolyline(pts, n, col, closed ? ImDrawFlags_Closed : 0, S(w));
}

void Circle(ImDrawList* dl, float x, float y, float r, ImU32 col, float w, float glow = 0, ImU32 glowCol = 0)
{
	constexpr int n = 96;
	ImVec2        p[n];
	for (int i = 0; i < n; ++i) {
		const float a = i / static_cast<float>(n) * 6.2831853f;
		p[i] = P(x + std::cos(a) * r, y + std::sin(a) * r);
	}
	GlowLine(dl, p, n, col, w, glow, glowCol, true);
}

void Arc(ImDrawList* dl, float x, float y, float r, float a0, float a1, ImU32 col, float w, float glow, ImU32 glowCol)
{
	const int n = std::max(2, static_cast<int>(std::abs(a1 - a0) / 6.2831853f * 128) + 2);
	std::vector<ImVec2> p(n);
	for (int i = 0; i < n; ++i) {
		const float a = a0 + (a1 - a0) * i / (n - 1);
		p[i] = P(x + std::cos(a) * r, y + std::sin(a) * r);
	}
	GlowLine(dl, p.data(), n, col, w, glow, glowCol);
}

// a soft radial glow (the canvas's radial gradients), added as light
void Glow(ImDrawList* dl, float x, float y, float r, ImU32 col, float a)
{
	Light(dl, true);
	SoftDot(dl, P(x, y), S(r), Alpha(col, a));
	Light(dl, false);
}

// a rune (the preview's sprites): a dark diamond, its outline in the school's colour glowing, its lane's glyph; or the
// gate it's spoken at (the outline in bronze, the glyph faint)
void Rune(ImDrawList* dl, int lane, float cx, float cy, float scale, float alpha, bool gate)
{
	const float  k = scale * alpha > 0 ? scale : 0;
	auto         q = [&](float x, float y) { return P(cx + x * k, cy + y * k); };
	const ImVec2 d[4] = { q(0, -36), q(36, 0), q(0, 36), q(-36, 0) };
	if (!gate) {
		dl->AddQuadFilled(d[0], d[1], d[2], d[3], IM_COL32(6, 5, 5, static_cast<int>(.82f * 255 * alpha)));
		GlowLine(dl, d, 4, LC(lane, .9f * alpha), 2 * scale, 18 * scale, LC(lane, alpha), true);
	} else {
		dl->AddPolyline(d, 4, IM_COL32(196, 148, 106, static_cast<int>(.55f * 255 * alpha)), ImDrawFlags_Closed, S(1.5f * scale));
	}
	for (const auto& pl : ht::Glyph(lane)) {
		std::vector<ImVec2> pts;
		for (const auto& v : pl) {
			pts.push_back(q(static_cast<float>(v[0] * 17), static_cast<float>(v[1] * 17)));
		}
		if (gate) {
			dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), LC(lane, .28f * alpha), 0, S(3 * scale));
		} else {
			GlowLine(dl, pts.data(), static_cast<int>(pts.size()), LC(lane, alpha), 5 * scale, 10 * scale, LC(lane, alpha));
			dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), IM_COL32(0xff, 0xf3, 0xe2, static_cast<int>(255 * alpha)), 0, S(1.8f * scale));
		}
	}
}

// the sigil: all of it faint, then as much as is learned, glowing
void DrawSigil(ImDrawList* dl, double frac, float glow, float a, float ox = 0, float oy = 0, float sc = 1)
{
	double      len = 0;
	const auto& sig = ht::Sigil(g_school, &len);
	for (const auto& p : sig) {
		std::vector<ImVec2> pts;
		for (const auto& v : p) {
			pts.push_back(P(CX + ox + static_cast<float>(v[0]) * sc, CY + oy + static_cast<float>(v[1]) * sc));
		}
		dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), SC(.1f * a), 0, S(2));
	}
	double left = frac * len;
	for (const auto& p : sig) {
		if (left <= 0) {
			break;
		}
		std::vector<ImVec2> pts{ P(CX + ox + static_cast<float>(p[0][0]) * sc, CY + oy + static_cast<float>(p[0][1]) * sc) };
		for (std::size_t i = 1; i < p.size(); ++i) {
			const double d = std::hypot(p[i][0] - p[i - 1][0], p[i][1] - p[i - 1][1]);
			if (left >= d) {
				pts.push_back(P(CX + ox + static_cast<float>(p[i][0]) * sc, CY + oy + static_cast<float>(p[i][1]) * sc));
				left -= d;
			} else {
				const double t = left / d;
				pts.push_back(P(CX + ox + static_cast<float>(p[i - 1][0] + (p[i][0] - p[i - 1][0]) * t) * sc, CY + oy + static_cast<float>(p[i - 1][1] + (p[i][1] - p[i - 1][1]) * t) * sc));
				left = 0;
				break;
			}
		}
		GlowLine(dl, pts.data(), static_cast<int>(pts.size()), SC(.95f * a), 3, 10 + glow * 16, SC(a));
		if (left <= 0 && frac < 1 && frac > 0) {  // where the pen is: a soft bright head
			Light(dl, true);
			SoftDot(dl, pts.back(), S(22 + glow * 10), SC(.55f * a));
			SoftDot(dl, pts.back(), S(7), IM_COL32(255, 243, 226, static_cast<int>(200 * a)));
			Light(dl, false);
		}
	}
}

// ---------------------------------------------------------------- the stage (the preview's draw())
void DrawStage(ImDrawList* dl)
{
	const bool   rite = g_phase == Phase::Rite || (g_phase == Phase::Result && !g_resultShown);
	const double b = g_rite.beat();
	const double now = g_phase == Phase::Rite ? g_H : 0.0;
	(void)b;
	const double pulse = g_pulse;  // (the beat's, stepped with the rest: 0 with Reduce flashing)
	float        ox = 0, oy = 0;
	if (g_shake > 0 && !g_paused) {
		ox = static_cast<float>((Rnd() - .5) * 14 * g_shake / .18), oy = static_cast<float>((Rnd() - .5) * 14 * g_shake / .18);
	}
	Ui::SetShake(ox, oy);
	BeginLight(dl);
	// motes drifting up through the light
	for (const auto& m : g_motes) {
		const float a = static_cast<float>(.08 + .06 * std::sin(g_vt + m.p));
		dl->AddRectFilled(P(static_cast<float>(m.x), static_cast<float>(m.y)), P(static_cast<float>(m.x) + 2, static_cast<float>(m.y) + 2), IM_COL32(255, 220, 180, static_cast<int>(a * 255 * g_open)));
	}
	const float A = static_cast<float>(g_open);
	// the ring
	const float rot = static_cast<float>(g_vt * .05);
	Circle(dl, CX, CY, RS, SC(.13f * A), 1);
	for (int k = 0; k < 48; ++k) {
		const float a = rot + k / 48.0f * 6.2831853f, r1 = RS - 8, r2 = RS + (k % 4 ? 6 : 14);
		dl->AddLine(P(CX + std::cos(a) * r1, CY + std::sin(a) * r1), P(CX + std::cos(a) * r2, CY + std::sin(a) * r2), SC((k % 4 ? .12f : .28f) * A), S(1));
	}
	if (g_phase == Phase::Rite) {
		const float p = static_cast<float>(Clamp(now / g_rite.length(), 0, 1));
		Circle(dl, CX, CY, RS + 24, IM_COL32(160, 118, 84, static_cast<int>(.25f * 255)), 1);
		if (p > 0) {
			Arc(dl, CX, CY, RS + 24, -1.5707963f, -1.5707963f + p * 6.2831853f, kRedHi, 3, 8, kRedHi);
		}
	}
	for (int l = 0; l < 4; ++l) {  // the lanes: fading out toward the edge
		const auto& L = ht::LaneOf(l);
		const int   n = 10;
		for (int i = 0; i < n; ++i) {
			const float r0 = RH + 36 + (RS - RH - 36) * i / n, r1 = RH + 36 + (RS - RH - 36) * (i + 1) / n, rm = (r0 + r1) / 2;
			const float a = .28f * (1 - (rm - RH) / (RS - RH));
			dl->AddLine(P(CX + static_cast<float>(L.dx) * r0, CY + static_cast<float>(L.dy) * r0), P(CX + static_cast<float>(L.dx) * r1, CY + static_cast<float>(L.dy) * r1), SC(a * A), S(2));
		}
	}
	const float rr = static_cast<float>(RH + pulse * 7);
	Circle(dl, CX, CY, rr, SC(static_cast<float>(.35 + pulse * .4) * A), 2, static_cast<float>(6 + pulse * 14), SC(A));
	Circle(dl, CX, CY, RH - 12, IM_COL32(196, 148, 106, static_cast<int>(.35f * 255 * A)), 1);
	// the sigil
	const bool showSig = g_phase == Phase::Rite || g_phase == Phase::Result;
	if (g_phase == Phase::Result && g_rite.result().ok) {
		// the spell into your hands: the finished sigil holds a moment, then shrinks to a point of light and drops away
		const auto f = SigilFlight();
		if (f.a > .01f) {
			DrawSigil(dl, 1.0, static_cast<float>(1 + (Calm() ? 0 : f.flare)), A * f.a, 0, f.dy, f.sc);
			if (f.e > 0) {
				Light(dl, true);
				SoftDot(dl, P(CX, CY + f.dy), S(26 + 40 * (1 - f.sc)), SC(.55f * A * f.a));
				SoftDot(dl, P(CX, CY + f.dy), S(8), IM_COL32(255, 243, 226, static_cast<int>(220 * A * f.a)));
				Light(dl, false);
			}
		}
	} else {
		DrawSigil(dl, showSig ? g_sf : 0.0, static_cast<float>((showSig ? g_rite.res() : 0) + pulse * .3), A);
	}
	if (g_phase == Phase::Menu || g_phase == Phase::Cal) {
		DrawSigil(dl, 1.0, 0, static_cast<float>(.25 + .1 * std::sin(g_vt * 1.5)) * A);
	}
	// the gates, and their keys
	for (int l = 0; l < 4; ++l) {
		const auto [x, y] = GateXY(l);
		Rune(dl, l, static_cast<float>(x), static_cast<float>(y), 1, A, true);
		const bool held = g_phase == Phase::Rite && g_rite.held(l);
		if (g_gflash[l] > 0 || held) {
			const float a = held ? static_cast<float>(Calm() ? .7 : .7 + std::sin(g_vt * 30) * .2) : g_gflash[l] * (Calm() ? .5f : 1.0f);
			Glow(dl, static_cast<float>(x), static_cast<float>(y), 70, LC(l, 1), .6f * a);
		}
		const auto& L = ht::LaneOf(l);
		std::string key(1, L.key);
		if (Overlay::UsingPad()) {
			static const char* xbox[4] = { "Y", "X", "A", "B" };
			static const char* ps[4] = { "\xE2\x96\xB3", "\xE2\x96\xA1", "\xC3\x97", "\xE2\x97\x8B" };
			key = Config::Get().padStyle == 1 ? ps[l] : xbox[l];
		}
		TextC(dl, F.m20, static_cast<float>(x + L.dx * 58), static_cast<float>(y + L.dy * 58) - 12, IM_COL32(231, 200, 166, static_cast<int>(.55f * 255 * A)), key);
	}
	// the runes
	if (g_phase == Phase::Rite) {
		const double span = RS - RH, appr = g_rite.appr();
		for (const auto& n : g_rite.notes()) {
			if (n.t - now > appr) {
				break;
			}
			if (n.st == 1 || n.st == 3) {
				continue;
			}
			const auto& L = ht::LaneOf(n.lane);
			auto        rp = [&](double t) { return RH + Clamp((t - now) / appr, 0, 1.05) * span; };
			const double rHead = n.st == 2 ? RH : rp(n.t);
			if (n.hold()) {
				const double rT = rp(n.end);
				if (rT > rHead) {
					const ImVec2 a = P(static_cast<float>(CX + L.dx * rHead), static_cast<float>(CY + L.dy * rHead)), z = P(static_cast<float>(CX + L.dx * rT), static_cast<float>(CY + L.dy * rT));
					dl->AddLine(a, z, LC(n.lane, n.st == 2 ? .65f : .45f), S(26));
					dl->AddCircleFilled(a, S(13), LC(n.lane, n.st == 2 ? .65f : .45f), 20);
					dl->AddCircleFilled(z, S(13), LC(n.lane, n.st == 2 ? .65f : .45f), 20);
					dl->AddLine(a, z, IM_COL32(255, 243, 226, static_cast<int>(.6f * 255)), S(3));
					dl->AddCircleFilled(z, S(7), LC(n.lane, .9f), 16);
				}
			}
			if (n.st == 2) {
				continue;
			}
			const float fade = static_cast<float>(Clamp((appr - (n.t - now)) / (appr * .25), 0, 1));
			const float sc = static_cast<float>(1 + std::max(0.0, .25 - std::abs(n.t - now)) * .6);
			const float x = static_cast<float>(CX + L.dx * rHead), y = static_cast<float>(CY + L.dy * rHead);
			Rune(dl, n.lane, x, y, sc, fade, false);
			if (n.hold()) {
				Circle(dl, x, y, 46 * sc, LC(n.lane, .95f * fade), 3);
			}
		}
	}
	// sparks
	Light(dl, true);
	const float sk = Calm() ? .6f : 1.0f;
	for (const auto& p : g_parts) {
		const float a = static_cast<float>(1 - p.t / p.life) * sk, r = static_cast<float>(p.s * a + .5);
		SoftDot(dl, P(static_cast<float>(p.x), static_cast<float>(p.y)), S(r * 3.2f), LC(p.l, a * .55f));
		SoftDot(dl, P(static_cast<float>(p.x), static_cast<float>(p.y)), S(r * 1.3f), LC(p.l, a));
	}
	Light(dl, false);
	// rings of light: from a gate on a perfect rune, and from the ring out to its edge on each tenth of the chain
	for (const auto& rg : g_rings) {
		if (rg.l == -2) {
			const double k = rg.t / .6, e = 1 - (1 - k) * (1 - k);
			Circle(dl, CX, CY, static_cast<float>(RH + (RS - RH) * e), SC(static_cast<float>(.5 * (1 - k))), 2, static_cast<float>(14 * (1 - k)), SC(1));
		} else {
			const double k = rg.t / .45, e = 1 - (1 - k) * (1 - k);
			Circle(dl, static_cast<float>(rg.x), static_cast<float>(rg.y), static_cast<float>(40 + 46 * e), LC(rg.l, static_cast<float>(.75 * (1 - k))), 2, static_cast<float>(10 * (1 - k)), LC(rg.l, 1));
		}
	}
	// the chain's tenth: its number, risen and gone in a second
	if (g_phase == Phase::Rite && g_vt - g_chainAt < 1.1) {
		const double k = (g_vt - g_chainAt) / 1.1;
		const float  a = static_cast<float>(std::min(1.0, k / .08) * (1 - std::pow(k, 3)));
		const auto   t = Upper(TrF("Chain {}", g_chainN));
		TextC(dl, F.r40, CX + 1, static_cast<float>(CY - 62 - k * 18) + 2, IM_COL32(0, 0, 0, static_cast<int>(200 * a)), t, .12f);
		TextC(dl, F.r40, CX, static_cast<float>(CY - 62 - k * 18), Alpha(kBright, a), t, .12f);
	}
	// the words for each rune
	for (const auto& f : g_floats) {
		const auto&  L = ht::LaneOf(f.l);
		const auto [x, y] = GateXY(f.l);
		const bool   vert = std::abs(L.dy) > .5;
		const float  tx = static_cast<float>(x + (vert ? 104 : 0)), ty = static_cast<float>(y + (vert ? 0 : 64) - f.t * 30) - 15;
		const auto   t = Upper(f.txt);
		const float  a = static_cast<float>(1 - f.t / .7);
		TextC(dl, F.m26, tx + 1, ty + 2, IM_COL32(0, 0, 0, static_cast<int>(255 * a)), t);
		TextC(dl, F.m26, tx, ty, Alpha(f.col, a), t);
	}
	Ui::SetShake(0, 0);
	EndLight();
	// the floor of the screen darkened
	dl->AddRectFilledMultiColor(P(-2000, H - 190), P(W + 2000, H + 400), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 184), IM_COL32(0, 0, 0, 184));
	// runes missed in a row: the edges darken (gently, not a flash)
	if (g_missDim > .01) {
		const ImU32 r = IM_COL32(0, 0, 0, static_cast<int>(.5 * 255 * g_missDim)), t = IM_COL32(0, 0, 0, 0);
		const float sw = ScreenW(), sh = ScreenH();
		dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sw, sh * .3f), r, r, t, t);
		dl->AddRectFilledMultiColor(ImVec2(0, sh * .7f), ImVec2(sw, sh), t, t, r, r);
		dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sw * .25f, sh), r, t, t, r);
		dl->AddRectFilledMultiColor(ImVec2(sw * .75f, 0), ImVec2(sw, sh), t, r, r, t);
	}
	// Magicka nearly gone: the edges glow red
	if (g_phase == Phase::Rite && g_rite.magicka() < .15) {
		const float a = static_cast<float>(Calm() ? .2 : .18 + std::sin(g_vt * 6) * .07);
		const ImU32 r = IM_COL32(140, 18, 10, static_cast<int>(a * 255)), t = IM_COL32(120, 10, 5, 0);
		const float sw = ScreenW(), sh = ScreenH();
		dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sw, sh * .3f), r, r, t, t);
		dl->AddRectFilledMultiColor(ImVec2(0, sh * .7f), ImVec2(sw, sh), t, t, r, r);
		dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sw * .25f, sh), r, t, t, r);
		dl->AddRectFilledMultiColor(ImVec2(sw * .75f, 0), ImVec2(sw, sh), t, r, r, t);
	}
}

#include "Intro.inl"

// ---------------------------------------------------------------- the HUD
void DrawHud(ImDrawList* dl)
{
	const float a = static_cast<float>(g_hudA);
	if (a < .01f) {
		return;
	}
	// the spell
	Text(dl, F.r17, 96, 70, Alpha(kMuted, a), Upper(TrF("{} · {}", Tr(g_rite.school().key), Tr(g_rite.tier().name))), .18f);
	Text(dl, F.r52, 96, 70 + 22, Alpha(kTextHi, a), Upper(g_spell), .05f, .8f);
	Knot(dl, 96, 70 + 22 + 56 + 6, 520, a);
	// the comprehension and the chain
	const float rx = W - 96, cw = 340;
	TextR(dl, F.r15, rx, 70, Alpha(kMuted, a), Upper(Tr("Comprehension")), .16f);
	const int pct = static_cast<int>(std::lround(g_rite.frac() * 100));
	{
		const std::string num = std::to_string(pct), pc = "%";
		const float       wn = Measure(F.l64, num), wp = Measure(F.l64, pc);
		Text(dl, F.l64, rx - wn - wp, 70 + 18, Alpha(kTextHi, a), num, 0, .8f);
		Text(dl, F.l64, rx - wp, 70 + 18, Alpha(kTextHi, a), pc, 0, .8f);
	}
	const float by = 70 + 18 + 64 + 12;
	dl->AddRectFilled(P(rx - cw, by), P(rx, by + 8), Alpha(IM_COL32(5, 5, 5, 255), a));
	dl->AddRect(P(rx - cw - 1, by - 1), P(rx + 1, by + 9), Alpha(kFrame, a), 0, 0, S(1));
	const float fw = static_cast<float>(cw * Clamp(g_rite.frac(), 0, 1));
	if (fw > 0) {
		const ImU32 c0 = g_rite.passed() ? IM_COL32(0x2f, 0x7a, 0x2f, 255) : kBronzeLo, c1 = g_rite.passed() ? kGood : kBronzeHi;
		dl->AddRectFilledMultiColor(P(rx - cw, by), P(rx - cw + fw, by + 8), Alpha(c0, a), Alpha(c1, a), Alpha(c1, a), Alpha(c0, a));
	}
	{
		const float mx = static_cast<float>(rx - cw + cw * g_rite.pass()), my = by + 4;
		const ImVec2 d[4] = { P(mx, my - 6.4f), P(mx + 6.4f, my), P(mx, my + 6.4f), P(mx - 6.4f, my) };
		dl->AddQuadFilled(d[0], d[1], d[2], d[3], Alpha(kRedHi, a));
		dl->AddQuad(d[0], d[1], d[2], d[3], Alpha(IM_COL32(0, 0, 0, 255), a), S(1));
	}
	{
		const std::string n = std::to_string(g_rite.chain()), lab = Upper(Tr("Chain")) + " ";
		const float       wn = Measure(F.r15, n, .16f);
		TextR(dl, F.r15, rx, by + 8 + 10, Alpha(kTextHi, a), n, .16f);
		TextR(dl, F.r15, rx - wn - 4, by + 8 + 10, Alpha(kMuted, a), lab, .16f);
	}
	// Magicka
	{
		const float x = 760, w = 400, ty = 1010 - 16, ly = ty - 8 - 18;
		TextC(dl, F.r15, x + w / 2, ly, Alpha(kMuted, a), Upper(Tr("Magicka")), .16f, .9f);
		const bool  low = g_rite.magicka() < .2;
		const float lowT = low ? static_cast<float>(.5 + .5 * std::sin(g_vt * 6.283 / 1.0)) : 0;
		dl->AddRectFilled(P(x, ty), P(x + w, ty + 16), Alpha(IM_COL32(5, 5, 5, 255), a), S(2));
		const ImU32 edge = low ? IM_COL32(static_cast<int>(0x6e + (0xe8 - 0x6e) * lowT), static_cast<int>(0x50 + (0x90 - 0x50) * lowT), static_cast<int>(0x38 + (0x7c - 0x38) * lowT), 255) : kBronzeLo;
		if (low) {
			for (int k = 3; k >= 1; --k) {
				dl->AddRect(P(x - k * 3.0f, ty - k * 3.0f), P(x + w + k * 3.0f, ty + 16 + k * 3.0f), IM_COL32(200, 73, 58, static_cast<int>(.5f * 255 * lowT * a / (k + 1))), S(3), 0, S(3));
			}
		}
		dl->AddRect(P(x, ty), P(x + w, ty + 16), Alpha(edge, a), S(2), 0, S(1));
		const float mw = static_cast<float>((w - 8) * Clamp(g_rite.magicka(), 0, 1));
		if (mw > 0) {
			dl->AddRectFilledMultiColor(P(x + 4, ty + 4), P(x + 4 + mw, ty + 12), Alpha(IM_COL32(0x7a, 0xa6, 0xff, 255), a), Alpha(IM_COL32(0x7a, 0xa6, 0xff, 255), a),
				Alpha(IM_COL32(0x2a, 0x55, 0xc8, 255), a), Alpha(IM_COL32(0x2a, 0x55, 0xc8, 255), a));
		}
	}
	// the keys
	{
		const float rx2 = W - 96, cy = 1010 - 24;
		TextR(dl, F.r15, rx2, cy - 6 - 18, Alpha(kMuted, a), Upper(Tr("Speak the runes as they reach the ring")), .16f);
		const bool pad = Overlay::UsingPad();
		// right to left: the pause, then the lanes
		const std::string pauseKey = pad ? (Config::Get().padStyle == 1 ? "Options" : "Start") : "Esc";
		float             kw = 0;
		const std::string pz = Tr("Pause");
		const float       pw = Measure(F.l17, pz);
		Text(dl, F.l17, rx2 - pw, cy + 2, Alpha(kMuted, a), pz);
		const float kx = rx2 - pw - 6 - std::max(24.0f, Measure(F.r15, Upper(pauseKey), .04f) + 14);
		Key(dl, kx, cy, pauseKey, a, &kw);
		ImGui::PushID("pz");
		if (Clicked("##pz", kx, cy, kw + 6 + pw, 24)) {
			Post(Act::Pause);
		}
		ImGui::PopID();
		const std::string orr = pad ? Tr("or the D-pad") : Tr("or arrows");
		const float       ow = Measure(F.l17, orr);
		float             x = kx - 22 - ow;
		Text(dl, F.l17, x, cy + 2, Alpha(kMuted, a), orr);
		x -= 4;
		static const char* xbox[4] = { "Y", "X", "A", "B" };
		static const char* ps[4] = { "\xE2\x96\xB3", "\xE2\x96\xA1", "\xC3\x97", "\xE2\x97\x8B" };
		for (int l = 3; l >= 0; --l) {
			const std::string k = pad ? (Config::Get().padStyle == 1 ? ps[l] : xbox[l]) : std::string(1, ht::LaneOf(l).key);
			const float       w = std::max(24.0f, Measure(F.r15, Upper(k), .04f) + 14);
			x -= w;
			Key(dl, x, cy, k, a);
			x -= 2;
		}
	}
	// the notice across the top
	if (g_noticeA > .01) {
		const ImU32 c = g_noticeGood ? kGood : kHot;
		const float na = static_cast<float>(g_noticeA * a);
		const auto  t = Upper(g_notice);
		for (int k = 1; k <= 3; ++k) {
			TextC(dl, F.r24, W / 2, 150 + k * .5f, Alpha(c, na * .12f), t, .2f);
		}
		TextC(dl, F.r24, W / 2, 150, Alpha(c, na), t, .2f, .9f);
	}
}

// ---------------------------------------------------------------- the pages
// (laid out twice: measured, then drawn in the middle of the stage)
struct Lay
{
	ImDrawList* dl;
	bool        draw;
	float       x, w, y, a;
};
void Sub(Lay& L, const std::string& s, ImU32 col = kMuted)
{
	if (L.draw) {
		TextC(L.dl, F.r17, L.x + L.w / 2, L.y, Alpha(col, L.a), Upper(s), .16f);
	}
	L.y += 20;
}
void Title(Lay& L, const std::string& s, ImFont* f, ImU32 col = kTextHi)
{
	if (L.draw) {
		TextC(L.dl, f, L.x + L.w / 2, L.y, Alpha(col, L.a), Upper(s), .05f, .8f);
	}
	L.y += f->FontSize / K();
}
void ParaL(Lay& L, const std::string& s, ImFont* f, ImU32 col, bool center = false)
{
	L.y += Para(L.dl, f, L.x, L.y, L.w, Alpha(col, L.a), s, 1.45f, center, L.draw);
}
void HeadL(Lay& L, const std::string& s)
{
	L.y += 22;
	if (L.draw) {
		Head(L.dl, L.x, L.y, L.w, s, L.a);
	}
	L.y += 20 + 10;
}
void Stats(Lay& L, const std::vector<std::pair<std::string, std::string>>& cells, bool topBorder = true, ImU32 firstCol = 0, int colored = -1)
{
	const float cw = L.w / cells.size(), h = 14 + 36 + 17 + 14;
	if (L.draw) {
		const ImU32 line = IM_COL32(160, 118, 84, static_cast<int>(.28f * 255 * L.a));
		if (topBorder) {
			L.dl->AddRectFilled(P(L.x, L.y), P(L.x + L.w, L.y + 1), line);
		}
		L.dl->AddRectFilled(P(L.x, L.y + h), P(L.x + L.w, L.y + h + 1), line);
		for (std::size_t i = 0; i < cells.size(); ++i) {
			const float cx = L.x + cw * (i + .5f);
			if (i) {
				L.dl->AddRectFilled(P(L.x + cw * i, L.y), P(L.x + cw * i + 1, L.y + h), IM_COL32(160, 118, 84, static_cast<int>(.2f * 255 * L.a)));
			}
			const ImU32 c = static_cast<int>(i) == colored && firstCol ? firstCol : kTextHi;
			TextC(L.dl, F.r30, cx, L.y + 14, Alpha(c, L.a), Upper(cells[i].first), .04f);
			TextC(L.dl, F.r14, cx, L.y + 14 + 38, Alpha(kMuted, L.a), Upper(cells[i].second), .14f);
		}
	}
	L.y += h + 1;
}

float PageAt(float a_top, float a_h) { return a_top - a_h / 2; }

void DrawMenu(ImDrawList* dl, float a)
{
	const auto& sc = ht::SchoolOf(g_school);
	const auto& T = ht::TierOf(g_tier);
	const auto& D = ht::DiffOf(g_diff);
	const auto& song = ht::SongOf(g_school, g_tier, g_variant);
	const int   gap = T.req - g_skill;
	const float pw = 780, px = W / 2 - pw / 2, padX = 56;
	static const char* kDesc[4] = {
		N_("Slower runes and more forgiving timing. Your Magicka drains slowly. Learning the spell earns less experience (×0.75)."),
		N_("Normal rune speed and timing. Your Magicka drains at the normal rate. Learning the spell earns normal experience."),
		N_("Faster runes and stricter timing. Your Magicka drains quickly. Learning the spell earns more experience (×1.5)."),
		N_("Every note of the song, with chords, the fastest runes and the strictest timing. Your Magicka drains very quickly. Learning the spell earns double experience (×2).")
	};
	const bool ready = Audio::Ready(hm::BandOf(g_school));
	float      h = 0;
	for (int pass = 0; pass < 2; ++pass) {
		Lay L{ dl, pass == 1, px + padX, pw - padX * 2, pass ? PageAt(470, h) + 44 : 0, a };
		if (pass == 1) {
			Page(dl, px, PageAt(470, h), pw, h, a);
		}
		Sub(L, Tr("Spell tome"));
		L.y += 12;
		Title(L, g_spell, F.r46);
		L.y += 10;
		Sub(L, TrF("{} · {}", Tr(sc.key), Tr(T.name)));
		L.y += 26;
		const ImU32 wc = gap > 20 ? kHot : gap <= -25 ? kGood : 0;
		Stats(L, { { std::to_string(g_skill), TrF("Your {}", Tr(sc.key)) }, { std::to_string(T.req), Tr("Tome needs") }, { Tr(ht::DiffWord(gap)), Tr("The rite") } }, true, wc, 2);
		// the difficulty
		L.y += 22;
		{
			std::vector<std::string> items;
			for (int d = 0; d < ht::kDiffs; ++d) {
				items.push_back(Tr(ht::DiffOf(d).name));
			}
			const std::string lab = Upper(Tr("Difficulty"));
			const float       lw = Measure(F.r15, lab, .16f);
			float             sw = 4;
			for (const auto& s : items) {
				sw += Measure(F.r15, Upper(s), .06f) + 24;
			}
			const float x0 = L.x + L.w / 2 - (lw + 14 + sw) / 2;
			if (L.draw) {
				Text(dl, F.r15, x0, L.y + 9, Alpha(kMuted, a), lab, .16f);
				const int hit = Seg("##diff", x0 + lw + 14, L.y, items, g_diff);
				if (hit >= 0 && hit != g_diff) {
					Post(Act::Diff, hit);
				}
			}
			L.y += 36;
		}
		L.y += 10;
		ParaL(L, Tr(kDesc[g_diff]), F.l17, kMuted, true);
		HeadL(L, Tr("The rite"));
		ParaL(L, Tr("The words won't hold still. Each rune is a note of the tome's song: speak it as it reaches the ring and the melody plays on while the spell's sigil writes itself into your mind. Every rune you miss pulls at your Magicka, and if it runs dry the rite breaks."),
			F.l19, kText);
		L.y += 6;
		ParaL(L, TrF("The song: {}, led by {}.", Tr(song.name), Tr(hm::LeadWordsFor(g_school, song.inst))), F.l19, kMuted);
		HeadL(L, Tr("The tome"));
		ParaL(L, Config::Get().keepOnFail ? TrF("Learn {}% of the sigil to keep the spell. A failed rite scorches the tome's pages: you can read it again after a day.", static_cast<int>(std::lround(D.pass * 100)))
		                                  : TrF("Learn {}% of the sigil to keep the spell. Reading it uses up the tome either way, so a failed rite loses it.", static_cast<int>(std::lround(D.pass * 100))),
			F.l19, kText);
		L.y += 30;
		{
			const std::string b1 = ready ? Tr("Begin the rite") : Tr("Tuning the instruments…"), b2 = Tr("Calibrate"), b3 = Tr("Set it aside");
			const float       w1 = ButtonWidth(b1), w2 = ButtonWidth(b2), w3 = ButtonWidth(b3), tw = w1 + w2 + w3 + 36;
			float             x = L.x + L.w / 2 - tw / 2;
			if (L.draw) {
				if (Button("##go", b1, x, L.y, w1, true, ready)) {
					Post(Act::Begin);
				}
				if (Button("##cal", b2, x + w1 + 18, L.y, w2, false)) {
					Post(Act::Calibrate);
				}
				if (Button("##later", b3, x + w1 + w2 + 36, L.y, w3, false)) {
					Post(Act::SetAside);
				}
			}
			L.y += 44;
		}
		if (pass == 0) {
			h = L.y + 40 + 44;
		}
	}
}

// a slider in the preview's look: a thin well, a red diamond
bool Slider(ImDrawList* dl, const char* id, float x, float y, float w, double& v, double lo, double hi)
{
	ImGui::SetCursorScreenPos(P(x - 8, y - 10));
	ImGui::InvisibleButton(id, ImVec2(S(w + 16), S(24)));
	bool changed = false;
	if (ImGui::IsItemActive()) {
		const float mx = Stage(ImGui::GetIO().MousePos).x;
		const double nv = std::round(lo + (hi - lo) * Clamp((mx - x) / w, 0, 1));
		if (nv != v) {
			v = nv;
			changed = true;
		}
	}
	dl->AddRectFilled(P(x, y - 2), P(x + w, y + 2), kWell);
	const float tx = static_cast<float>(x + w * (v - lo) / (hi - lo));
	const ImVec2 d[4] = { P(tx, y - 11.3f), P(tx + 11.3f, y), P(tx, y + 11.3f), P(tx - 11.3f, y) };
	dl->AddQuadFilled(d[0], d[1], d[2], d[3], kRedHi);
	dl->AddQuad(d[0], d[1], d[2], d[3], kBronzeHi, S(1));
	return changed;
}

void DrawCal(ImDrawList* dl, float a)
{
	const float pw = 820, px = W / 2 - pw / 2, padX = 56;
	float       h = 0;
	for (int pass = 0; pass < 2; ++pass) {
		Lay L{ dl, pass == 1, px + padX, pw - padX * 2, pass ? PageAt(480, h) + 44 : 0, a };
		if (pass == 1) {
			Page(dl, px, PageAt(480, h), pw, h, a);
		}
		Title(L, Tr("Timing calibration"), F.r40);
		L.y += 12;
		ParaL(L, Overlay::UsingPad() ? Tr("Each rune touches the ring on a drum beat. Tap any button right as they meet. The test runs twice, about 20 seconds in all.")
		                             : Tr("Each rune touches the ring on a drum beat. Tap Space, any key, or click inside this window right as they meet. The test runs twice, about 20 seconds in all."),
			F.l19, kMuted, true);
		L.y += 12;
		// the sight: a rune falling to its gate on each beat
		const float sx = L.x + L.w / 2 - 320, sy = L.y;
		if (L.draw) {
			dl->AddRectFilled(P(sx, sy), P(sx + 640, sy + 150), Alpha(IM_COL32(5, 5, 5, 255), a));
			dl->AddRect(P(sx, sy), P(sx + 640, sy + 150), Alpha(kFrame, a), 0, 0, S(1));
			const float ry = sy + 112;
			dl->AddLine(P(sx + 60, ry), P(sx + 580, ry), SC(.35f * a), S(2));
			Rune(dl, 0, sx + 320, ry, .8f, a, true);
			if (g_ct) {
				const double Hh = Audio::Heard() - g_ct->t0;
				dl->PushClipRect(P(sx, sy), P(sx + 640, sy + 150), true);
				for (int k = 0; k < NB; ++k) {
					if (!IsBeat(k)) {
						continue;
					}
					const double dt = k * g_ct->b - Hh;
					if (dt < -.15 || dt > .9) {
						continue;
					}
					const float y = static_cast<float>(ry - dt / .9 * 150);
					Rune(dl, 0, sx + 320, y, .8f, static_cast<float>(dt < 0 ? 1 + dt / .15 : 1) * a, false);
				}
				dl->PopClipRect();
			}
		}
		L.y += 150 + 12;
		{
			const std::string bt = g_ct ? Tr("Testing…") : Tr("Start test");
			const float       bw = ButtonWidth(bt), stw = 220;
			const float       x0 = L.x + L.w / 2 - (bw + 16 + stw) / 2;
			if (L.draw) {
				if (Button("##tt", bt, x0, L.y, bw, true, !g_ct)) {
					Post(Act::CalStart);
				}
				Text(dl, F.r17, x0 + bw + 16, L.y + 12, Alpha(kTextHi, a), g_cst);
			}
			L.y += 44;
		}
		HeadL(L, Tr("Adjust by hand"));
		{
			const std::string lab = Tr("Timing offset");
			const float       lw = Measure(F.l19, lab);
			if (L.draw) {
				Text(dl, F.l19, L.x, L.y + 2, Alpha(kMuted, a), lab);
				double v = std::round(Config::Get().offsetMs);
				if (Slider(dl, "##ca", L.x + lw + 14, L.y + 12, 360, v, -250, 250)) {
					Post(Act::CalOffset, 0, v);
				}
				TextR(dl, F.r20, L.x + lw + 14 + 360 + 14 + 90, L.y + 1, Alpha(kTextHi, a), FmtMs(Config::Get().offsetMs / 1000.0));
			}
			L.y += 26;
		}
		L.y += 8;
		ParaL(L, Tr("Raise it if your presses count as late, lower it if they count as early."), F.l17, kMuted);
		L.y += 30;
		{
			const std::string b1 = Tr("Done"), b2 = Tr("Reset");
			const float       w1 = ButtonWidth(b1), w2 = ButtonWidth(b2);
			const float       x0 = L.x + L.w / 2 - (w1 + w2 + 18) / 2;
			if (L.draw) {
				if (Button("##cdone", b1, x0, L.y, w1, false)) {
					Post(Act::CalDone);
				}
				if (Button("##creset", b2, x0 + w1 + 18, L.y, w2, false, !g_ct)) {
					Post(Act::CalReset);
				}
			}
			L.y += 44;
		}
		if (pass == 0) {
			h = L.y + 40 + 44;
		} else if (g_ct && ImGui::IsMouseClicked(0) && !Hovering()) {
			// a click anywhere on the page that isn't a button counts as a tap (as the preview's)
			const ImVec2 m = Stage(ImGui::GetIO().MousePos);
			if (m.x >= px && m.x <= px + pw && m.y >= PageAt(480, h) && m.y <= PageAt(480, h) + h) {
				CalTap();
			}
		}
	}
}

void DrawPause(ImDrawList* dl, float a)
{
	const float pw = 520, px = W / 2 - pw / 2, padX = 56;
	float       h = 0;
	for (int pass = 0; pass < 2; ++pass) {
		Lay L{ dl, pass == 1, px + padX, pw - padX * 2, pass ? PageAt(470, h) + 44 : 0, a };
		if (pass == 1) {
			Page(dl, px, PageAt(470, h), pw, h, a);
		}
		Title(L, Tr("The rite holds"), F.r40);
		L.y += 14;
		ParaL(L, g_keep ? Tr("The runes hang in the air, waiting. Abandoning now scorches the tome.") : Tr("The runes hang in the air, waiting. Abandoning now loses the tome."), F.l19, kMuted, true);
		L.y += 30;
		const std::string b1 = Tr("Resume"), b2 = Tr("Abandon");
		const float       w1 = ButtonWidth(b1), w2 = ButtonWidth(b2), x0 = L.x + L.w / 2 - (w1 + w2 + 18) / 2;
		if (L.draw) {
			if (Button("##res", b1, x0, L.y, w1, true)) {
				Post(Act::Resume);
			}
			if (Button("##ab", b2, x0 + w1 + 18, L.y, w2, false)) {
				Post(Act::Abandon);
			}
		}
		L.y += 44;
		if (pass == 0) {
			h = L.y + 40 + 44;
		}
	}
}

void DrawResult(ImDrawList* dl, float a)
{
	const auto&       r = g_rite.result();
	const auto&       sc = g_rite.school();
	const float       pw = 780, px = W / 2 - pw / 2, padX = 56;
	const int         xp = static_cast<int>(std::lround(r.xp * Config::Get().xp));
	const std::string reason = r.why == ht::End::Magicka ? Tr("Your Magicka ran dry before the last rune.") :
	                           r.why == ht::End::Abandon ? Tr("You broke off the rite.") :
	                                                       TrF("You took in {}% of the sigil, short of the {}% it needed.", r.pct, static_cast<int>(std::lround(g_rite.pass() * 100)));
	float h = 0;
	for (int pass = 0; pass < 2; ++pass) {
		Lay L{ dl, pass == 1, px + padX, pw - padX * 2, pass ? PageAt(470, h) + 44 : 0, a };
		if (pass == 1) {
			Page(dl, px, PageAt(470, h), pw, h, a);
		}
		Sub(L, g_spell);
		L.y += 12;
		Title(L, r.ok ? Tr("Spell learned") : Tr("The rite fails"), F.r46, r.ok ? kTextHi : kHot);
		L.y += 10;
		Sub(L, r.ok ? TrF("{} · {}% · {}", Tr(r.grade), r.pct, Tr(g_rite.diff().name)) : TrF("{} · {}", Tr(r.grade), Tr(g_rite.diff().name)), r.ok ? kGood : kHot);
		L.y += 26;
		Stats(L, { { std::to_string(g_rite.perfect()), Tr("Perfect") }, { std::to_string(g_rite.good()), Tr("Good") }, { std::to_string(g_rite.missed()), Tr("Missed") } });
		Stats(L, { { std::to_string(g_rite.best()), Tr("Longest chain") }, { fmt::format("{}%", static_cast<int>(std::lround(g_rite.magicka() * 100))), Tr("Magicka left") },
					 { fmt::format("{}%", r.pct), Tr("Comprehension") } },
			false);
		HeadL(L, r.ok ? Tr("What it earns") : Tr("The tome"));
		if (r.ok) {
			ParaL(L, TrF("You know {} now, and the tome crumbles to ash.", g_spell), F.l19, kText);
			if (xp > 0) {
				ParaL(L, TrF("+{} {} experience.", xp, Tr(sc.key)), F.l19, kTextHi);
			}
			if (g_inspire > 0) {
				const int h = static_cast<int>(std::lround(Config::Get().inspireHours));
				ParaL(L, h == 24 ? TrF("Inspired: your Magicka regenerates {}% faster for a day.", g_inspire) :
				         h == 1  ? TrF("Inspired: your Magicka regenerates {}% faster for an hour.", g_inspire) :
				                   TrF("Inspired: your Magicka regenerates {}% faster for {} hours.", g_inspire, h),
					F.l19, kTextHi);
			}
		} else {
			ParaL(L, reason, F.l19, kMuted);
			L.y += 6;
			ParaL(L, g_keep ? Tr("The words slip away and the tome's pages scorch. You can read it again in a day.") : Tr("The words slip away as the tome crumbles to ash. You'll need another copy to try again."), F.l19, kText);
		}
		L.y += 30;
		const std::string b1 = Tr("Close");
		const float       w1 = ButtonWidth(b1);
		if (L.draw && Button("##close", b1, L.x + L.w / 2 - w1 / 2, L.y, w1, true)) {
			Post(Act::Close);
		}
		L.y += 44;
		if (pass == 0) {
			h = L.y + 40 + 44;
		}
	}
}

void DrawAll()
{
	Ui::SetLook(Config::Get().uiStyle);  // (the interface style: its colours, pages, keys and buttons)
	if (!BeginArea("##hearthtome")) {
		EndArea();
		return;
	}
	auto* dl = ImGui::GetWindowDrawList();
	DrawStage(dl);
	DrawIntro(dl);
	DrawHud(dl);
	// the shade over the hall behind a page
	if (g_shadeA > .01) {
		const float sw = ScreenW(), sh = ScreenH(), a = static_cast<float>(g_shadeA);
		dl->AddRectFilled(ImVec2(0, 0), ImVec2(sw, sh), IM_COL32(0, 0, 0, static_cast<int>(.35f * 255 * a)));
		const ImU32 e = IM_COL32(0, 0, 0, static_cast<int>(.4f * 255 * a)), t = IM_COL32(0, 0, 0, 0);
		dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sw, sh * .35f), e, e, t, t);
		dl->AddRectFilledMultiColor(ImVec2(0, sh * .65f), ImVec2(sw, sh), t, t, e, e);
		dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sw * .3f, sh), e, t, t, e);
		dl->AddRectFilledMultiColor(ImVec2(sw * .7f, 0), ImVec2(sw, sh), t, e, e, t);
	}
	if (g_menuA > .01) {
		DrawMenu(dl, static_cast<float>(g_menuA));
	}
	if (g_calA > .01) {
		DrawCal(dl, static_cast<float>(g_calA));
	}
	if (g_pauseA > .01) {
		DrawPause(dl, static_cast<float>(g_pauseA));
	}
	if (g_phase == Phase::Result && g_vt >= g_resultAt) {
		g_resultShown = true;
	}
	if (g_resA > .01) {
		DrawResult(dl, static_cast<float>(g_resA));
	}
	DrawOutro(dl);
	EndArea();
	if (!Overlay::GameCursorShown() && !(g_phase == Phase::Rite && !g_paused && Overlay::UsingPad())) {
		Ui::Cursor();
	}
}
