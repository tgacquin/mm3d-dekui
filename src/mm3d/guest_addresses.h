// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>

namespace MM3D::GuestAddress {

// Names ending in Pointer refer to slots holding guest addresses.
inline constexpr std::uint32_t ScreenContext = 0x72f5bc;
inline constexpr std::uint32_t UiContextPointer = ScreenContext + 0x4;
inline constexpr std::uint32_t CurrentPagePointer = ScreenContext + 0x8;
inline constexpr std::uint32_t NextPagePointer = ScreenContext + 0xc;
inline constexpr std::uint32_t GameplayPagePointer = 0x656b04;
inline constexpr std::uint32_t GearPagePointer = 0x656b0c;
inline constexpr std::uint32_t ItemsPagePointer = 0x656b10;
inline constexpr std::uint32_t MapPagePointer = 0x656b14;
inline constexpr std::uint32_t MasksPagePointer = 0x656b18;
inline constexpr std::uint32_t MessageManager = 0x6b36f8;
inline constexpr std::uint32_t MessageWindowPointer = MessageManager + 0x2c;
inline constexpr std::uint32_t GraphicsManagerPointer = 0x66889c;
inline constexpr std::uint32_t HeldButtons = 0x72a008;

// Camera settings and map state.
inline constexpr std::uint32_t ViewPointer = 0x656b5c;
inline constexpr std::uint32_t CameraSettingsTable = 0x667894;
inline constexpr std::uint32_t SettingsBase = 0x7781d8;
// The low byte controls motion input. The high byte selects the map mode.
inline constexpr std::uint32_t MotionAndMapMode = SettingsBase + 0x520;
inline constexpr std::uint32_t AimInversion = SettingsBase + 0x524;
inline constexpr std::uint32_t MinimapState = 0x6890f4;
inline constexpr std::uint32_t MinimapRoom = MinimapState + 0x54;
inline constexpr std::uint32_t MinimapRadar = 0x727970 + 0x828;
inline constexpr std::uint32_t MinimapMarkerStyle = 0x727970 + 0x834;

inline constexpr std::uint32_t NotebookSchedule = 0x72f060;

// Fields in the active save. Offsets are in bytes.
inline constexpr std::uint32_t ActiveSave = 0x7751d8;
inline constexpr std::uint32_t Day = ActiveSave + 0x14;
inline constexpr std::uint32_t PendingRupees = ActiveSave + 0x24;
inline constexpr std::uint32_t EventFlags = ActiveSave + 0x2c;
inline constexpr std::uint32_t HealthCapacity = ActiveSave + 0x13a;
inline constexpr std::uint32_t Health = ActiveSave + 0x13c;
inline constexpr std::uint32_t MagicFill = ActiveSave + 0x13f;
inline constexpr std::uint32_t Rupees = ActiveSave + 0x140;
inline constexpr std::uint32_t MagicAcquired = ActiveSave + 0x146;
inline constexpr std::uint32_t WoodfallFairyReward = ActiveSave + 0x147;
inline constexpr std::uint32_t EnhancedDefense = ActiveSave + 0x148;
inline constexpr std::uint32_t SoaringDestination = ActiveSave + 0x14a;
inline constexpr std::uint32_t OwlStatueFlags = ActiveSave + 0x14c;
inline constexpr std::uint32_t EquippedItems = ActiveSave + 0x150;
inline constexpr std::uint32_t Sword = ActiveSave + 0x17a;
inline constexpr std::uint32_t InventoryItems = ActiveSave + 0x17c;
inline constexpr std::uint32_t Bottles = ActiveSave + 0x1ac;
inline constexpr std::uint32_t EquipmentUpgrades = ActiveSave + 0x1f4;
inline constexpr std::uint32_t QuestFlags = ActiveSave + 0x1f8;
inline constexpr std::uint32_t DungeonItems = ActiveSave + 0x1fc;
inline constexpr std::uint32_t SmallKeyCounts = ActiveSave + 0x206;
inline constexpr std::uint32_t FairyCounts = ActiveSave + 0x210;
inline constexpr std::uint32_t KoumeRecordWord = ActiveSave + 0x123c;
inline constexpr std::uint32_t KoumeRecord = KoumeRecordWord + 2; // Upper halfword
inline constexpr std::uint32_t WeekEventFlags = ActiveSave + 0x1250;
inline constexpr std::uint32_t NotebookEvents = ActiveSave + 0x18ac;
inline constexpr std::uint32_t NotebookPeople = ActiveSave + 0x19cc;
inline constexpr std::uint32_t KoumeTargetHits = ActiveSave + 0x3698;
inline constexpr std::uint32_t KoumeWrongHits = KoumeTargetHits + 2;

} // namespace MM3D::GuestAddress
