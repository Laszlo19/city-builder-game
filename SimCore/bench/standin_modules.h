// Stand-ins for module systems, so the benchmark measures a realistic shape: the core plus
// module-added citizen columns. The real Education/Economy modules will replace these.
#pragma once
#include "simcore/simcore.h"

namespace standin {

// Education module stand-in: adds the "education" column (0 none, 1 primary, 2 secondary, 3 higher)
// and sets it when a citizen turns 18. The core's Workplace behavior uses it if present.
class Education : public sim::System {
public:
    const char* name() const override { return "Education (stand-in)"; }
    static uint8_t roll(uint32_t c, uint16_t gen) {
        double e = sim::unit(sim::hash(0xED, c, gen));
        return e < 0.10 ? 0 : e < 0.40 ? 1 : e < 0.75 ? 2 : 3;
    }
    void onGenerate(sim::Simulation& s) override {
        const auto& cit = s.citizens();
        col_ = s.columns().addU8("education", cit.size(), 0);
        auto& edu = s.columns().data[col_];
        for (uint32_t c = 0; c < cit.size(); ++c)
            if (cit.ageDays[c] >= 18 * 365) edu[c] = roll(c, cit.generation[c]);
    }
    void onDay(sim::Simulation& s) override {  // bulk pass, once per day
        const auto& cit = s.citizens();
        auto& edu = s.columns().data[col_];
        for (uint32_t c = 0; c < cit.size(); ++c)
            if (cit.ageDays[c] == 18 * 365) edu[c] = roll(c, cit.generation[c]);
    }
    void onLoad(sim::Simulation& s) override {  // the column already holds saved data; re-bind to it
        col_ = s.columns().find("education");
    }

private:
    int col_ = -1;
};

// Economy module stand-in: just a "wealth" column, to count its memory.
class Wealth : public sim::System {
public:
    const char* name() const override { return "Wealth (stand-in)"; }
    void onGenerate(sim::Simulation& s) override {
        const auto& cit = s.citizens();
        int col = s.columns().addU8("wealth", cit.size(), 0);
        auto& w = s.columns().data[col];
        for (uint32_t c = 0; c < cit.size(); ++c) w[c] = uint8_t(sim::hash(0x3E, c) % 3);
    }
};

}  // namespace standin
