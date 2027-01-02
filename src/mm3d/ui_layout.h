// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>

namespace MM3D {

// All offsets are bytes in the emulated 3DS address space. A UI context owns
// the game pointer. A message window can outlive the game that opened it.
namespace UiField {
constexpr int Game = 0x16c;
} // namespace UiField

namespace MessageField {
constexpr int TextGeometry = 0x364;
constexpr int Phase = 0x3dc;
constexpr int Id = 0x3f4; // Some hooks need the full word, others only the low half.
constexpr int PageIndex = 0x404;
constexpr int SelectedRow = 0x430;
constexpr int Game = 0x444;
} // namespace MessageField

// Layouts embed their root pane. Children are pointers to separate panes.
// The two rows of the world transform map a local point (x, y) to
// (XX*x + XY*y + TranslateX, YX*x + YY*y + TranslateY).
namespace PaneField {
constexpr int RootOffset = 8;
constexpr int Name = 0x10;
constexpr int Children = 0x14;
constexpr int ChildCount = 0x18;
constexpr int ChildLayout = 0x20;
constexpr int ChildGroup = 0x24; // 0xffff when the pane has no attached group
constexpr int Geometry = 0x28;
constexpr int LocalX = 0x3c;
constexpr int LocalY = 0x40;
constexpr int Flags = 0xd4;
constexpr int XX = 0xe0;
constexpr int XY = 0xe4;
constexpr int TranslateX = 0xec;
constexpr int YX = 0xf0;
constexpr int YY = 0xf4;
constexpr int TranslateY = 0xfc;
constexpr int UvTransform = 0x110;
constexpr int UvSecondRow = UvTransform + 3 * 4;
constexpr int Red = 0x128;
constexpr int Green = 0x12c;
constexpr int Blue = 0x130;
constexpr int Alpha = 0x134;
constexpr int Size = 0x140;

constexpr std::uint32_t Visible = 1u; // Bit in Flags
static_assert(YX - XX == 4 * 4 && TranslateY - TranslateX == 4 * 4);
static_assert(Alpha == Red + 3 * 4 && Alpha + 4 <= Size);
} // namespace PaneField

// Coordinates of a textured rectangle before applying its pane transform.
namespace RectField {
constexpr int X = 0x14;
constexpr int Y = 0x18;
constexpr int Width = 0x20;
constexpr int Height = 0x24;
constexpr int U = 0x28;
constexpr int V = 0x2c;
constexpr int UWidth = 0x30;
constexpr int VHeight = 0x34;
constexpr int Size = 0x7c;
} // namespace RectField

// Text and rectangles share a pane header but point to different geometry.
// A line can be partly revealed. Copy only the visible records when taking
// a snapshot and give the copy its own counts before the original is reused.
namespace TextField {
constexpr int Font = 0x28;
constexpr int Glyphs = 0x2fc;
constexpr unsigned GlyphCount = 0x300;
constexpr unsigned VisibleGlyphs = 0x308;
constexpr int Size = 0x30c;
constexpr int GlyphBytes = 60;
// A copied line has the same length in all three slots, including the
// middle count that the native text renderer maintains.
constexpr unsigned MiddleCount = 0x304;
static_assert(VisibleGlyphs + 4 == Size);
} // namespace TextField

// Each screen has one queue. The guest stores all the pointers first,
// followed by a count for each priority and a total for the whole queue.
namespace DrawQueue {
constexpr unsigned Priorities = 16;
constexpr unsigned CapacityPerPriority = 32;
constexpr unsigned LastPriority = Priorities - 1;
constexpr unsigned Stride = CapacityPerPriority * 4;
constexpr unsigned Entries = 4;
constexpr unsigned Counts = Entries + Priorities * Stride;
constexpr unsigned Total = Counts + Priorities * 4;
constexpr unsigned Size = Total + 4;

constexpr std::uint32_t Entry(std::uint32_t queue, unsigned priority, unsigned index) {
    return queue + Entries + priority * Stride + index * 4;
}

constexpr std::uint32_t Count(std::uint32_t queue, unsigned priority) {
    return queue + Counts + priority * 4;
}

static_assert(Entry(0, LastPriority, CapacityPerPriority) == 0x804);
static_assert(Count(0, LastPriority) == 0x840 && Total == 0x844 && Size == 0x848);
} // namespace DrawQueue

} // namespace MM3D
