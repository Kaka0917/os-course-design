#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>

namespace osim::gui {

namespace color {

inline const COLORREF background      = RGB(246, 249, 243);
inline const COLORREF card            = RGB(255, 255, 255);
inline const COLORREF border          = RGB(222, 231, 215);
inline const COLORREF cardShadow      = RGB(233, 239, 227);

inline const COLORREF header          = RGB(241, 246, 236);
inline const COLORREF headerText      = RGB(30, 48, 24);
inline const COLORREF headerSub       = RGB(92, 110, 82);
inline const COLORREF headerDivider   = RGB(201, 214, 190);

inline const COLORREF text            = RGB(32, 44, 28);
inline const COLORREF textSecondary   = RGB(82, 94, 76);
inline const COLORREF textMuted       = RGB(126, 138, 120);

inline const COLORREF accent          = RGB(79, 122, 50);
inline const COLORREF accentHover     = RGB(95, 140, 62);
inline const COLORREF accentPressed   = RGB(60, 97, 36);
inline const COLORREF selection       = RGB(232, 242, 221);

inline const COLORREF green           = RGB(58, 96, 34);
inline const COLORREF greenLight      = RGB(234, 244, 225);
inline const COLORREF blueLight       = RGB(226, 238, 220);
inline const COLORREF orange          = RGB(180, 95, 25);
inline const COLORREF orangeLight     = RGB(250, 232, 218);
inline const COLORREF red             = RGB(180, 35, 35);
inline const COLORREF redLight        = RGB(250, 232, 232);
inline const COLORREF grayLight       = RGB(242, 247, 238);
inline const COLORREF rowAlt          = RGB(249, 252, 246);
inline const COLORREF grid            = RGB(232, 239, 226);

// 辅助语义色：主色仍是绿色，这些只用于状态/图表区分
inline const COLORREF teal            = RGB(40, 116, 106);
inline const COLORREF tealLight       = RGB(221, 240, 235);
inline const COLORREF amber           = RGB(164, 116, 28);
inline const COLORREF amberLight      = RGB(248, 238, 210);
inline const COLORREF coral           = RGB(180, 88, 72);
inline const COLORREF coralLight      = RGB(249, 228, 222);
inline const COLORREF slate           = RGB(64, 92, 132);
inline const COLORREF slateLight      = RGB(226, 233, 243);
inline const COLORREF purple          = RGB(106, 82, 138);
inline const COLORREF purpleLight     = RGB(235, 230, 243);

} // namespace color

namespace font_size {
inline constexpr int title      = 20;
inline constexpr int subtitle   = 9;
inline constexpr int heading    = 12;
inline constexpr int body       = 10;
inline constexpr int caption    = 9;
inline constexpr int tableHead  = 9;
inline constexpr int kpi        = 15;
inline constexpr int mono       = 9;
} // namespace font_size

namespace metrics {
inline constexpr int headerHeight = 72;
inline constexpr int margin       = 16;
inline constexpr int gap          = 12;
inline constexpr int cardRadius   = 10;
} // namespace metrics

// 每个进程在甘特图里用不同颜色
inline const COLORREF processPalette[] = {
    RGB(79, 122, 50),
    RGB(40, 116, 106),
    RGB(164, 116, 28),
    RGB(180, 88, 72),
    RGB(64, 92, 132),
    RGB(106, 82, 138),
    RGB(96, 120, 60),
    RGB(166, 140, 60),
};
inline constexpr int processPaletteSize =
    static_cast<int>(sizeof(processPalette) / sizeof(processPalette[0]));

} // namespace osim::gui
