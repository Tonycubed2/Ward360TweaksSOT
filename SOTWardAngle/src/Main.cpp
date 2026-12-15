// SOTWardAngle - part of Ward 360 Tweaks SOT by tonycubed2
// Copyright (C) 2026 tonycubed2
// SPDX-License-Identifier: GPL-3.0-or-later
// Licensed under the GNU GPL version 3 or later (see licenses/COPYING-GPL-3.0.txt), as required by
// CommonLibSSE-NG, which this plugin links. Source: https://github.com/Tonycubed2/Ward360TweaksSOT

#include "PCH.h"

// SOT Ward Angle, by tonycubed2. Part of Ward 360 Tweaks SOT.
//
// Perfectly Valid Wards (PVW) decides whether a ward blocks a hit by comparing the
// attacker's direction with one global setting (fBlockingAngle). 360 Ward sets that to
// full circle, so every ward blocked from behind - even below the Restoration level the
// Ward 360 Tweaks SOT MCM picks, where the ward is meant to be a front-facing shield.
//
// This plugin makes the angle per actor: while an actor's ward runs one of the patch's
// front-facing ward effects (the ones used below the MCM level), a hit from outside the
// front cone (fFrontAngle, degrees either side of straight ahead) is not blocked.
// At or above the level the 360 effects run and PVW's own setting applies unchanged.
//
// How: in PVW's Mechanics::ShouldApply, the call that measures the attacker's direction
// is redirected here. The real measurement is taken first; for an actor in front-facing
// mode an angle outside the front cone is reported as 1000, which PVW's check rejects.
// The call is found by its exact surrounding bytes; if PVW changes, nothing is patched
// and the log says so.
//
// Log: Documents\My Games\Skyrim Special Edition\SKSE\SOTWardAngle.log

#include <Windows.h>

SKSEPluginInfo(
	.Version = REL::Version{ 7, 0, 0, 0 },
	.Name = "SOTWardAngle"sv,
	.Author = "tonycubed2"sv,
	.StructCompatibility = SKSE::StructCompatibility::Independent,
	.RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary)

namespace
{
	constexpr auto kPatchPlugin = "360WardTweaksSOT.esp"sv;
	constexpr auto kPVWModule = L"PerfectlyValidWards.dll";

	// Front-facing ward effects in 360WardTweaksSOT.esp (used when Restoration < RestorationLevel).
	// The patch comes in two files with the same plugin name; each has its own form IDs.
	// Main file: WardConcSelf0Dup, WardConcSelf25Dup, WardConcSelf50Dup, WardConcSelf75Dup, ShieldConcSelfDUP
	constexpr std::array<RE::FormID, 5> kFrontEffectIDsMain{ 0xD71, 0xD72, 0xD73, 0xD75, 0xD76 };
	// Mysticism file: MAG_WardConcSelf75Dup, 0Dup, 0DualCastDUP, 100DUP, 25Dup, 25DualCastDUP, 75DualCastDUP,
	// 50Dup, 50DualCastDUP, DUPLICATE101, ShieldConcSelfDUPLICATE001
	constexpr std::array<RE::FormID, 11> kFrontEffectIDsMysticism{ 0x803, 0x804, 0x805, 0x806, 0x808, 0x809, 0x80A, 0x80B, 0x80C, 0x80D, 0xD70 };

	using HeadingFn = float (*)(RE::TESObjectREFR*, const RE::NiPoint3&, bool);

	HeadingFn                                g_original = nullptr;
	std::unordered_set<RE::EffectSetting*>   g_frontEffects;
	float                                    g_frontAngle = 90.0f;

	void ReadSettings()
	{
		wchar_t path[MAX_PATH]{};
		GetModuleFileNameW(nullptr, path, MAX_PATH);
		auto ini = std::filesystem::path(path).parent_path() / L"Data" / L"SKSE" / L"Plugins" / L"SOTWardAngle.ini";
		wchar_t value[64]{};
		GetPrivateProfileStringW(L"General", L"fFrontAngle", L"90", value, 64, ini.c_str());
		try {
			g_frontAngle = std::stof(value);
		} catch (...) {
			g_frontAngle = 90.0f;
		}
		g_frontAngle = std::clamp(g_frontAngle, 10.0f, 180.0f);
		SKSE::log::info("Front cone: {} degrees either side of straight ahead", g_frontAngle);
	}

	bool InFrontMode(RE::Actor* a_actor)
	{
		auto* target = a_actor->AsMagicTarget();
		if (!target) {
			return false;
		}
		auto* list = target->GetActiveEffectList();
		if (!list) {
			return false;
		}
		for (auto* effect : *list) {
			if (!effect || effect->flags.any(RE::ActiveEffect::Flag::kInactive)) {
				continue;
			}
			if (g_frontEffects.contains(effect->GetBaseObject())) {
				return true;
			}
		}
		return false;
	}

	float HeadingHook(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_pos, bool a_abs)
	{
		const float heading = g_original(a_ref, a_pos, a_abs);
		if (!a_ref || g_frontEffects.empty()) {
			return heading;
		}
		auto* actor = a_ref->As<RE::Actor>();
		if (!actor || !InFrontMode(actor)) {
			return heading;
		}
		if (std::fabs(heading) > g_frontAngle) {
			return 1000.0f;  // outside the front shield: PVW's angle check (at most 180) fails
		}
		return heading;
	}

	std::optional<std::span<std::uint8_t>> TextSection(HMODULE a_module)
	{
		auto* base = reinterpret_cast<std::uint8_t*>(a_module);
		auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
		auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
		auto* section = IMAGE_FIRST_SECTION(nt);
		for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
			if (std::memcmp(section->Name, ".text", 5) == 0) {
				return std::span<std::uint8_t>(base + section->VirtualAddress, section->Misc.VirtualSize);
			}
		}
		return std::nullopt;
	}

	// call rel32 ; mov eax,[rbx+28h] ; mov rbx,[rsp+98h] ; movd xmm1,eax ; comiss xmm1,xmm0 ; setae al
	constexpr std::array<int, 27> kPattern{
		0xE8, -1, -1, -1, -1,
		0x8B, 0x43, 0x28,
		0x48, 0x8B, 0x9C, 0x24, 0x98, 0x00, 0x00, 0x00,
		0x66, 0x0F, 0x6E, 0xC8,
		0x0F, 0x2F, 0xC8,
		0x0F, 0x93, 0xC0, 0x48
	};

	std::vector<std::uint8_t*> FindPattern(std::span<std::uint8_t> a_text)
	{
		std::vector<std::uint8_t*> hits;
		constexpr std::size_t len = kPattern.size() - 1;  // last entry only checked loosely below
		for (std::size_t i = 0; i + len <= a_text.size(); ++i) {
			bool ok = true;
			for (std::size_t j = 0; j < len; ++j) {
				if (kPattern[j] >= 0 && a_text[i + j] != static_cast<std::uint8_t>(kPattern[j])) {
					ok = false;
					break;
				}
			}
			if (ok) {
				hits.push_back(a_text.data() + i);
			}
		}
		return hits;
	}

	void* AllocNear(std::uintptr_t a_target, std::size_t a_size)
	{
		SYSTEM_INFO info{};
		GetSystemInfo(&info);
		const std::uintptr_t gran = info.dwAllocationGranularity;
		const std::uintptr_t range = 0x7FF00000;
		const std::uintptr_t low = a_target > range ? a_target - range : gran;
		const std::uintptr_t high = a_target + range;
		for (std::uintptr_t addr = (a_target & ~(gran - 1)) - gran; addr > low; addr -= gran) {
			MEMORY_BASIC_INFORMATION mbi{};
			if (VirtualQuery(reinterpret_cast<void*>(addr), &mbi, sizeof(mbi)) && mbi.State == MEM_FREE) {
				if (auto* p = VirtualAlloc(reinterpret_cast<void*>(addr), a_size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) {
					return p;
				}
			}
		}
		for (std::uintptr_t addr = (a_target & ~(gran - 1)) + gran; addr < high; addr += gran) {
			MEMORY_BASIC_INFORMATION mbi{};
			if (VirtualQuery(reinterpret_cast<void*>(addr), &mbi, sizeof(mbi)) && mbi.State == MEM_FREE) {
				if (auto* p = VirtualAlloc(reinterpret_cast<void*>(addr), a_size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) {
					return p;
				}
			}
		}
		return nullptr;
	}

	void InstallPatch()
	{
		auto* pvw = GetModuleHandleW(kPVWModule);
		if (!pvw) {
			SKSE::log::warn("PerfectlyValidWards.dll is not loaded; nothing to do");
			return;
		}
		auto text = TextSection(pvw);
		if (!text) {
			SKSE::log::error("PerfectlyValidWards.dll: no .text section; not patched");
			return;
		}
		auto hits = FindPattern(*text);
		if (hits.size() != 1) {
			SKSE::log::error("PerfectlyValidWards.dll: angle check found {} times (expected 1) - this PVW version is not supported; not patched", hits.size());
			return;
		}
		auto* call = hits.front();
		const auto rel = *reinterpret_cast<std::int32_t*>(call + 1);
		g_original = reinterpret_cast<HeadingFn>(call + 5 + rel);

		auto* stub = static_cast<std::uint8_t*>(AllocNear(reinterpret_cast<std::uintptr_t>(call), 64));
		if (!stub) {
			SKSE::log::error("Could not reserve memory near PerfectlyValidWards.dll; not patched");
			return;
		}
		// mov rax, HeadingHook ; jmp rax
		stub[0] = 0x48;
		stub[1] = 0xB8;
		const auto hookAddr = reinterpret_cast<std::uint64_t>(&HeadingHook);
		std::memcpy(stub + 2, &hookAddr, 8);
		stub[10] = 0xFF;
		stub[11] = 0xE0;
		FlushInstructionCache(GetCurrentProcess(), stub, 12);

		const auto newRel = static_cast<std::int32_t>(reinterpret_cast<std::intptr_t>(stub) - reinterpret_cast<std::intptr_t>(call + 5));
		DWORD old = 0;
		VirtualProtect(call + 1, 4, PAGE_EXECUTE_READWRITE, &old);
		std::memcpy(call + 1, &newRel, 4);
		VirtualProtect(call + 1, 4, old, &old);
		FlushInstructionCache(GetCurrentProcess(), call, 5);

		SKSE::log::info("PerfectlyValidWards.dll angle check redirected (at +0x{:X})",
			static_cast<std::uintptr_t>(call - reinterpret_cast<std::uint8_t*>(pvw)));
	}

	void ResolveEffects()
	{
		auto* data = RE::TESDataHandler::GetSingleton();
		if (!data || !data->LookupModByName(kPatchPlugin)) {
			SKSE::log::warn("{} is not active; front-facing wards will not be limited", kPatchPlugin);
			return;
		}
		// Which file is installed: the main file has 0xD71, the Mysticism file has 0x804 (and no 0xD71).
		const bool mysticism = data->LookupForm<RE::EffectSetting>(0xD71, kPatchPlugin) == nullptr &&
		                       data->LookupForm<RE::EffectSetting>(0x804, kPatchPlugin) != nullptr;
		SKSE::log::info("{} is the {} file", kPatchPlugin, mysticism ? "Mysticism" : "main");
		const std::span<const RE::FormID> ids = mysticism ? std::span<const RE::FormID>(kFrontEffectIDsMysticism) : std::span<const RE::FormID>(kFrontEffectIDsMain);
		for (auto id : ids) {
			if (auto* effect = data->LookupForm<RE::EffectSetting>(id, kPatchPlugin)) {
				g_frontEffects.insert(effect);
				SKSE::log::info("Front-facing effect: {} [{:08X}]", effect->GetFullName(), effect->GetFormID());
			} else {
				SKSE::log::warn("Effect {:03X} not found in {}", id, kPatchPlugin);
			}
		}
	}

	void OnMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		if (a_msg->type == SKSE::MessagingInterface::kDataLoaded) {
			ResolveEffects();
			if (!g_frontEffects.empty()) {
				InstallPatch();
			}
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	spdlog::set_level(spdlog::level::info);
	spdlog::flush_on(spdlog::level::info);
	SKSE::log::info("SOT Ward Angle 7 loading; game runtime {}", REL::Module::get().version().string());
	ReadSettings();
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	return true;
}
