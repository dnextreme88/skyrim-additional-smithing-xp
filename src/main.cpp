// Additional Smithing XP
//
// Configurable Smithing XP for tanning, smelting and mining, plus the Smithing
// bar at tanning racks and smelters.

#include "pch.h"

namespace
{
	constexpr RE::FormID kPlayerID = 0x14;

	// ------------------------------------------------------------------------
	// SETTINGS
	// ------------------------------------------------------------------------
	namespace Settings
	{
		REX::TIniSetting<std::int32_t> TanningRackXP{ "XP", "iTanningRack", 25 };
		REX::TIniSetting<std::int32_t> SmelterXP{ "XP", "iSmelter", 25 };
		REX::TIniSetting<std::int32_t> MiningXP{ "XP", "iMining", 25 };

		REX::TIniSetting<bool> ShowSkillBar{ "Display", "bSkillBar", true };
		REX::TIniSetting<bool> ShowMessages{ "Display", "bMessages", false };
		REX::TIniSetting<bool> ShowProgress{ "Display", "bNextProgress", false };

		void Load()
		{
			auto* store = REX::FIniSettingStore::GetSingleton();
			store->Init(
				"Data/MCM/Config/AdditionalSmithingXP/settings.ini",
				"Data/MCM/Settings/AdditionalSmithingXP.ini");
			store->Load();

			SKSE::log::info("Settings: tanning={} smelter={} mining={} bar={} messages={} progress={}",
				TanningRackXP.GetValue(), SmelterXP.GetValue(), MiningXP.GetValue(),
				ShowSkillBar.GetValue(), ShowMessages.GetValue(), ShowProgress.GetValue());
		}
	}

	// ------------------------------------------------------------------------
	// SMITHING SKILL
	// ------------------------------------------------------------------------
	struct Smithing
	{
		float level{ 0.0f };
		float xp{ 0.0f };
		float needed{ 0.0f }; // XP needed for the next level
	};

	std::optional<Smithing> GetSmithing()
	{
		using Skill = RE::PlayerCharacter::PlayerSkills::Data::Skill;

		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* skills = player ? player->GetInfoRuntimeData().skills : nullptr;
		if (!skills || !skills->data) {
			return std::nullopt;
		}
		const auto& data = skills->data->skills[Skill::kSmithing];
		return Smithing{ data.level, data.xp, data.levelThreshold };
	}

	void GiveSmithingXP(std::int32_t a_amount)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (player && a_amount > 0) {
			player->AddSkillExperience(RE::ActorValue::kSmithing, static_cast<float>(a_amount));
		}
	}

	// ------------------------------------------------------------------------
	// XP BONUSES
	// ------------------------------------------------------------------------
	// Standing stones, resting and so on give a perk that multiplies skill XP. The
	// game applies them on top of the amounts from the settings

	// What the player knows the bonus as, eg. the ability of a standing stone
	std::string GetBonusName(RE::PlayerCharacter* a_player, const RE::BGSPerk* a_perk)
	{
		using Result = RE::BSContainer::ForEachResult;
		using Flag = RE::ActiveEffect::Flag;

		std::string name;
		a_player->AsMagicTarget()->VisitActiveEffects([&](RE::ActiveEffect* a_effect) {
			const auto* base = a_effect ? a_effect->GetBaseObject() : nullptr;
			if (!base || base->data.perk != a_perk || a_effect->flags.any(Flag::kInactive, Flag::kDispelled)) {
				return Result::kContinue;
			}
			name = a_effect->spell ? a_effect->spell->GetName() : "";
			if (name.empty()) {
				name = base->GetName();
			}
			return name.empty() ? Result::kContinue : Result::kStop;
		});
		if (name.empty()) {
			name = a_perk->GetName();
		}
		return name.empty() ? std::format("Perk {:08X}", a_perk->GetFormID()) : name;
	}

	class BonusVisitor : public RE::PerkEntryVisitor
	{
	public:
		explicit BonusVisitor(RE::PlayerCharacter* a_player) :
			_player(a_player)
		{}

		RE::BSContainer::ForEachResult Visit(RE::BGSPerkEntry* a_entry) override
		{
			if (a_entry && a_entry->GetType() == RE::PERK_ENTRY_TYPE::kEntryPoint) {
				Add(static_cast<const RE::BGSEntryPointPerkEntry*>(a_entry));
			}
			return RE::BSContainer::ForEachResult::kContinue;
		}

		std::string text; // eg. "The Lover Stone (x1.15), Well Rested (x1.10)"

	private:
		void Add(const RE::BGSEntryPointPerkEntry* a_entry)
		{
			using Function = RE::BGSEntryPointPerkEntry::Function;
			using DataType = RE::BGSEntryPointFunctionData::ENTRY_POINT_FUNCTION_DATA;

			const auto* data = a_entry->functionData;
			if (!a_entry->perk || !data || data->GetType() != DataType::kOneValue ||
				a_entry->entryData.function != Function::kMultiplyValue) {
				return;
			}
			const auto multiplier = static_cast<const RE::BGSEntryPointFunctionDataOneValue*>(data)->data;
			if (multiplier == 1.0f) {
				return;
			}
			for (const auto& condition : a_entry->conditions) {
				if (condition && !condition.IsTrue(_player, _player)) {
					return; // eg. a bonus for another skill
				}
			}
			text += std::format("{}{} (x{:.2f})", text.empty() ? "" : ", ", GetBonusName(_player, a_entry->perk), multiplier);
		}

		RE::PlayerCharacter* _player;
	};

	// Lists the bonuses that count for Smithing, if there are any
	void LogBonuses()
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return;
		}

		// Bonuses check which skill is being raised, which the game only sets while it
		// gives XP. Set it to Smithing for the check, then put it back
		auto&      data = player->GetPlayerRuntimeData();
		const auto oldSkill = std::exchange(data.advanceSkill, RE::ActorValue::kSmithing);
		const auto oldAction = std::exchange(data.advanceAction, 0u);

		BonusVisitor visitor{ player };
		player->ForEachPerkEntry(RE::BGSEntryPoint::ENTRY_POINT::kModSkillUse, visitor);

		data.advanceSkill = oldSkill;
		data.advanceAction = oldAction;

		if (!visitor.text.empty()) {
			SKSE::log::info("XP bonuses: {}", visitor.text);
		}
	}

	// Tells the player what they gained since a_before
	void ShowGain(std::string_view a_label, const Smithing& a_before)
	{
		const auto now = GetSmithing();
		if (!now) {
			return;
		}

		// UI messages
		std::string message;
		if (now->level > a_before.level) {
			message = std::format("{}: Smithing is now {:.0f}", a_label, now->level);
		} else if (now->xp > a_before.xp) {
			message = std::format("{}: +{:.2f} Smithing XP", a_label, now->xp - a_before.xp);
		} else {
			return; // Nothing earned
		}
		// Appended on the end if Show Level Progress is true
		if (Settings::ShowProgress.GetValue() && now->needed > 0.0f) {
			message += std::format(" ({:.0f}% to next level)", now->xp / now->needed * 100.0f);
		}

		SKSE::log::info("{}", message);
		LogBonuses();

		// Show the message on the upper-left screen
		if (Settings::ShowMessages.GetValue()) {
			RE::SendHUDMessage::ShowHUDMessage(message.c_str());
		}
	}

	// ------------------------------------------------------------------------
	// SMELTERS AND TANNING RACKS
	// ------------------------------------------------------------------------
	struct Bench
	{
		std::string_view                      keyword; // Keyword on the furniture record
		std::string_view                      label;   // Text shown on screen
		const REX::TIniSetting<std::int32_t>* xp;      // XP per craft
	};

	const std::array kBenches{
		Bench{ "CraftingTanningRack", "Tanning", &Settings::TanningRackXP },
		Bench{ "CraftingSmelter", "Smelting", &Settings::SmelterXP },
	};

	const Bench* FindBench(const RE::TESFurniture* a_furniture)
	{
		if (a_furniture) {
			for (const auto& bench : kBenches) {
				if (a_furniture->HasKeywordString(bench.keyword)) {
					return &bench;
				}
			}
		}
		return nullptr;
	}

	const Bench* GetCurrentBench()
	{
		auto*      player = RE::PlayerCharacter::GetSingleton();
		const auto ref = player ? player->GetOccupiedFurniture().get() : nullptr;
		auto*      base = ref ? ref->GetBaseObject() : nullptr;
		return FindBench(base ? base->As<RE::TESFurniture>() : nullptr);
	}

	std::vector<RE::TESFurniture*> benchRecords;

	void CollectBenches()
	{
		if (auto* data = RE::TESDataHandler::GetSingleton()) {
			for (auto* furniture : data->GetFormArray<RE::TESFurniture>()) {
				if (FindBench(furniture)) {
					benchRecords.push_back(furniture);
				}
			}
		}
		SKSE::log::info("Found {} tanning racks and smelters", benchRecords.size());
	}

	// The bench whose menu is open right now (or null)
	const Bench* activeBench = nullptr;

	// Smithing bar (eg. Smithing 90 [---] 91, where `[---]` is the progress of your
	// player shown on the lower-right screen
	//
	// Each time that spot is drawn, the game checks which skill the bench uses. With a
	// skill it draws the bar, without one it draws your weight, health and gold
	bool benchesLinked = false;

	void LinkBenches()
	{
		benchesLinked = Settings::ShowSkillBar.GetValue();
		const auto skill = benchesLinked ? RE::ActorValue::kSmithing : RE::ActorValue::kNone;
		for (auto* furniture : benchRecords) {
			furniture->workBenchData.usesSkill = skill;
		}
	}

	// A linked bench also makes the game give its own XP for each craft, through
	// PlayerCharacter::UseSkill. Swap in the amount from the settings. The game then
	// applies XP bonuses to it.
	struct CraftXP
	{
		static void UseSkill(RE::PlayerCharacter* a_player, RE::ActorValue a_skill, float a_points,
			RE::TESForm* a_object, RE::SKILL_ACTION a_action)
		{
			if (activeBench && a_skill == RE::ActorValue::kSmithing) {
				const auto points = static_cast<float>(activeBench->xp->GetValue());
				if (points <= 0.0f) {
					return;
				}
				a_points = points;
			}
			original(a_player, a_skill, a_points, a_object, a_action);
		}

		static void Install()
		{
			REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_PlayerCharacter[0] };
			original = vtable.write_vfunc(0xF7, UseSkill);  // F7 = UseSkill in PlayerCharacter.h
		}

		static inline REL::Relocation<decltype(UseSkill)> original;
	};

	// ------------------------------------------------------------------------
	// MINING
	// ------------------------------------------------------------------------
	// Every ore vein runs the game's MineOreScript, and its "Ore" property says
	// which ore it gives. Geode veins have no ore set, their soul gems come from the
	// script's separate gem list. Give XP when the ore or soul gem lands to the inventory
	//
	// Returns nothing if a_ref is not a vein, or 0 for a vein with no ore set
	std::optional<RE::FormID> GetVeinOre(RE::TESObjectREFR* a_ref)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
		if (!a_ref || !policy) {
			return std::nullopt;
		}
		const auto handle = policy->GetHandleForObject(a_ref->GetFormType(), a_ref);

		RE::BSTSmartPointer<RE::BSScript::Object> script;
		if (!vm->FindBoundObject(handle, "MineOreScript", script) || !script) {
			return std::nullopt;
		}
		const auto* property = script->GetProperty("Ore");
		const auto* ore = property && property->IsObject() ? property->Unpack<RE::TESObjectMISC*>() : nullptr;
		return ore ? ore->GetFormID() : 0;
	}

	class Mining
	{
	public:
		// Called on every swing, so the time limit only has to cover script lag
		static void OnStrike(RE::TESObjectREFR* a_target)
		{
			if (const auto ore = GetVeinOre(a_target)) {
				lastOre = *ore;
				lastStrike = std::chrono::steady_clock::now();
			}
		}

		static void OnItemAdded(RE::FormID a_item, std::int32_t a_count)
		{
			using namespace std::chrono_literals;
			if (!lastOre || std::chrono::steady_clock::now() - lastStrike > 10s) {
				return;
			}
			const auto* item = RE::TESForm::LookupByID(a_item);
			if (a_item != *lastOre && !(item && item->Is(RE::FormType::SoulGem))) {
				return;
			}
			if (const auto before = GetSmithing()) {
				GiveSmithingXP(Settings::MiningXP.GetValue() * a_count);
				ShowGain("Mining", *before);
			}
		}

	private:
		static inline std::optional<RE::FormID>             lastOre; // Empty until a vein is struck
		static inline std::chrono::steady_clock::time_point lastStrike{};
	};

	// ------------------------------------------------------------------------
	// GAME EVENTS
	// ------------------------------------------------------------------------
	class EventWatcher :
		public RE::BSTEventSink<RE::MenuOpenCloseEvent>,
		public RE::BSTEventSink<RE::TESContainerChangedEvent>,
		public RE::BSTEventSink<RE::TESActivateEvent>,
		public RE::BSTEventSink<RE::TESHitEvent>
	{
	public:
		static void Register()
		{
			static EventWatcher watcher;
			if (auto* ui = RE::UI::GetSingleton()) {
				ui->AddEventSink<RE::MenuOpenCloseEvent>(&watcher);
			}
			if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) {
				events->AddEventSink<RE::TESContainerChangedEvent>(&watcher);
				events->AddEventSink<RE::TESActivateEvent>(&watcher);
				events->AddEventSink<RE::TESHitEvent>(&watcher);
			}
		}

	private:
		using Control = RE::BSEventNotifyControl;

		// A menu opened or closed.
		Control ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
		{
			if (!a_event) {
				return Control::kContinue;
			}
			if (a_event->menuName == RE::CraftingMenu::MENU_NAME) {
				if (a_event->opening) {
					_before = GetSmithing();
					activeBench = GetCurrentBench();
				} else if (const auto* bench = std::exchange(activeBench, nullptr); bench && _before) {
					ShowGain(bench->label, *_before);
				}
			} else if (a_event->menuName == RE::JournalMenu::MENU_NAME && !a_event->opening) {
				// The MCM lives inside the journal (Esc) menu, so pick up changes when it closes
				Settings::Load();
				LinkBenches();
			}
			return Control::kContinue;
		}

		// An item moved. Crafted and mined items come from nowhere (no old
		// container)
		Control ProcessEvent(const RE::TESContainerChangedEvent* a_event, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
		{
			if (!a_event || a_event->newContainer != kPlayerID || a_event->oldContainer != 0 ||
				a_event->reference || a_event->itemCount <= 0) {
				return Control::kContinue;
			}
			if (activeBench) {
				if (!benchesLinked) {  // Linked benches get their XP in CraftXP
					GiveSmithingXP(activeBench->xp->GetValue());
				}
			} else {
				// Scripts can add items from other threads, so continue on the main one
				SKSE::GetTaskInterface()->AddTask([item = a_event->baseObj, count = a_event->itemCount] {
					Mining::OnItemAdded(item, count);
				});
			}
			return Control::kContinue;
		}

		// Mining from the mining spot
		Control ProcessEvent(const RE::TESActivateEvent* a_event, RE::BSTEventSource<RE::TESActivateEvent>*) override
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (a_event && player && a_event->actionRef && a_event->objectActivated) {
				const auto* by = a_event->actionRef.get();
				if (by == player || by == player->GetOccupiedFurniture().get().get()) {
					Mining::OnStrike(a_event->objectActivated.get());
				}
			}
			return Control::kContinue;
		}

		// Mining by hitting the vein with an equipped pickaxe
		Control ProcessEvent(const RE::TESHitEvent* a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
		{
			if (a_event && a_event->cause && a_event->target && a_event->cause->IsPlayerRef()) {
				Mining::OnStrike(a_event->target.get());
			}
			return Control::kContinue;
		}

		std::optional<Smithing> _before; // Smithing when the menu opened
	};

	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		// kDataLoaded = every plugin's records are loaded, main menu is about to show
		if (a_message->type == SKSE::MessagingInterface::kDataLoaded) {
			Settings::Load();
			CollectBenches();
			LinkBenches();
			CraftXP::Install();
			EventWatcher::Register();
		}
	}
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	return SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
}
