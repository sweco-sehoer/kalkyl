#pragma once
#include <string_view>
#include <vector>

#include "clashCalc/clash_calc.h"

namespace kalkyl::clashcalc {

// En stolptyp ur arkets rullista "Hämta geometri (SvK)" (rad 2611-2888): namnet och geometrin.
struct SvkGeometry {
    std::string_view name;
    Offset phase1, phase3, top1, top2;
};

// De 24 typerna i rullistans ordning (planen 3.2.1).
const std::vector<SvkGeometry>& svkGeometries();

} // namespace kalkyl::clashcalc
