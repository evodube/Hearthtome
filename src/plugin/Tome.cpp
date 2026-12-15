// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
//
// The patch on the game's book reading is the one Don't Eat Spell Tomes makes (Exit-9B, MIT licence,
// github.com/Exit-9B/Dont-Eat-Spell-Tomes): at the point where TESObjectBOOK's reading (SE 17439, AE 17842) teaches a
// spell tome's spell and takes the book, a call to us, and on past it with the book kept.
#include "Tome.h"
#include "Config.h"
#include "Rite.h"

#include <xbyak/xbyak.h>

namespace Tome
{
	namespace
	{
		bool g_installed = false;

		void OnRead(RE::TESObjectBOOK* a_book, RE::SpellItem* a_spell)
		{
			Read r;
			r.book = a_book;
			r.spell = a_spell ? a_spell : (a_book ? a_book->GetSpell() : nullptr);
			// a container's menu open on the container (not the player's side): read from the chest
			const auto ui = RE::UI::GetSingleton();
			if (ui && ui->IsMenuOpen(RE::ContainerMenu::MENU_NAME)) {
				if (const auto menu = ui->GetMenu<RE::ContainerMenu>(); menu && menu->uiMovie) {
					RE::GFxValue viewing;
					menu->uiMovie->Invoke("Menu_mc.isViewingContainer", &viewing, nullptr, 0);
					if (viewing.IsBool() && viewing.GetBool()) {
						RE::TESObjectREFRPtr refr;
						RE::LookupReferenceByHandle(RE::ContainerMenu::GetTargetRefHandle(), refr);
						if (refr) {
							r.container = refr->GetHandle();
						}
					}
				}
			} else if (!(ui && ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME))) {
				// read lying in the world: the book under the crosshair
				if (auto* pick = RE::CrosshairPickData::GetSingleton()) {
					const auto h = pick->GetActiveTarget();
					if (auto ref = h.get(); ref && ref->GetBaseObject() == a_book) {
						r.world = h;
					}
				}
			}
			spdlog::info("Read the spell tome {} ({}){}", a_book ? a_book->GetName() : "?", r.spell ? r.spell->GetName() : "no spell",
				r.container ? " from a container" : r.world ? " lying in the world" : "");
			SKSE::GetTaskInterface()->AddTask([r] { Rite::Offer(r); });
		}

		struct Patch : Xbyak::CodeGenerator
		{
			Patch(std::uintptr_t a_func, bool a_ae)
			{
				Xbyak::Label start;
				L(start);
				mov(rcx, a_ae ? r15 : rdi);  // the book
				mov(rax, a_func);
				call(rax);
				mov(rsi, 0);  // (the book isn't taken)
				jmp(start.getAddress() + (a_ae ? 0x72 : 0x70));
			}
		};
	}

	bool Install()
	{
		const bool           ae = REL::Module::IsAE();
		const std::uintptr_t at = REL::Relocation<std::uintptr_t>{ RELOCATION_ID(17439, 17842) }.address() + (ae ? 0x11D : 0xE8);
		// the instructions there as expected: mov rcx, [rip+x]; call x (another version, or another mod's patch, otherwise)
		const auto* p = reinterpret_cast<const std::uint8_t*>(at);
		if (!(p[0] == 0x48 && p[1] == 0x8B && p[2] == 0x0D && p[7] == 0xE8)) {
			spdlog::critical("Spell tomes: the game's book reading isn't as expected at {:X} ({:02X} {:02X} {:02X} .. {:02X}) - is Don't Eat Spell Tomes or "
							 "another spell-learning mod installed? Spell tomes stay the game's own",
				at, p[0], p[1], p[2], p[7]);
			return false;
		}
		Patch patch{ reinterpret_cast<std::uintptr_t>(&OnRead), ae };
		patch.ready();
		if (patch.getSize() > 0x56) {
			spdlog::critical("Spell tomes: the patch is too big ({} bytes) - spell tomes stay the game's own", patch.getSize());
			return false;
		}
		REL::safe_fill(at, REL::NOP, 0x56);
		REL::safe_write(at, patch.getCode(), patch.getSize());
		g_installed = true;
		spdlog::info("Spell tomes: reading one offers its rite (patched at {:X})", at);
		return true;
	}

	bool Installed() { return g_installed; }

	void UseUp(const Read& a_r)
	{
		if (!a_r.book) {
			return;
		}
		if (auto ref = a_r.world.get(); ref && ref->GetBaseObject() == a_r.book && !ref->IsDisabled()) {
			ref->Disable();
			ref->SetDelete(true);
			spdlog::info("The tome lying in the world is used up");
			return;
		}
		auto take = [&](RE::TESObjectREFR* a_from) {
			if (!a_from) {
				return false;
			}
			const auto counts = a_from->GetInventoryCounts([&](RE::TESBoundObject& o) { return &o == a_r.book; });
			const auto it = counts.find(a_r.book);
			if (it == counts.end() || it->second <= 0) {
				return false;
			}
			a_from->RemoveItem(a_r.book, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			return true;
		};
		if (auto c = a_r.container.get(); c && take(c.get())) {
			spdlog::info("The tome in the container is used up");
			RefreshMenus();
			return;
		}
		if (take(RE::PlayerCharacter::GetSingleton())) {
			spdlog::info("The tome in the pack is used up");
			RefreshMenus();
			return;
		}
		spdlog::warn("The tome {} wasn't found to use up (it was moved)", a_r.book->GetName());
	}

	void RefreshMenus()
	{
		SKSE::GetTaskInterface()->AddUITask([] {
			auto* ui = RE::UI::GetSingleton();
			if (!ui) {
				return;
			}
			if (const auto inv = ui->GetMenu<RE::InventoryMenu>()) {
				inv->RefreshItemList();
			}
			if (const auto con = ui->GetMenu<RE::ContainerMenu>()) {
				if (auto* list = con->GetRuntimeData().itemList) {
					list->Update();
				}
			}
		});
	}

	void TeachAsGame(const Read& a_r)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || !a_r.spell) {
			return;
		}
		if (!pc->HasSpell(a_r.spell)) {
			pc->AddSpell(a_r.spell);
		}
		UseUp(a_r);
	}
}
