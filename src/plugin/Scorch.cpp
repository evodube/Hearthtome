// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Scorch.h"

namespace Scorch
{
	namespace
	{
		constexpr std::uint32_t kId = 'HTOM', kRecord = 'SCOR', kVersion = 1;
		constexpr double        kDays = 1.0;  // the wait

		std::mutex                                 g_mtx;
		std::unordered_map<RE::FormID, float>      g_at;  // each scorched tome: the game's days passed when it was

		double DaysNow()
		{
			auto* cal = RE::Calendar::GetSingleton();
			return cal ? cal->GetDaysPassed() : 0.0;
		}

		void OnSave(SKSE::SerializationInterface* a_intfc)
		{
			std::lock_guard lk(g_mtx);
			const double now = DaysNow();
			std::vector<std::pair<RE::FormID, float>> keep;
			for (const auto& [id, at] : g_at) {
				if (now - at < kDays) {
					keep.emplace_back(id, at);
				}
			}
			if (!a_intfc->OpenRecord(kRecord, kVersion)) {
				spdlog::error("Couldn't write the scorched tomes to the co-save");
				return;
			}
			const auto n = static_cast<std::uint32_t>(keep.size());
			a_intfc->WriteRecordData(&n, sizeof(n));
			for (const auto& [id, at] : keep) {
				a_intfc->WriteRecordData(&id, sizeof(id));
				a_intfc->WriteRecordData(&at, sizeof(at));
			}
		}

		void OnLoad(SKSE::SerializationInterface* a_intfc)
		{
			std::lock_guard lk(g_mtx);
			g_at.clear();
			std::uint32_t type = 0, version = 0, length = 0;
			while (a_intfc->GetNextRecordInfo(type, version, length)) {
				if (type != kRecord || version != kVersion) {
					continue;
				}
				std::uint32_t n = 0;
				a_intfc->ReadRecordData(&n, sizeof(n));
				for (std::uint32_t i = 0; i < n; ++i) {
					RE::FormID id = 0, now = 0;
					float      at = 0;
					a_intfc->ReadRecordData(&id, sizeof(id));
					a_intfc->ReadRecordData(&at, sizeof(at));
					if (a_intfc->ResolveFormID(id, now)) {  // (a mod's load order can have changed)
						g_at[now] = at;
					}
				}
			}
			if (!g_at.empty()) {
				spdlog::info("{} scorched tome{} waiting", g_at.size(), g_at.size() == 1 ? "" : "s");
			}
		}

		void OnRevert(SKSE::SerializationInterface*)
		{
			std::lock_guard lk(g_mtx);
			g_at.clear();
		}
	}

	void Install()
	{
		auto* s = SKSE::GetSerializationInterface();
		if (!s) {
			spdlog::error("No SKSE co-save: scorched tomes won't be remembered across saves");
			return;
		}
		s->SetUniqueID(kId);
		s->SetSaveCallback(OnSave);
		s->SetLoadCallback(OnLoad);
		s->SetRevertCallback(OnRevert);
	}

	void Mark(RE::FormID a_book)
	{
		std::lock_guard lk(g_mtx);
		g_at[a_book] = static_cast<float>(DaysNow());
	}

	double HoursLeft(RE::FormID a_book)
	{
		std::lock_guard lk(g_mtx);
		const auto      it = g_at.find(a_book);
		if (it == g_at.end()) {
			return 0.0;
		}
		const double left = (kDays - (DaysNow() - it->second)) * 24.0;
		if (left <= 0.0) {
			g_at.erase(it);
			return 0.0;
		}
		return left;
	}
}
