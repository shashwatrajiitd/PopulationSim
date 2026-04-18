#pragma once
#include <vector>
#include <string>
#include <unordered_map>
#include <mutex>
#include "../sim/CountryState.h"

class CountryDataStore {
public:
    void add(const CountryState& cs);

    // Returns a raw pointer into countries_. The pointer is invalidated by any
    // subsequent call to add(). Do not cache across calls that may add.
    CountryState* find(const std::string& code);
    const CountryState* find(const std::string& code) const;

    // TODO: mutable all() bypasses index_. Callers must not reorder or
    // remove entries — only mutate in-place fields of existing CountryStates.
    std::vector<CountryState>& all() { return countries_; }
    const std::vector<CountryState>& all() const { return countries_; }

    size_t size() const { return countries_.size(); }

    // Thread-safe merge: called from main thread after background fetch completes.
    // Updates existing entries by code; adds new entries not already present.
    void merge(const std::vector<CountryState>& updates);

private:
    std::vector<CountryState> countries_;
    std::unordered_map<std::string, size_t> index_;
    // Acquired by merge() to serialize updates from background thread.
    std::mutex mutex_;
};
