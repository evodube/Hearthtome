// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Inspire.h"

namespace Inspire
{
	namespace
	{
		RE::MagicItem* g_item = nullptr;

		// a single-effect, fire-and-forget, on-yourself item that fortifies Magicka's regeneration for a while
		bool Fits(RE::MagicItem* a_item)
		{
			if (!a_item || a_item->effects.size() != 1 || !a_item->effects[0] || !a_item->effects[0]->baseEffect) {
				return false;
			}
			const auto* e = a_item->effects[0];
			const auto* m = e->baseEffect;
			return (m->data.primaryAV == RE::ActorValue::kMagickaRate || m->data.primaryAV == RE::ActorValue::kMagickaRateMult) &&
			       (m->HasArchetype(RE::EffectSetting::Archetype::kValueModifier) || m->HasArchetype(RE::EffectSetting::Archetype::kPeakValueModifier)) &&
			       m->data.castingType == RE::MagicSystem::CastingType::kFireAndForget && m->data.delivery == RE::MagicSystem::Delivery::kSelf &&
			       !m->IsDetrimental() && e->effectItem.duration > 0;
		}
		bool FromSkyrim(const RE::TESForm* a_form)
		{
			const auto* f = a_form->GetFile(0);
			return f && _stricmp(f->GetFilename().data(), "Skyrim.esm") == 0;
		}

		void Fix(RE::FormID a_item, float a_magnitude, float a_seconds, int a_tries)
		{
			auto* pc = RE::PlayerCharacter::GetSingleton();
			auto* mt = pc ? pc->AsMagicTarget() : nullptr;
			auto* list = mt ? mt->GetActiveEffectList() : nullptr;
			if (list) {
				for (auto* ae : *list) {
					if (ae && ae->spell && ae->spell->GetFormID() == a_item && ae->elapsedSeconds < 5.0f) {
						ae->duration = a_seconds;
						ae->magnitude = a_magnitude;
						spdlog::info("Inspired: Magicka regeneration +{:.0f}% for {:.0f} s", a_magnitude, a_seconds);
						return;
					}
				}
			}
			if (a_tries > 0) {  // (the cast takes a frame or two to land)
				SKSE::GetTaskInterface()->AddTask([=] { Fix(a_item, a_magnitude, a_seconds, a_tries - 1); });
			} else {
				spdlog::warn("Inspired was cast but its effect wasn't found to set its length");
			}
		}
	}

	void Find()
	{
		g_item = nullptr;
		auto* dh = RE::TESDataHandler::GetSingleton();
		if (!dh) {
			return;
		}
		// a potion first (the game's own Fortify Magicka Regen), else a spell or scroll; Skyrim.esm's before a mod's
		for (const bool vanilla : { true, false }) {
			for (auto* a : dh->GetFormArray<RE::AlchemyItem>()) {
				if (a && !a->IsFood() && !a->IsPoison() && (!vanilla || FromSkyrim(a)) && Fits(a)) {
					g_item = a;
					break;
				}
			}
			if (!g_item) {
				for (auto* s : dh->GetFormArray<RE::SpellItem>()) {
					if (s && (!vanilla || FromSkyrim(s)) && Fits(s)) {
						g_item = s;
						break;
					}
				}
			}
			if (g_item) {
				break;
			}
		}
		if (g_item) {
			spdlog::info("Inspired uses {} ({:08X})", g_item->GetName(), g_item->GetFormID());
		} else {
			spdlog::warn("No Fortify Magicka Regen effect found: Inspired is off");
		}
	}

	bool Available() { return g_item != nullptr; }

	void Give(int a_percent, float a_gameHours)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!g_item || !pc || a_percent <= 0 || a_gameHours <= 0) {
			return;
		}
		auto* caster = pc->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant);
		if (!caster) {
			return;
		}
		const auto  id = g_item->GetFormID();
		// an effect counts real seconds (waiting and sleeping run it down as the game's time passes): the game's hours
		// turned into them by the time scale (20 by default: a game hour is three real minutes, a day 72)
		auto*       cal = RE::Calendar::GetSingleton();
		const float scale = cal && cal->GetTimescale() > 0.0f ? cal->GetTimescale() : 20.0f;
		const float mag = static_cast<float>(a_percent), secs = a_gameHours * 3600.0f / scale;
		caster->CastSpellImmediate(g_item, true, pc, 1.0f, false, mag, pc);
		Fix(id, mag, secs, 20);
	}
}
