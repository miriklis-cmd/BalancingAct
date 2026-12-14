// NameSyncLogic.h - v0.25.49: keeping names.txt and mixedlots.txt in step between the two PCs through the central folder.
// Pure logic only (no files, no Windows), so the portable test suite covers it; the file work is in src/data/NameSync.h.
//
// Each PC works from its own local copy. The shared copy sits on the Linux Dell (<central>\shared\). Each PC remembers the
// fingerprint of the shared file as it last saw it (the "base"). Comparing three fingerprints says what happened:
//   only the shared file changed since the base  -> the other PC edited it: take it (renames and deletes included)
//   only this PC's file changed since the base    -> send ours up
//   both changed (or no base yet and they differ) -> combine: names either PC added are kept
#pragma once
#include <string>

#include "NameMaster.h"

namespace name_sync {

enum class Action {
    Nothing,    // already the same
    PushLocal,  // send this PC's file to the shared folder (also: the shared file is missing)
    TakeShared, // replace this PC's file with the shared one (also: this PC has no file yet)
    Merge       // combine both, write the result to both
};

inline Action Decide(bool sharedExists, const std::string& sharedHash, bool localExists, const std::string& localHash,
                     const std::string& baseHash) {
    if (!sharedExists) return localExists ? Action::PushLocal : Action::Nothing;
    if (!localExists) return Action::TakeShared;
    if (sharedHash == localHash) return Action::Nothing;
    if (baseHash.empty()) return Action::Merge;       // never synced and they differ
    if (sharedHash == baseHash) return Action::PushLocal;   // only this PC changed
    if (localHash == baseHash) return Action::TakeShared;   // only the shared file changed
    return Action::Merge;                                   // both changed
}

namespace detail {
inline bool HasKey(const NameList& l, const std::wstring& name) {
    const std::wstring k = NameKey(name);
    for (const std::wstring& n : l.names)
        if (NameKey(n) == k) return true;
    return false;
}
inline void MergeList(NameList& out, const NameList& shared) {
    for (const std::wstring& n : shared.names) {
        if (HasKey(out, n)) {
            // the name is already here (this PC's spelling stays); fill in what this PC lacks
            for (const std::wstring& mine : out.names) {
                if (NameKey(mine) != NameKey(n)) continue;
                auto d = shared.added.find(n);
                if (d != shared.added.end() && !d->second.empty() && out.added[mine].empty()) out.added[mine] = d->second;
                auto e = shared.emails.find(n);
                if (e != shared.emails.end() && !e->second.empty() && out.emails.find(mine) == out.emails.end()) out.emails[mine] = e->second;
                break;
            }
            continue;
        }
        out.names.push_back(n);
        auto d = shared.added.find(n);
        out.added[n] = d != shared.added.end() ? d->second : std::wstring();
        auto e = shared.emails.find(n);
        if (e != shared.emails.end() && !e->second.empty()) out.emails[n] = e->second;
    }
    for (const auto& kv : shared.aliases) {
        if (out.aliases.find(kv.first) != out.aliases.end()) continue; // this PC's alias wins
        if (HasKey(out, kv.first)) continue;                           // the old spelling is a real name here
        if (!NameListHas(out, kv.second)) continue;                    // the target is not in the list
        out.aliases[kv.first] = kv.second;
    }
}
} // namespace detail

// Names, aliases, dates and email addresses from both lists. This PC's spelling and ordering come first.
inline NameMasterData MergeNames(const NameMasterData& local, const NameMasterData& shared) {
    NameMasterData out = local;
    detail::MergeList(out.suppliers, shared.suppliers);
    detail::MergeList(out.species, shared.species);
    out.fileExisted = true;
    return out;
}

inline MixedLotData MergeMixed(const MixedLotData& local, const MixedLotData& shared) {
    MixedLotData out = local;
    for (const std::wstring& n : shared.names) {
        auto d = shared.added.find(n);
        MixedLotAdd(out, n, d != shared.added.end() ? d->second : std::wstring());
    }
    return out;
}

} // namespace name_sync
