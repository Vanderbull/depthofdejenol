#pragma once
#include <QColor>
#include <QPalette>
#include <QApplication>

namespace Theme {

// Single source of truth for the Black Lands dark palette.
// Widgets pull colors from QPalette roles; no hard-coded hex in QSS for the base.
namespace Color {
inline constexpr auto Window = QColor(0x00, 0x00, 0x00); // #000000
inline constexpr auto Base   = QColor(0x1a, 0x1a, 0x1a); // #1a1a1a
inline constexpr auto Panel  = QColor(0x27, 0x27, 0x2c); // #27272c
inline constexpr auto Input  = QColor(0x2e, 0x2e, 0x34); // #2e2e34
inline constexpr auto Text   = QColor(0xe6, 0xe3, 0xdc); // #e6e3dc
inline constexpr auto Muted  = QColor(0x9a, 0x97, 0x90); // #9a9790
inline constexpr auto Border = QColor(0x3c, 0x3c, 0x42); // #3c3c42
inline constexpr auto Accent = QColor(0x4a, 0x86, 0xc8); // #4a86c8
inline constexpr auto Gold   = QColor(0xd4, 0xaf, 0x37); // #d4af37
inline constexpr auto Danger = QColor(0xff, 0x6b, 0x6b); // #ff6b6b
} // namespace Color

// Build the dark application palette (palette-driven; swappable light/dark).
QPalette darkPalette();

// Apply the dark palette app-wide. Call once after QApplication construction.
void applyDarkPalette(QApplication* app);

} // namespace Theme