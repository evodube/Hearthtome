// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).

#include "Mixer.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>
#include <deque>

namespace hm
{
	namespace
	{
		constexpr double kPi = 3.14159265358979323846;
		constexpr double kFloor = 0.0001;  // the preview's envelopes start and end here (exponential ramps can't reach 0)

		// ------------------------------------------------------------ an FFT (radix 2, in place)
		using Cx = std::complex<float>;
		class Fft
		{
		public:
			explicit Fft(int a_n) : m_n(a_n), m_tw(a_n / 2), m_rev(a_n)
			{
				int bits = 0;
				while ((1 << bits) < a_n) {
					++bits;
				}
				for (int i = 0; i < a_n; ++i) {
					int r = 0;
					for (int b = 0; b < bits; ++b) {
						r |= ((i >> b) & 1) << (bits - 1 - b);
					}
					m_rev[i] = r;
				}
				for (int i = 0; i < a_n / 2; ++i) {
					m_tw[i] = std::polar(1.0f, static_cast<float>(-2 * kPi * i / a_n));
				}
			}
			void Run(Cx* a, bool a_inverse) const
			{
				const int n = m_n;
				for (int i = 0; i < n; ++i) {
					if (i < m_rev[i]) {
						std::swap(a[i], a[m_rev[i]]);
					}
				}
				for (int len = 2; len <= n; len <<= 1) {
					const int half = len / 2, step = n / len;
					for (int i = 0; i < n; i += len) {
						for (int j = 0; j < half; ++j) {
							Cx w = m_tw[j * step];
							if (a_inverse) {
								w = std::conj(w);
							}
							const Cx u = a[i + j], v = a[i + j + half] * w;
							a[i + j] = u + v;
							a[i + j + half] = u - v;
						}
					}
				}
				if (a_inverse) {
					const float k = 1.0f / n;
					for (int i = 0; i < n; ++i) {
						a[i] *= k;
					}
				}
			}

		private:
			int              m_n;
			std::vector<Cx>  m_tw;
			std::vector<int> m_rev;
		};

		// ------------------------------------------------------------ the hall's reverb: the preview's impulse, convolved
		// (uniformly partitioned, overlap-save; the impulse's own 22 ms of silence covers the block's latency)
		class Convolver
		{
		public:
			static constexpr int B = 512, N = 1024, K = N / 2 + 1;
			Convolver() : m_fft(N) {}

			void SetImpulse(const std::vector<float>& a_ir, int a_skip)
			{
				const int len = static_cast<int>(a_ir.size()) - a_skip;
				m_parts = std::max(1, (len + B - 1) / B);
				m_h.assign(static_cast<std::size_t>(m_parts) * K, Cx{});
				std::vector<Cx> buf(N);
				for (int p = 0; p < m_parts; ++p) {
					std::fill(buf.begin(), buf.end(), Cx{});
					for (int i = 0; i < B; ++i) {
						const int s = a_skip + p * B + i;
						if (s < static_cast<int>(a_ir.size())) {
							buf[i] = Cx(a_ir[s], 0);
						}
					}
					m_fft.Run(buf.data(), false);
					std::copy(buf.begin(), buf.begin() + K, m_h.begin() + static_cast<std::size_t>(p) * K);
				}
				m_x.assign(static_cast<std::size_t>(m_parts) * K, Cx{});
				m_live.assign(m_parts, false);
				m_head = 0;
				std::fill(std::begin(m_prev), std::end(m_prev), 0.0f);
			}

			// one block of B samples in, B out
			void Block(const float* a_in, float* a_out)
			{
				std::vector<Cx>& buf = m_buf;
				buf.resize(N);
				bool any = false;
				for (int i = 0; i < B; ++i) {
					buf[i] = Cx(m_prev[i], 0);
					buf[B + i] = Cx(a_in[i], 0);
					any = any || a_in[i] != 0.0f || m_prev[i] != 0.0f;
				}
				std::memcpy(m_prev, a_in, sizeof m_prev);
				m_head = (m_head + m_parts - 1) % m_parts;
				m_live[m_head] = any;
				if (any) {
					m_fft.Run(buf.data(), false);
					std::copy(buf.begin(), buf.begin() + K, m_x.begin() + static_cast<std::size_t>(m_head) * K);
				}
				// sum the partitions
				std::vector<Cx>& y = m_y;
				y.assign(N, Cx{});
				bool out = false;
				for (int p = 0; p < m_parts; ++p) {
					const int slot = (m_head + p) % m_parts;
					if (!m_live[slot]) {
						continue;
					}
					out = true;
					const Cx* x = m_x.data() + static_cast<std::size_t>(slot) * K;
					const Cx* h = m_h.data() + static_cast<std::size_t>(p) * K;
					for (int k = 0; k < K; ++k) {
						y[k] += x[k] * h[k];
					}
				}
				if (!out) {
					std::fill(a_out, a_out + B, 0.0f);
					return;
				}
				for (int k = 1; k < N / 2; ++k) {
					y[N - k] = std::conj(y[k]);
				}
				m_fft.Run(y.data(), true);
				for (int i = 0; i < B; ++i) {
					a_out[i] = y[B + i].real();
				}
			}

		private:
			Fft               m_fft;
			int               m_parts = 1, m_head = 0;
			std::vector<Cx>   m_h, m_x, m_buf, m_y;
			std::vector<bool> m_live;
			float             m_prev[B]{};
		};

		// ------------------------------------------------------------ a biquad, as Web Audio's BiquadFilterNode
		struct Biquad
		{
			double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
			void   Set(Mixer::Filt a_t, double a_f, double a_q, double a_rate)
			{
				const double w0 = 2 * kPi * std::clamp(a_f, 1.0, a_rate * 0.49) / a_rate, c = std::cos(w0), s = std::sin(w0);
				double       B0, B1, B2, A0, A1, A2;
				if (a_t == Mixer::Filt::Bandpass) {
					const double al = s / (2 * std::max(a_q, 0.0001));
					B0 = al, B1 = 0, B2 = -al, A0 = 1 + al, A1 = -2 * c, A2 = 1 - al;
				} else {
					const double al = s / (2 * std::pow(10.0, a_q / 20));  // (lowpass and highpass: Q in dB)
					if (a_t == Mixer::Filt::Lowpass) {
						B0 = (1 - c) / 2, B1 = 1 - c, B2 = (1 - c) / 2;
					} else {
						B0 = (1 + c) / 2, B1 = -(1 + c), B2 = (1 + c) / 2;
					}
					A0 = 1 + al, A1 = -2 * c, A2 = 1 - al;
				}
				b0 = B0 / A0, b1 = B1 / A0, b2 = B2 / A0, a1 = A1 / A0, a2 = A2 / A0;
			}
			float Run(float x)
			{
				const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
				x2 = x1, x1 = x, y2 = y1, y1 = y;
				return static_cast<float>(y);
			}
		};

		// ------------------------------------------------------------ the master's compressor and limiter (as Chromium's
		// DynamicsCompressorNode: a soft knee above the threshold, and its make-up gain, the curve's loss at full scale ^0.6)
		struct Comp
		{
			double T, K, R, att, rel, gr = 0, makeup = 0;
			Comp(double a_t, double a_k, double a_r, double a_att, double a_rel) : T(a_t), K(a_k), R(a_r), att(a_att), rel(a_rel)
			{
				makeup = 0.6 * -Curve(0.0);
			}
			double Curve(double x) const  // dB in to the gain change (dB, <= 0)
			{
				if (x <= T) {
					return 0;
				}
				if (K > 0 && x < T + K) {
					return (1 / R - 1) * (x - T) * (x - T) / (2 * K);
				}
				const double yK = T + K * (1 + 1 / R) / 2;
				return yK + (x - (T + K)) / R - x;
			}
			// (Chromium's 6 ms pre-delay: the level is read ahead of the sound it turns down)
			std::vector<float> la[2];
			int                lw = 0;
			double             ka = 0, kr = 0;
			void Run(float& l, float& r, double a_rate)
			{
				if (la[0].empty()) {
					for (auto& b : la) {
						b.assign(static_cast<std::size_t>(std::max(1.0, 0.006 * a_rate)), 0.0f);
					}
					ka = 1 - std::exp(-1 / (att * a_rate)), kr = 1 - std::exp(-1 / (rel * a_rate));
				}
				const double peak = std::max(std::abs(l), std::abs(r));
				const double want = peak > 1e-6 ? Curve(20 * std::log10(peak)) : 0.0;
				gr += (want - gr) * (want < gr ? ka : kr);
				const float g = static_cast<float>(std::pow(10.0, (gr + makeup) / 20));
				const float dl = la[0][lw], dr = la[1][lw];
				la[0][lw] = l, la[1][lw] = r;
				lw = (lw + 1) % static_cast<int>(la[0].size());
				l = dl * g, r = dr * g;
			}
		};

		inline float PolyBlep(double t, double dt)
		{
			if (t < dt) {
				t /= dt;
				return static_cast<float>(t + t - t * t - 1);
			}
			if (t > 1 - dt) {
				t = (t - 1) / dt;
				return static_cast<float>(t * t + t + t + 1);
			}
			return 0.0f;
		}
	}

	// ---------------------------------------------------------------- the mixer
	struct Sample
	{
		std::vector<std::int16_t> d;
		double             rate = 44100, on = 0;  // its onset (seconds), where the preview starts it
		float              pk = 1;
	};
	struct Inst
	{
		std::map<int, Sample> notes;
		float                 norm = 1;
	};

	struct Mixer::Impl
	{
		double rate;
		explicit Impl(double a_rate) : rate(a_rate) {}

		std::map<std::string, Inst> inst;
		mutable std::mutex          instMtx;

		// ---- what the main thread asks for
		struct Cmd
		{
			enum class K : std::uint8_t { Play, Tone, Noise, Stop, Fade, Delay, Vol, StopAll } k = K::Play;
			Handle      id = 0;
			int         bus = 0;
			Chan        ch = Chan::Notes;
			double      mix = 1, t = 0, dur = 0, v = 0, f = 0, f2 = 0, q = 1, tc = 0.25;
			Opts        o;
			Wave        w = Wave::Sine;
			Filt        ft = Filt::Lowpass;
			const Sample* smp = nullptr;
			double      norm = 1;
			int         midi = 0;
		};
		std::mutex       cmdMtx;
		std::vector<Cmd> cmds;
		std::atomic<Handle> nextId{ 1 };
		std::atomic<int>    nextBus{ 1 };
		int                 curBus = 0;
		Chan                curChan = Chan::Notes;
		double              curMix = 1;

		// ---- the audio thread's
		struct Voice
		{
			enum class K : std::uint8_t { Sample, Tone, Noise } kind;
			Handle        id = 0;
			int           bus = 0;
			Chan          ch = Chan::Notes;
			float         mix = 1, wet = 0, dl = 0, gl = 1, gr = 1;
			std::int64_t  s0 = 0, dead = 0;
			// the envelope: v0 to v1 (exponential) over [s0, a1], held to h, to vEnd (exponential) at e; stopped: to the
			// floor from sStop
			std::int64_t  a1 = 0, h = 0, e = 0, sStop = -1;
			double        v0 = kFloor, v1 = 1, vEnd = kFloor, env = 0, k = 1, stopK = 1;
			int           phase = -1;
			// a recording
			const Sample* smp = nullptr;
			double        pos = 0, inc = 1, ls = 0, le = 0;
			bool          loop = false;
			// a tone
			Wave          w = Wave::Sine;
			double        ph = 0, f = 440, fk = 1;
			std::int64_t  fEnd = 0;
			// noise
			Biquad        bq;
			std::uint32_t seed = 1;
		};
		std::vector<Voice> voices;
		std::int64_t       clock = 0;  // samples rendered

		struct Bus
		{
			double g = 1, target = 1, k = 0;  // its fade: toward target by k per sample
			std::int64_t deadAt = -1;
		};
		std::map<int, Bus> buses;
		double             vol[2]{ 1, 1 }, volT[2]{ 1, 1 };

		// the reverb, the echo, the master
		Convolver            conv[2];
		float                irScale = 1;
		std::vector<float>   wetIn[2], wetOut[2];
		int                  wetFill = 0;
		std::vector<float>   dlyBuf[2];
		int                  dlyW = 0;
		double               dlyT = 0.45;
		Biquad               dlyLp[2];
		float                dlyFb[2]{};
		Comp                 comp{ -16, 10, 3, 0.01, 0.25 }, lim{ -2, 0, 20, 0.002, 0.1 };

		void BuildReverb()
		{
			// the preview's impulse: 3.2 s of low-passed noise dying away (louder late, the hall's bloom), 22 ms in, with six
			// early reflections; normalised as Web Audio's ConvolverNode does (by its RMS power, calibrated -58 dB)
			const int    sr = static_cast<int>(rate), len = static_cast<int>(rate * 3.2), pre = static_cast<int>(rate * .022);
			std::uint32_t s = 0x9E3779B9u;
			auto rnd = [&s] {
				s ^= s << 13, s ^= s >> 17, s ^= s << 5;
				return (s & 0xFFFFFF) / 16777216.0;
			};
			std::vector<float> ir[2];
			double             power = 0;
			for (int c = 0; c < 2; ++c) {
				ir[c].assign(len, 0.0f);
				double lp = 0;
				for (int i = pre; i < len; ++i) {
					const double tt = static_cast<double>(i - pre) / sr, k = std::min(.93, .2 + tt * .4);
					lp = lp * k + (rnd() * 2 - 1) * (1 - k);
					ir[c][i] = static_cast<float>(lp * std::exp(-tt * 2.3) * (1.6 + tt));
				}
				const double ref[6][2] = { { 11, .5 }, { 19, .35 }, { 27, .3 }, { 41, .22 }, { 53, .18 }, { 67, .12 } };
				for (const auto& r : ref) {
					const int at = pre + static_cast<int>(sr * (r[0] + c * 3) / 1000);
					if (at < len) {
						ir[c][at] += static_cast<float>(r[1] * (c ? -1 : 1));
					}
				}
				for (const float x : ir[c]) {
					power += static_cast<double>(x) * x;
				}
			}
			power = std::sqrt(power / (2.0 * len));
			if (!(power >= 0.000125)) {
				power = 0.000125;
			}
			irScale = static_cast<float>(1 / power * std::pow(10.0, -58 / 20.0) * (44100.0 / rate));
			// the convolver's block latency taken out of the impulse's silent start
			for (int c = 0; c < 2; ++c) {
				conv[c].SetImpulse(ir[c], std::min(pre, Convolver::B));
				wetIn[c].assign(Convolver::B, 0.0f);
				wetOut[c].assign(Convolver::B, 0.0f);
			}
			wetFill = 0;
			for (int c = 0; c < 2; ++c) {
				dlyBuf[c].assign(static_cast<std::size_t>(rate * 1.6) + 4, 0.0f);
				dlyLp[c].Set(Filt::Lowpass, 2600, 1, rate);
			}
		}

		std::int64_t At(double t) const { return static_cast<std::int64_t>(std::llround(t * rate)); }

		// the envelope's value at a sample (exact), and its per-sample step from there
		void EnvSeek(Voice& v, std::int64_t s)
		{
			auto expAt = [](double a, double b, std::int64_t s0, std::int64_t s1, std::int64_t x) {
				if (s1 <= s0) {
					return b;
				}
				return a * std::pow(b / a, std::clamp(static_cast<double>(x - s0) / static_cast<double>(s1 - s0), 0.0, 1.0));
			};
			auto stepOf = [](double a, double b, std::int64_t s0, std::int64_t s1) { return s1 > s0 ? std::pow(b / a, 1.0 / static_cast<double>(s1 - s0)) : 1.0; };
			if (s < v.a1) {
				v.phase = 0, v.env = expAt(v.v0, v.v1, v.s0, v.a1, s), v.k = stepOf(v.v0, v.v1, v.s0, v.a1);
			} else if (s < v.h) {
				v.phase = 1, v.env = v.v1, v.k = 1;
			} else if (s < v.e) {
				v.phase = 2, v.env = expAt(v.v1, v.vEnd, v.h, v.e, s), v.k = stepOf(v.v1, v.vEnd, v.h, v.e);
			} else {
				v.phase = 3, v.env = v.vEnd, v.k = 1;
			}
		}
		inline float EnvNext(Voice& v, std::int64_t s)
		{
			if (v.sStop >= 0 && s >= v.sStop) {
				v.env = kFloor + (v.env - kFloor) * v.stopK;
				return static_cast<float>(v.env);
			}
			const int want = s < v.a1 ? 0 : s < v.h ? 1 : s < v.e ? 2 : 3;
			if (want != v.phase) {
				EnvSeek(v, s);
			} else if (v.phase == 0 || v.phase == 2) {
				v.env *= v.k;
			}
			return static_cast<float>(v.env);
		}

		void Pan(Voice& v, double a_pan)
		{
			if (a_pan != 0.0) {  // (Web Audio's StereoPannerNode on a mono note: equal power)
				const double x = (std::clamp(a_pan, -1.0, 1.0) + 1) / 2;
				v.gl = static_cast<float>(std::cos(x * kPi / 2)), v.gr = static_cast<float>(std::sin(x * kPi / 2));
			} else {  // (no panner: the mono note in both ears, as it is)
				v.gl = v.gr = 1.0f;
			}
		}

		void Apply(const Cmd& c)
		{
			switch (c.k) {
			case Cmd::K::Play:
				{
					if (!c.smp) {
						return;
					}
					Voice v;
					v.kind = Voice::K::Sample;
					v.id = c.id, v.bus = c.bus, v.ch = c.ch, v.mix = static_cast<float>(c.mix), v.wet = static_cast<float>(c.o.wet), v.dl = static_cast<float>(c.o.dl);
					Pan(v, c.o.pan);
					const double midi = 69 + 12 * std::log2(c.f / 440), ratio = std::pow(2.0, (midi - c.midi) / 12);
					v.smp = c.smp;
					v.inc = ratio * c.smp->rate / rate;
					v.pos = c.smp->on * c.smp->rate;
					const double dur = static_cast<double>(c.smp->d.size()) / c.smp->rate;
					if (c.o.loop && c.dur * ratio > dur - c.smp->on - .5) {
						v.loop = true, v.ls = (c.smp->on + 1.0) * c.smp->rate, v.le = (c.smp->on + 2.6) * c.smp->rate;
						if (v.le > static_cast<double>(c.smp->d.size())) {
							v.le = static_cast<double>(c.smp->d.size());
						}
					}
					const double end = c.t + c.dur, vv = std::max(.0002, c.v * c.norm);
					v.s0 = At(c.t), v.a1 = At(c.t + c.o.a), v.h = At(std::max(c.t + c.o.a, end - c.o.r)), v.e = At(end + .02);
					v.v0 = kFloor, v.v1 = vv, v.vEnd = kFloor;
					v.dead = At(end + .1);
					Start(std::move(v));
					break;
				}
			case Cmd::K::Tone:
				{
					Voice v;
					v.kind = Voice::K::Tone;
					v.id = c.id, v.bus = c.bus, v.ch = c.ch, v.mix = static_cast<float>(c.mix), v.wet = static_cast<float>(c.o.wet), v.dl = static_cast<float>(c.o.dl);
					v.w = c.w, v.f = c.f;
					v.s0 = At(c.t), v.a1 = At(c.t + .006), v.h = v.a1, v.e = At(c.t + c.dur);
					v.v0 = kFloor, v.v1 = std::max(kFloor, c.v), v.vEnd = kFloor;
					v.dead = At(c.t + c.dur + .05);
					v.fEnd = v.e;
					v.fk = c.f2 > 0 && v.e > v.s0 ? std::pow(c.f2 / c.f, 1.0 / static_cast<double>(v.e - v.s0)) : 1.0;
					Start(std::move(v));
					break;
				}
			case Cmd::K::Noise:
				{
					Voice v;
					v.kind = Voice::K::Noise;
					v.id = c.id, v.bus = c.bus, v.ch = c.ch, v.mix = static_cast<float>(c.mix), v.wet = static_cast<float>(c.o.wet), v.dl = static_cast<float>(c.o.dl);
					v.bq.Set(c.ft, c.f, c.q, rate);
					v.s0 = At(c.t), v.a1 = v.s0, v.h = v.s0, v.e = At(c.t + c.dur);
					v.v0 = v.v1 = std::max(kFloor, c.v), v.vEnd = kFloor;
					v.dead = At(c.t + c.dur + .05);
					v.seed = 0x2545F491u ^ static_cast<std::uint32_t>(c.id * 2654435761u);
					Start(std::move(v));
					break;
				}
			case Cmd::K::Stop:
				for (auto& v : voices) {
					if (v.id == c.id) {
						const std::int64_t at = std::max(At(c.t), clock);
						if (v.sStop < 0 || at < v.sStop) {
							if (at > v.s0) {
								EnvSeek(v, at);  // (held at its value then: cancelAndHoldAtTime)
							}
							v.sStop = at;
							v.stopK = std::exp(-1 / (.025 * rate));
							v.dead = std::min(v.dead, at + At(.5));
						}
					}
				}
				break;
			case Cmd::K::Fade:
				{
					auto& b = buses[c.bus];
					b.target = kFloor;
					b.k = 1 - std::exp(-1 / (std::max(.001, c.tc) * rate));
					b.deadAt = clock + At(c.tc * 12 + .5);
					break;
				}
			case Cmd::K::Delay:
				dlyT = std::clamp(c.t, 0.003, 1.5);
				break;
			case Cmd::K::Vol:
				volT[static_cast<int>(c.ch)] = c.v;
				break;
			case Cmd::K::StopAll:
				voices.clear();
				break;
			}
		}

		void Start(Voice&& v)
		{
			if (voices.size() >= 192) {  // (the oldest let go)
				voices.erase(voices.begin());
			}
			voices.push_back(std::move(v));
		}

		float Osc(Voice& v)
		{
			const double dt = v.f / rate;
			float        o;
			switch (v.w) {
			case Wave::Sine: o = static_cast<float>(std::sin(2 * kPi * v.ph)); break;
			case Wave::Saw: o = static_cast<float>(2 * v.ph - 1) - PolyBlep(v.ph, dt); break;
			case Wave::Square: o = (v.ph < .5 ? 1.0f : -1.0f) + PolyBlep(v.ph, dt) - PolyBlep(std::fmod(v.ph + .5, 1.0), dt); break;
			default: o = static_cast<float>(v.ph < .5 ? 4 * v.ph - 1 : 3 - 4 * v.ph); break;
			}
			v.ph += dt;
			if (v.ph >= 1) {
				v.ph -= 1;
			}
			return o;
		}

		// one stretch of samples: every voice, the buses, the sends
		void Mix(float* dry, float* wet, float* dly, int n)
		{
			// the buses' and channels' gains through it
			for (auto& [id, b] : buses) {
				(void)id;
				if (b.k > 0) {
					for (int i = 0; i < n; ++i) {
						b.g += (b.target - b.g) * b.k;
					}
				}
			}
			const double vk = 1 - std::exp(-1 / (.03 * rate));
			float        chg[2];
			for (int c = 0; c < 2; ++c) {
				vol[c] += (volT[c] - vol[c]) * (1 - std::pow(1 - vk, n));
				chg[c] = static_cast<float>(vol[c] * vol[c]);  // (heard as v^2, as the preview)
			}
			for (auto& v : voices) {
				const auto bi = buses.find(v.bus);
				const float bg = bi == buses.end() ? 1.0f : static_cast<float>(bi->second.g);
				const float g = v.mix * bg * chg[static_cast<int>(v.ch)];
				for (int i = 0; i < n; ++i) {
					const std::int64_t s = clock + i;
					if (s < v.s0 || s >= v.dead) {
						continue;
					}
					if (s == v.s0 || v.phase < 0) {
						EnvSeek(v, s);
					}
					const float env = EnvNext(v, s);
					float       x = 0;
					if (v.kind == Voice::K::Sample) {
						const auto& d = v.smp->d;
						if (v.loop && v.pos >= v.le) {
							v.pos = v.ls + std::fmod(v.pos - v.ls, std::max(1.0, v.le - v.ls));
						}
						const std::size_t p = static_cast<std::size_t>(v.pos);
						if (p + 1 >= d.size()) {
							v.dead = s;
							break;
						}
						const float fr = static_cast<float>(v.pos - static_cast<double>(p));
						x = (d[p] + (d[p + 1] - d[p]) * fr) * (1.0f / 32768.0f);
						v.pos += v.inc;
					} else if (v.kind == Voice::K::Tone) {
						x = Osc(v);
						if (s < v.fEnd) {
							v.f *= v.fk;
						}
					} else {
						v.seed ^= v.seed << 13, v.seed ^= v.seed >> 17, v.seed ^= v.seed << 5;
						x = v.bq.Run(static_cast<float>((v.seed & 0xFFFFFF) / 8388608.0 - 1.0));
					}
					x *= env * g;
					const float l = x * v.gl, r = x * v.gr;
					dry[i * 2] += l, dry[i * 2 + 1] += r;
					if (v.wet > 0) {
						wet[i * 2] += l * v.wet, wet[i * 2 + 1] += r * v.wet;
					}
					if (v.dl > 0) {
						dly[i * 2] += l * v.dl, dly[i * 2 + 1] += r * v.dl;
					}
				}
			}
			clock += n;
			voices.erase(std::remove_if(voices.begin(), voices.end(), [&](const Voice& v) { return v.dead <= clock; }), voices.end());
			for (auto it = buses.begin(); it != buses.end();) {
				if (it->second.deadAt >= 0 && it->second.deadAt <= clock) {
					const int id = it->first;
					voices.erase(std::remove_if(voices.begin(), voices.end(), [id](const Voice& v) { return v.bus == id; }), voices.end());
					it = buses.erase(it);
				} else {
					++it;
				}
			}
		}
	};

	Mixer::Mixer(double a_rate) : m_i(std::make_unique<Impl>(a_rate)), m_rate(a_rate) { m_i->BuildReverb(); }
	Mixer::~Mixer() = default;

	void Mixer::AddSample(const std::string& a_inst, int a_midi, std::vector<std::int16_t>&& a_pcm, double a_rate)
	{
		Sample s;
		s.d = std::move(a_pcm);
		s.rate = a_rate;
		float pk = 0;
		for (const auto x : s.d) {
			pk = std::max(pk, std::abs(x / 32768.0f));
		}
		std::size_t on = 0;
		for (std::size_t i = 0; i < s.d.size(); ++i) {
			if (std::abs(s.d[i] / 32768.0f) > pk * .02f) {
				on = i;
				break;
			}
		}
		s.on = static_cast<double>(on > 24 ? on - 24 : 0) / a_rate;  // (the preview's: just before it speaks)
		s.pk = pk > 0 ? pk : 1;
		std::lock_guard lk(m_i->instMtx);
		auto& in = m_i->inst[a_inst];
		in.notes[a_midi] = std::move(s);
		float most = 0;
		for (const auto& [m, n] : in.notes) {
			(void)m;
			most = std::max(most, n.pk);
		}
		in.norm = most > 0 ? 1 / most : 1;
	}

	bool Mixer::Range(const std::string& a_inst, int& a_lo, int& a_hi) const
	{
		std::lock_guard lk(m_i->instMtx);
		const auto      it = m_i->inst.find(a_inst);
		if (it == m_i->inst.end() || it->second.notes.empty()) {
			return false;
		}
		a_lo = it->second.notes.begin()->first, a_hi = it->second.notes.rbegin()->first;
		return true;
	}

	void Mixer::Drop(const std::string& a_inst)
	{
		std::lock_guard lk(m_i->instMtx);
		m_i->inst.erase(a_inst);
	}

	bool Mixer::Has(const std::string& a_inst) const
	{
		std::lock_guard lk(m_i->instMtx);
		const auto      it = m_i->inst.find(a_inst);
		return it != m_i->inst.end() && !it->second.notes.empty();
	}

	int Mixer::NewBus() { return m_i->nextBus++; }

	void Mixer::SetBus(int a_bus, Chan a_chan, double a_level)
	{
		m_i->curBus = a_bus, m_i->curChan = a_chan, m_i->curMix = a_level;
	}

	void Mixer::FadeBus(int a_bus, double a_tc)
	{
		Impl::Cmd c;
		c.k = Impl::Cmd::K::Fade;
		c.bus = a_bus, c.tc = a_tc;
		std::lock_guard lk(m_i->cmdMtx);
		m_i->cmds.push_back(c);
	}

	Handle Mixer::Play(const std::string& a_inst, double a_hz, double a_t, double a_dur, double a_v, const Opts& a_o)
	{
		Impl::Cmd c;
		c.k = Impl::Cmd::K::Play;
		{
			std::lock_guard lk(m_i->instMtx);
			const auto      it = m_i->inst.find(a_inst);
			if (it == m_i->inst.end() || it->second.notes.empty() || a_hz <= 0) {
				return 0;
			}
			const double midi = 69 + 12 * std::log2(a_hz / 440);
			int          best = it->second.notes.begin()->first;
			for (const auto& [m, s] : it->second.notes) {  // the nearest recorded note (the first of two as near)
				(void)s;
				if (std::abs(m - midi) < std::abs(best - midi)) {
					best = m;
				}
			}
			c.smp = &it->second.notes.at(best);
			c.midi = best;
			c.norm = it->second.norm;
		}
		c.id = m_i->nextId++;
		c.bus = m_i->curBus, c.ch = m_i->curChan, c.mix = m_i->curMix;
		c.f = a_hz, c.t = a_t, c.dur = a_dur, c.v = a_v, c.o = a_o;
		std::lock_guard lk(m_i->cmdMtx);
		m_i->cmds.push_back(c);
		return c.id;
	}

	void Mixer::Stop(Handle a_h, double a_at)
	{
		if (!a_h) {
			return;
		}
		Impl::Cmd c;
		c.k = Impl::Cmd::K::Stop;
		c.id = a_h, c.t = a_at;
		std::lock_guard lk(m_i->cmdMtx);
		m_i->cmds.push_back(c);
	}

	void Mixer::Tone(Wave a_w, double a_f, double a_t, double a_dur, double a_vol, double a_wet, double a_f2, double a_dl)
	{
		Impl::Cmd c;
		c.k = Impl::Cmd::K::Tone;
		c.id = m_i->nextId++;
		c.bus = m_i->curBus, c.ch = m_i->curChan, c.mix = m_i->curMix;
		c.w = a_w, c.f = a_f, c.f2 = a_f2, c.t = a_t, c.dur = a_dur, c.v = a_vol;
		c.o.wet = a_wet, c.o.dl = a_dl;
		std::lock_guard lk(m_i->cmdMtx);
		m_i->cmds.push_back(c);
	}

	void Mixer::Noise(double a_t, double a_dur, double a_vol, Filt a_ft, double a_fr, double a_q, double a_wet, double a_dl)
	{
		Impl::Cmd c;
		c.k = Impl::Cmd::K::Noise;
		c.id = m_i->nextId++;
		c.bus = m_i->curBus, c.ch = m_i->curChan, c.mix = m_i->curMix;
		c.t = a_t, c.dur = a_dur, c.v = a_vol, c.ft = a_ft, c.f = a_fr, c.q = a_q;
		c.o.wet = a_wet, c.o.dl = a_dl;
		std::lock_guard lk(m_i->cmdMtx);
		m_i->cmds.push_back(c);
	}

	void Mixer::SetDelay(double a_s)
	{
		Impl::Cmd c;
		c.k = Impl::Cmd::K::Delay;
		c.t = a_s;
		std::lock_guard lk(m_i->cmdMtx);
		m_i->cmds.push_back(c);
	}

	void Mixer::SetVolume(Chan a_chan, double a_v)
	{
		Impl::Cmd c;
		c.k = Impl::Cmd::K::Vol;
		c.ch = a_chan, c.v = std::clamp(a_v, 0.0, 1.0);
		std::lock_guard lk(m_i->cmdMtx);
		m_i->cmds.push_back(c);
	}

	void Mixer::SetPaused(bool a_p) { m_paused = a_p; }

	void Mixer::StopAll()
	{
		Impl::Cmd c;
		c.k = Impl::Cmd::K::StopAll;
		std::lock_guard lk(m_i->cmdMtx);
		m_i->cmds.push_back(c);
	}

	void Mixer::Render(float* a_out, int a_frames)
	{
		auto& I = *m_i;
		std::fill(a_out, a_out + a_frames * 2, 0.0f);
		if (m_paused) {
			return;
		}
		{
			std::vector<Impl::Cmd> cmds;
			{
				std::lock_guard lk(I.cmdMtx);
				cmds.swap(I.cmds);
			}
			for (const auto& c : cmds) {
				I.Apply(c);
			}
		}
		constexpr int B = Convolver::B;
		static thread_local std::vector<float> dry, wet, dly;
		int done = 0;
		while (done < a_frames) {
			// (in stretches that end where the reverb's block does)
			const int n = std::min(a_frames - done, B - I.wetFill);
			dry.assign(static_cast<std::size_t>(n) * 2, 0.0f);
			wet.assign(static_cast<std::size_t>(n) * 2, 0.0f);
			dly.assign(static_cast<std::size_t>(n) * 2, 0.0f);
			I.Mix(dry.data(), wet.data(), dly.data(), n);
			const int    dlen = static_cast<int>(I.dlyBuf[0].size());
			const double dsamp = I.dlyT * m_rate;
			for (int i = 0; i < n; ++i) {
				float o[2];
				for (int c = 0; c < 2; ++c) {
					// the reverb (a block behind, taken from the impulse's silent start)
					I.wetIn[c][I.wetFill + i] = wet[i * 2 + c];
					const float rv = I.wetOut[c][I.wetFill + i] * I.irScale * 0.4f;
					// the echo: its line, low-passed, fed back
					double rp = I.dlyW - dsamp;
					while (rp < 0) {
						rp += dlen;
					}
					const int   r0 = static_cast<int>(rp) % dlen, r1 = (r0 + 1) % dlen;
					const float fr = static_cast<float>(rp - std::floor(rp));
					const float dv = I.dlyBuf[c][r0] + (I.dlyBuf[c][r1] - I.dlyBuf[c][r0]) * fr;
					const float lp = I.dlyLp[c].Run(dv);
					I.dlyBuf[c][I.dlyW] = dly[i * 2 + c] + lp * 0.38f;
					o[c] = (dry[i * 2 + c] + rv + lp * 0.5f) * 0.9f;
				}
				I.dlyW = (I.dlyW + 1) % dlen;
				I.comp.Run(o[0], o[1], m_rate);
				I.lim.Run(o[0], o[1], m_rate);
				a_out[(done + i) * 2] = std::clamp(o[0], -1.0f, 1.0f);
				a_out[(done + i) * 2 + 1] = std::clamp(o[1], -1.0f, 1.0f);
			}
			I.wetFill += n;
			if (I.wetFill == B) {
				for (int c = 0; c < 2; ++c) {
					I.conv[c].Block(I.wetIn[c].data(), I.wetOut[c].data());
				}
				I.wetFill = 0;
			}
			done += n;
		}
		m_now = static_cast<double>(I.clock) / m_rate;
		m_voiceCount = static_cast<int>(I.voices.size());
	}
}
