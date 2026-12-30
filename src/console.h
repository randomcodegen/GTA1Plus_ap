#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Archipelago console, drawn by overlay
namespace console
{
    constexpr uint32_t kText = 0xE6E9ED, kDim = 0x8A929C, kError = 0xFF6B5E, kGood = 0x7CD67C, kInput = 0xFFC857;

    struct Span
    {
        std::wstring text;
        uint32_t rgb = kText;
    };
    using Line = std::vector<Span>;

    // any thread
    void Print(Line line);
    void Print(const std::wstring& text, uint32_t rgb = kText);
    unsigned Version();
    void Popup(Line line);   // popup messages for 3s
    void ClearPopups();

    struct Shown
    {
        Line line;
        int alpha;   // 255, fading to 0 at the end
    };
    // game thread: the popups to show now, oldest first.
    // starts the time of new ones, only called when drawing
    std::vector<Shown> Popups();

    // game thread
    void SetHandlers(void (*submit)(const std::wstring& input),
                     std::vector<std::wstring> (*complete)(const std::wstring& input));
    void Key(int vk, bool shift, bool ctrl);
    void Char(wchar_t ch);
    void Scroll(int lines);   // > 0 = back in time
    void ResetScroll();

    const std::wstring& Input();
    size_t Caret();
    // what Tab would add at the end of the input, empty if nothing or the caret is not at the end
    std::wstring Preview();
    // newest lines up to count, skipping the scrolled-back ones, oldest first
    std::vector<Line> Lines(size_t count);
}
