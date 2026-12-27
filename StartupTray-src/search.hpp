#pragma once
#include "categories.hpp"

namespace st {
// Level-one GB2312 characters are ordered by pronunciation. Use Windows' local
// code page table only for this range. Unknown characters stay searchable as text.
inline wchar_t pinyinInitial(wchar_t c) {
    if (c < 0x4e00 || c > 0x9fff)
        return 0;
    char bytes[2]{};
    BOOL fallback = FALSE;
    if (WideCharToMultiByte(936, WC_NO_BEST_FIT_CHARS, &c, 1, bytes, 2, nullptr, &fallback) != 2 || fallback)
        return 0;
    const int trail = BYTE(bytes[1]);
    const int key = BYTE(bytes[0]) * 256 + trail;
    if (key < 0xb0a1 || key > 0xd7f9 || trail < 0xa1 || trail > 0xfe)
        return 0;
    static constexpr int first[] = {0xb0a1, 0xb0c5, 0xb2c1, 0xb4ee, 0xb6ea, 0xb7a2, 0xb8c1, 0xb9fe,
                                    0xbbf7, 0xbfa6, 0xc0ac, 0xc2e8, 0xc4c3, 0xc5b6, 0xc5be, 0xc6da,
                                    0xc8bb, 0xc8f6, 0xcbfa, 0xcdda, 0xcef4, 0xd1b9, 0xd4d1};
    static constexpr wchar_t initials[] = L"abcdefghjklmnopqrstwxyz";
    static_assert(std::size(first) + 1 == std::size(initials));
    return initials[std::upper_bound(std::begin(first), std::end(first), key) - first - 1];
}
struct AppSearch {
    vector<Str> terms;
    explicit AppSearch(const Str& query) {
        constexpr auto spaces = L" \t\n\r　";
        for (size_t start = query.find_first_not_of(spaces); start != Str::npos;) {
            auto end = query.find_first_of(spaces, start);
            terms.push_back(lower(query.substr(start, end - start)));
            if (end == Str::npos)
                break;
            start = query.find_first_not_of(spaces, end);
        }
    }
    static bool ascii(wchar_t c) { return (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9'); }
    // Keep fuzzy matches inside a name, never across different fields or argument strings.
    static bool nameMatch(const Str& name, const Str& term) {
        if (term.size() < 2 || !std::all_of(term.begin(), term.end(), ascii))
            return false;
        Str key;
        for (auto c : lower(name)) {
            if (ascii(c))
                key += c;
            else if (auto initial = pinyinInitial(c))
                key += initial;
            else if (c >= 0x4e00)
                key += L' ';
        }
        if (key.find(term) != Str::npos)
            return true;
        if (term.size() < 3 || term.size() > 24)
            return false;
        // Allow up to three skipped letters for abbreviations such as "wct" (WeChat).
        for (size_t i = 0; i < key.size(); ++i) {
            if (key[i] != term.front())
                continue;
            size_t next = 1;
            for (size_t j = i + 1; j < key.size() && j - i < term.size() + 3 && key[j] != L' '; ++j)
                if (key[j] == term[next] && ++next == term.size())
                    return true;
        }
        return false;
    }
    bool matches(const Entry& e, const Str& extra) const {
        const auto friendly = friendlyName(e);
        const auto fields = lower(e.display + L" " + e.name + L" " + e.cmd + L" " + friendly + L" " + extra +
                                  L" " + e.identity.product + L" " + e.identity.vendor + L" " +
                                  e.identity.description + L" " + e.identity.target);
        for (const auto& term : terms)
            if (fields.find(term) == Str::npos && !nameMatch(e.display, term) && !nameMatch(e.name, term) &&
                !nameMatch(friendly, term) && !nameMatch(e.identity.product, term))
                return false;
        return true;
    }
};
} // namespace st
