// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
//
// The Hall of the Elements, as the preview's: the College of Winterhold's own round hall (its wall piece, a 30-degree
// slice with its floor and window, twelve times round, and the well in the middle), lit by the game's hour as the
// preview lights it: the sun or the moons through the windows (their glass glowing the sky's colour), two warm lights
// either side, the school's glow over the well swelling with the rite's chain. No shadows, as the preview has none.
//
// Included inside Rite.cpp's anonymous namespace.

namespace hall
{
	using hb::Quat;
	using hb::Vec3;
	constexpr double kS = 0.01428;  // metres a game unit
	constexpr const char* kWall = "architecture\\winterhold\\winterholdtowerintwall02.nif";
	constexpr const char* kWell = "architecture\\winterhold\\winterholdtowerwell01.nif";

	// the preview's space (three's: y up, metres) to the lab's (z up, game units)
	struct V
	{
		double x = 0, y = 0, z = 0;
	};
	Vec3 ToLab(const V& w) { return { w.x / kS, -w.z / kS, w.y / kS }; }
	Vec3 DirLab(const V& d) { return Vec3{ d.x, -d.z, d.y }.Normalized(); }

	std::vector<Scene::Id> g_pieces;
	std::vector<Scene::Id> g_glass;  // (the wall pieces: their windows glow by the hour)
	double                 g_glow = 28.0;

	void Build()
	{
		g_pieces.clear();
		g_glass.clear();
		g_glow = 28.0;
		for (int k = 0; k < 12; ++k) {
			const auto id = Scene::Add(kWall);
			if (id < 0) {
				spdlog::warn("The hall's wall ({}) didn't load", kWall);
				break;
			}
			Scene::Place(id, Vec3{ 0, 0, 0 }, Quat::FromAxisAngle({ 0, 0, 1 }, k * 30.0 * 3.14159265358979 / 180.0), 1.0f);
			auto& lk = Scene::LookOf(id);
			lk.shadow = false;
			lk.occludes = false;
			g_pieces.push_back(id);
			g_glass.push_back(id);
		}
		if (const auto w = Scene::Add(kWell); w >= 0) {
			Scene::Place(w, Vec3{ 0, 0, 0 }, Quat{}, 1.0f);
			Scene::LookOf(w).shadow = false;
			Scene::LookOf(w).occludes = false;
			g_pieces.push_back(w);
		} else {
			spdlog::warn("The hall's well ({}) didn't load", kWell);
		}
	}

	// ---------------------------------------------------------------- the hour and the light (the preview's applyHour)
	double Hour()
	{
		switch (Config::Get().light) {
		case 1: return 12.5;
		case 2: return 0.5;
		default:
			{
				auto* cal = RE::Calendar::GetSingleton();
				return cal ? cal->GetHour() : 12.0;
			}
		}
	}
	struct C3
	{
		double r = 0, g = 0, b = 0;
		C3     operator*(double k) const { return { r * k, g * k, b * k }; }
	};
	double SrgbToLin(double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); }
	double LinToSrgb(double c) { return c <= 0.0031308 ? c * 12.92 : 1.055 * std::pow(c, 1.0 / 2.4) - 0.055; }
	C3     Rgb(double r, double g, double b) { return { SrgbToLin(r), SrgbToLin(g), SrgbToLin(b) }; }  // three's setRGB(.., SRGB)
	C3     Hex(int h) { return Rgb(((h >> 16) & 255) / 255.0, ((h >> 8) & 255) / 255.0, (h & 255) / 255.0); }
	C3     Mix(const C3& a, const C3& b, double t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
	double SStep(double a, double b, double x)
	{
		const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
		return t * t * (3 - 2 * t);
	}
	void Put(float* o, const C3& c, double k = 1.0) { o[0] = static_cast<float>(c.r * k), o[1] = static_cast<float>(c.g * k), o[2] = static_cast<float>(c.b * k); }
	void PutV(float* o, const Vec3& v) { o[0] = static_cast<float>(v.x), o[1] = static_cast<float>(v.y), o[2] = static_cast<float>(v.z); }

	// each frame: the light by the hour, the glow over the well (the school's colour; a_glowWant: what it swells
	// toward; a_pulse: the beat's, 0..1), the side lights warmed toward the school's colour, the camera's slow drift
	// (a_t: seconds)
	void Place(double a_dt, int a_school, double a_glowWant, double a_pulse, double a_t)
	{
		const auto& a_rgb = ht::SchoolOf(a_school).rgb;
		constexpr double kInvPi = 1.0 / 3.14159265358979;
		const double     h = Hour();
		const double     ph = 2 * 3.14159265358979 * (h - 6.25) / 24, e = std::sin(ph);  // the sun up at 6:15, highest at 12:15, down at 18:15
		const double     day = SStep(-0.06, 0.32, e), dusk = std::exp(-std::pow(e / 0.17, 2)), night = 1 - SStep(-0.24, 0.0, e);
		const C3 sunHi = Rgb(1, .95, .86), sunLo = Rgb(1, .58, .3), hemiNight = Hex(0x3a4560), hemiDay = Rgb(.62, .72, .86), duskC = Rgb(.98, .55, .28);
		const C3 bgNight = Rgb(.015, .02, .035), bgDay = Rgb(.16, .18, .22), winNight = Rgb(.35, .45, .8), winDay = Rgb(1, 1, 1);
		// the sun's way (as the Forge preview's)
		const double s0x = -std::cos(ph), s0z = -std::sin(ph) - 0.45, s0n = std::hypot(s0x, s0z);
		const double ce = std::cos(e * 1.08), se = std::sin(e * 1.08);
		V            sunDir{ s0x / s0n * ce, se, s0z / s0n * ce };
		const C3     sunC = Mix(sunLo, sunHi, SStep(0.05, 0.45, e)) * SStep(-0.1, 0.05, e);

		Render3D::Frame f;
		f.own = true;
		const C3 bg = Mix(Mix(bgNight, bgDay, day), duskC * 0.25, dusk * 0.5);
		f.backdrop[0] = static_cast<float>(LinToSrgb(bg.r)), f.backdrop[1] = static_cast<float>(LinToSrgb(bg.g)), f.backdrop[2] = static_cast<float>(LinToSrgb(bg.b));
		Put(f.fogColor, bg);
		f.fog = static_cast<float>((0.03 + (0.018 - 0.03) * day) * kS);  // (three's FogExp2, per metre, to per unit)
		// the sun (no shadows, as the preview)
		PutV(f.keyDir, DirLab(sunDir));
		Put(f.keyColor, sunC, 2.4 * SStep(-0.02, 0.2, e) * kInvPi);
		// the hemisphere: the sky's colour above, the floor's below
		const double hemiI = 0.4 + (1.05 - 0.4) * day;
		Put(f.sky, Mix(Mix(hemiNight, hemiDay, day), duskC, dusk * 0.25), hemiI * kInvPi);
		Put(f.ground, Hex(0x1c1610), hemiI * kInvPi);
		auto& L = f.lights;
		L.on = true;
		L.unitM = static_cast<float>(kS);
		PutV(L.moonDir, DirLab(V{ -12, 20, -8 }));
		Put(L.moonColor, Hex(0x9fb4ff), 0.55 * night * kInvPi);
		auto point = [&](const V& a_at, const C3& a_c, double a_i) {
			if (L.points >= 6 || a_i <= 0.0) {
				return;
			}
			PutV(L.point[L.points], ToLab(a_at));
			Put(L.pointColor[L.points], a_c, a_i * kInvPi);
			L.pointSoft[L.points] = 0.1f;
			++L.points;
		};
		// the side lights: warm, drawn toward the school's colour, each school its own way (slow, never a flicker):
		// Destruction's embers breathe, Illusion's drift toward blue and back, Restoration's burn brighter, like sun
		const C3 school = Rgb(a_rgb[0] / 255.0, a_rgb[1] / 255.0, a_rgb[2] / 255.0);
		C3       side = Mix(Hex(0xffa060), school, 0.45);
		double   warm = 55 + (22 - 55) * day;
		const bool calm = Config::Get().reduceFlash;
		switch (a_school) {
		case 0:
			warm *= 1.0 + (calm ? 0.0 : 0.08 * std::sin(a_t * 2 * 3.14159265358979 * 0.35));
			break;
		case 3:
			side = Mix(side, Rgb(.55, .5, 1), 0.35 * (0.5 + 0.5 * std::sin(a_t * 0.5)));
			break;
		case 4:
			warm *= 1.15;
			break;
		default:
			break;
		}
		point({ -6, 2.4, 4 }, side, warm);
		point({ 6, 2.4, 4 }, side, warm);
		g_glow += (a_glowWant - g_glow) * (1 - std::exp(-a_dt * 1.8));  // (swells slowly with the chain: no flashing)
		point({ 0, 2.6, 0 }, school, g_glow * (1.0 + 0.18 * a_pulse));  // (and lifts a little on the beat)
		L.envIntensity = 0.0f;  // (the preview has no environment light)
		f.exposure = 1.2f;
		Scene::SetPlace(f);
		Scene::SetFire(Vec3{ 0, 0, 0 }, 0.0f);
		// the windows: the sky's colour through them
		const C3     wc = Mix(Mix(winNight, winDay, day), duskC, dusk * 0.7);
		const double wi = 1.3 + (3.2 - 1.3) * day;
		for (const auto id : g_glass) {
			auto& lk = Scene::LookOf(id);
			Put(lk.glowColor, wc, wi);
		}
		// the camera, drifting a little (the preview's)
		const V eye{ std::sin(a_t * 0.11) * 0.35, 2.0 + std::sin(a_t * 0.17) * 0.05, 8.6 }, at{ 0, 2.3, 0 };
		Scene::SetEye(ToLab(eye), ToLab(at), 50.0f, true);
		Scene::SetTone(1.2f, static_cast<float>(0.2 * Config::Get().glow), true);
	}
}
