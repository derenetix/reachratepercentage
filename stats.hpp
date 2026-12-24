#pragma once
// Calcul du reach rate, sans dépendance au jeu.
#include <matjson.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <numeric>

struct ReachStats {
    // ends[p] = nombre d'attempts depuis 0 qui se sont terminées à p %
    std::array<uint64_t, 101> ends{};

    static int bin(double percent) {
        return std::clamp(static_cast<int>(std::floor(percent + 1e-4)), 0, 100);
    }

    void add(double percent, uint64_t count = 1) {
        ends[bin(percent)] += count;
    }

    uint64_t total() const {
        return std::accumulate(ends.begin(), ends.end(), uint64_t{0});
    }

    // Part des attempts qui ont atteint `percent`, entre 0 et 1 (-1 sans données)
    double rate(double percent) const {
        auto all = total();
        if (all == 0) return -1.0;
        auto reached = std::accumulate(ends.begin() + bin(percent), ends.end(), uint64_t{0});
        return static_cast<double>(reached) / static_cast<double>(all);
    }

    // `deaths` = champ "deaths" du fichier general.dt de Death Tracker
    void load(matjson::Value const& deaths) {
        if (deaths.contains("entries")) {
            // Format actuel : positions en millionièmes de pourcent
            auto const& entries = deaths["entries"];
            if (!entries.isArray()) return;
            for (auto const& entry : entries) {
                if (entry["startUnits"].asInt().unwrapOr(0) > 0) continue;
                auto count = entry["deaths"].asInt().unwrapOr(0);
                auto const& occurrences = entry["occurrences"];
                if (occurrences.isArray()) {
                    for (auto const& occurrence : occurrences) {
                        // Death Tracker ignore les runs marquées comme triche
                        if (occurrence["cheated"].asBool().unwrapOr(false)) --count;
                    }
                }
                auto units = entry["endUnits"].asInt().unwrapOr(-1);
                if (count > 0 && units >= 0) {
                    add(static_cast<double>(units) / 1e6, static_cast<uint64_t>(count));
                }
            }
        }
        else if (deaths.isObject()) {
            // Ancien format : {"45": 3}
            for (auto const& value : deaths) {
                auto key = value.getKey();
                auto count = value.asInt().unwrapOr(0);
                if (!key || count <= 0) continue;
                add(std::strtod(key->c_str(), nullptr), static_cast<uint64_t>(count));
            }
        }
    }
};
