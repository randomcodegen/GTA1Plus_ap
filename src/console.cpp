#include "console.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <deque>
#include <mutex>

namespace console
{
    namespace
    {
        constexpr size_t kMaxLines = 500, kMaxHistory = 50;

        std::mutex g_mutex;   // guards g_lines (Print runs on the AP threads)
        std::deque<Line> g_lines;
        std::atomic<unsigned> g_version{ 0 };

        // popups: four at a time, 3 s each, then a 750 ms fade (guarded by g_mutex)
        constexpr DWORD kPopupTime = 3750, kPopupFade = 750;
        constexpr size_t kPopupRows = 4, kPopupWaiting = 200;
        struct Showing
        {
            Line line;
            DWORD until;
        };
        std::deque<Line> g_popupWait;
        std::deque<Showing> g_popupShown;

        std::wstring g_input;
        size_t g_caret = 0;
        size_t g_scroll = 0;
        std::vector<std::wstring> g_history;
        size_t g_historyPos = 0;   // == size: editing a new line

        // Tab completion: candidates for the input
        std::vector<std::wstring> g_matches;
        size_t g_match = 0;

        void (*g_submit)(const std::wstring&) = nullptr;
        std::vector<std::wstring> (*g_complete)(const std::wstring&) = nullptr;

        void Edited()
        {
            g_matches.clear();
            ++g_version;
        }

        void SetInput(std::wstring text)
        {
            g_input = std::move(text);
            g_caret = g_input.size();
            ++g_version;
        }

        void Complete(bool back)
        {
            if (g_matches.empty())
            {
                if (!g_complete)
                    return;
                g_matches = g_complete(g_input);
                if (g_matches.empty())
                    return;
                g_match = back ? g_matches.size() - 1 : 0;
            }
            else
                g_match = (g_match + (back ? g_matches.size() - 1 : 1)) % g_matches.size();
            const std::vector<std::wstring> keep = g_matches;   // SetInput keeps the cycle going
            SetInput(keep[g_match]);
            g_matches = keep;
        }
    }

    void Print(Line line)
    {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_lines.push_back(std::move(line));
            while (g_lines.size() > kMaxLines)
                g_lines.pop_front();
        }
        ++g_version;
    }

    void Print(const std::wstring& text, uint32_t rgb) { Print(Line{ { text, rgb } }); }

    void Popup(Line line)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_popupWait.size() < kPopupWaiting)
            g_popupWait.push_back(std::move(line));
    }

    void ClearPopups()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_popupWait.clear();
        g_popupShown.clear();
    }

    std::vector<Shown> Popups()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        const DWORD now = GetTickCount();
        while (!g_popupShown.empty() && (int)(g_popupShown.front().until - now) <= 0)
            g_popupShown.pop_front();
        while (g_popupShown.size() < kPopupRows && !g_popupWait.empty())
        {
            g_popupShown.push_back({ std::move(g_popupWait.front()), now + kPopupTime });   // the clock starts when shown
            g_popupWait.pop_front();
        }
        std::vector<Shown> out;
        for (const Showing& s : g_popupShown)
            out.push_back({ s.line, (int)(255 * std::min(kPopupFade, s.until - now) / kPopupFade) });
        return out;
    }

    unsigned Version() { return g_version; }

    void SetHandlers(void (*submit)(const std::wstring&), std::vector<std::wstring> (*complete)(const std::wstring&))
    {
        g_submit = submit;
        g_complete = complete;
    }

    void Key(int vk, bool shift, bool ctrl)
    {
        switch (vk)
        {
        case VK_TAB:
            Complete(shift);
            return;
        case VK_RETURN:
        {
            const std::wstring line = g_input;
            SetInput(L"");
            Edited();
            g_scroll = 0;
            if (line.find_first_not_of(L' ') == std::wstring::npos)
                return;
            if (g_history.empty() || g_history.back() != line)
                g_history.push_back(line);
            if (g_history.size() > kMaxHistory)
                g_history.erase(g_history.begin());
            g_historyPos = g_history.size();
            if (g_submit)
                g_submit(line);
            return;
        }
        case VK_BACK:
            if (ctrl)
            {
                // previous word
                size_t from = g_caret;
                while (from > 0 && g_input[from - 1] == L' ')
                    --from;
                while (from > 0 && g_input[from - 1] != L' ')
                    --from;
                g_input.erase(from, g_caret - from);
                g_caret = from;
            }
            else if (g_caret > 0)
                g_input.erase(--g_caret, 1);
            break;
        case VK_DELETE:
            if (g_caret < g_input.size())
                g_input.erase(g_caret, 1);
            break;
        case VK_LEFT:
            g_caret -= g_caret > 0;
            break;
        case VK_RIGHT:
            g_caret += g_caret < g_input.size();
            break;
        case VK_HOME:
            g_caret = 0;
            break;
        case VK_END:
            g_caret = g_input.size();
            break;
        case VK_UP:
            if (g_historyPos > 0)
                SetInput(g_history[--g_historyPos]);
            break;
        case VK_DOWN:
            if (g_historyPos < g_history.size())
                ++g_historyPos;
            SetInput(g_historyPos < g_history.size() ? g_history[g_historyPos] : L"");
            break;
        case VK_PRIOR:
            Scroll(10);
            return;
        case VK_NEXT:
            Scroll(-10);
            return;
        case 'V':
            if (ctrl && OpenClipboard(nullptr))
            {
                if (HANDLE h = GetClipboardData(CF_UNICODETEXT))
                    if (auto* text = static_cast<const wchar_t*>(GlobalLock(h)))
                    {
                        for (const wchar_t* p = text; *p && *p != L'\r' && *p != L'\n'; ++p)
                            if (*p >= 32)
                                g_input.insert(g_caret++, 1, *p);
                        GlobalUnlock(h);
                    }
                CloseClipboard();
                break;
            }
            return;
        default:
            return;
        }
        Edited();
    }

    void Char(wchar_t ch)
    {
        if (ch < 32 || ch == 127)
            return;
        g_input.insert(g_caret++, 1, ch);
        Edited();
    }

    void Scroll(int lines)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        const long long to = (long long)g_scroll + lines;
        g_scroll = (size_t)std::clamp<long long>(to, 0, (long long)g_lines.size() - 1 > 0 ? (long long)g_lines.size() - 1 : 0);
        ++g_version;
    }

    void ResetScroll() { g_scroll = 0; }

    std::wstring Preview()
    {
        static std::wstring s_for, s_preview;
        static bool s_valid = false;
        if (!g_matches.empty() || g_caret != g_input.size() || g_input.empty() || !g_complete)
            return {};
        if (!s_valid || s_for != g_input)
        {
            s_for = g_input;
            s_valid = true;
            s_preview.clear();
            const std::vector<std::wstring> matches = g_complete(g_input);
            if (!matches.empty() && matches[0].size() > g_input.size() &&
                CompareStringOrdinal(matches[0].c_str(), (int)g_input.size(), g_input.c_str(), (int)g_input.size(), TRUE) == CSTR_EQUAL)
                s_preview = matches[0].substr(g_input.size());
        }
        return s_preview;
    }

    const std::wstring& Input() { return g_input; }
    size_t Caret() { return g_caret; }

    std::vector<Line> Lines(size_t count)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        const size_t end = g_lines.size() - std::min(g_scroll, g_lines.size());
        const size_t begin = end - std::min(count, end);
        return std::vector<Line>(g_lines.begin() + begin, g_lines.begin() + end);
    }
}
