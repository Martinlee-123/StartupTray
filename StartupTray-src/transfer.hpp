#pragma once
#include "view.hpp"

namespace st {
// Portable, versioned data only. No command lines, launch plans or startup enablement.
struct PortableConfig {
    Preferences prefs;
    bool simple = false, alerts = true;
    vector<Str> pins, groups;
    static constexpr DWORD limit = 4 * 1024 * 1024;
    static bool id(const Str& s) {
        return s.size() > 2 && s.size() < 32768 && s[0] >= L'0' && s[0] <= L'4' && s[1] == L'|' &&
               s.find(L'\0') == Str::npos && s == lower(s);
    }
    bool valid() const {
        if (!prefs.valid() || pins.size() > 1024 || groups.size() > 1024)
            return false;
        std::set<Str> seen, assigned, ranked, names;
        std::set<int> labels;
        for (const auto& p : pins)
            if (!id(p) || !seen.insert(p).second)
                return false;
        for (const auto& s : groups) {
            if (s.size() < 5 || s.size() >= 32768 || s[1] != L'|' || s.find(L'\0') != Str::npos)
                return false;
            if (s[0] == L'n') {
                auto label = s.substr(4);
                int k = decodeGroup(s[2]);
                if (s[3] != L'|' || k < 0 || label.size() > 16 || clean(label) != label ||
                    !labels.insert(k).second || !names.insert(lower(label)).second)
                    return false;
            }
        }
        for (const auto& s : groups) {
            if (s[0] == L'n')
                continue;
            auto item = s.substr(2);
            if (!id(item))
                return false;
            if (s[0] == L'o') {
                if (!ranked.insert(item).second)
                    return false;
            } else {
                int k = decodeGroup(s[0]);
                if (k < 0 || (k >= BuiltinCount && !labels.count(k)) || !assigned.insert(item).second)
                    return false;
            }
        }
        return true;
    }
    static bool checksum(const Bytes& data, size_t len, Digest& result) {
        return BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, const_cast<BYTE*>(data.data()), ULONG(len),
                          result.data(), ULONG(result.size())) >= 0;
    }
    Bytes encode() const {
        if (!valid())
            return {};
        Bytes out;
        appendNumber(out, 0x31435453);
        for (int v : {prefs.language, prefs.appearance, int(prefs.openManager), prefs.accent,
                      int(prefs.compact), int(prefs.glass), int(simple), int(alerts)})
            appendNumber(out, DWORD(v));
        for (const auto* list : {&pins, &groups}) {
            appendNumber(out, DWORD(list->size()));
            for (const auto& s : *list) {
                appendString(out, s);
                if (out.size() + 32 > limit)
                    return {};
            }
        }
        Digest sum;
        if (!checksum(out, out.size(), sum))
            return {};
        appendBytes(out, sum.data(), sum.size());
        return out;
    }
    static bool decode(const Bytes& data, PortableConfig& dest) {
        Digest sum;
        if (data.size() < 76 || data.size() > limit)
            return false;
        const auto end = data.size() - sum.size();
        if (!checksum(data, end, sum) || std::memcmp(data.data() + end, sum.data(), sum.size()))
            return false;
        size_t pos = 0;
        auto number = [&]() -> DWORD {
            if (end - pos < 4)
                return MAXDWORD;
            DWORD n;
            std::memcpy(&n, data.data() + pos, 4);
            pos += 4;
            return n;
        };
        if (number() != 0x31435453)
            return false;
        DWORD v[8];
        for (auto& n : v)
            n = number();
        if (v[0] > 3 || v[1] > 2 || v[2] > 1 || v[3] > 2 || v[4] > 1 || v[5] > 1 || v[6] > 1 || v[7] > 1)
            return false;
        PortableConfig tmp;
        tmp.prefs = {int(v[0]), int(v[1]), bool(v[2]), int(v[3]), bool(v[4]), bool(v[5])};
        tmp.simple = v[6];
        tmp.alerts = v[7];
        for (auto* list : {&tmp.pins, &tmp.groups}) {
            DWORD count = number();
            if (count > 1024)
                return false;
            while (count--) {
                DWORD n = number();
                if (n < 3 || n >= 32768 || n > (end - pos) / sizeof(wchar_t))
                    return false;
                Str s(n, 0);
                std::memcpy(s.data(), data.data() + pos, n * sizeof(wchar_t));
                pos += n * sizeof(wchar_t);
                list->push_back(std::move(s));
            }
        }
        if (pos != end || !tmp.valid())
            return false;
        dest = std::move(tmp);
        return true;
    }
    bool save(const Str& path) const {
        Bytes bytes = encode(), prior;
        return !bytes.empty() && extension(path) == L".stcfg" && bytesFromFile(path, prior, limit, true) &&
               atomicReplace(path, bytes, prior);
    }
    static bool load(const Str& path, PortableConfig& value) {
        Bytes bytes;
        return extension(path) == L".stcfg" && bytesFromFile(path, bytes, limit) && decode(bytes, value);
    }
};

struct ConfigTransaction {
    struct Part {
        SavedNames* slot;
        vector<Str> next;
        Bytes before, after;
    };
    vector<Part> parts;
    static Bytes image(const vector<Str>& list) {
        Bytes out;
        appendNumber(out, 0x31505453);
        appendNumber(out, DWORD(list.size()));
        for (const auto& item : list)
            appendString(out, item);
        return out;
    }
    bool stage(SavedNames& slot, vector<Str> next) {
        Part item{&slot, std::move(next)};
        if (slot.path.empty() || !bytesFromFile(slot.path, item.before, PortableConfig::limit, true) ||
            (slot.configured ? item.before != image(slot.ids) : !item.before.empty()))
            return false;
        item.after = image(item.next);
        if (item.after.size() >= PortableConfig::limit)
            return false;
        parts.push_back(std::move(item));
        return true;
    }
    enum Outcome { Ok, Unchanged, Incomplete };
    Outcome commit() {
        size_t written = 0;
        for (auto& p : parts) {
            if (!atomicReplace(p.slot->path, p.after, p.before)) {
                bool ok = true;
                while (written) {
                    auto& old = parts[--written];
                    if (old.before.empty()) {
                        Bytes current;
                        if (!bytesFromFile(old.slot->path, current, PortableConfig::limit) ||
                            current != old.after || !DeleteFileW(old.slot->path.c_str()))
                            ok = false;
                    } else if (!atomicReplace(old.slot->path, old.before, old.after))
                        ok = false;
                }
                return ok ? Unchanged : Incomplete;
            }
            ++written;
        }
        for (auto& p : parts) {
            p.slot->ids = std::move(p.next);
            p.slot->configured = true;
        }
        return Ok;
    }
};
} // namespace st
