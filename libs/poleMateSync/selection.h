#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "poleTable/pole_table.h"

// Urvalet som läggs ut i PoleMate: samma stolpar som filtret Förändrade ±2 i Stolptabell efter visar,
// med läge, brytvinkel och koordinater klara för kropparna. Rena funktioner utan beroende av AppLink.

namespace kalkyl::polematesync {

// Hur en stolpe i Stolptabell efter förhåller sig till Stolptabell före (automode::RowState utan Empty).
enum class PoleStatus { Same, Changed, New, Ambiguous };

// Texten i fältet STATUS: "Som före", "Ändrad", "Ny" eller "Tvetydig".
const char* statusText(PoleStatus status);

// En stolpe i urvalet. row är radnumret från 1, east och north är Koordinat E och N (SWEREF 99 TM),
// breakGon är brytvinkeln i gon (tom när den saknas) och data är hela raden för attributen.
struct Pole {
    std::int64_t rowId = 0;
    int row = 0;
    PoleStatus status = PoleStatus::Same;
    double east = 0.0;
    double north = 0.0;
    std::optional<double> breakGon;
    poletable::PoleRow data;
};

// Stolparna i urvalet, i tabellens ordning.
struct Selection {
    std::vector<Pole> poles;
    bool empty() const { return poles.empty(); }
};

// Sant för en koordinat som PoleMate tar emot: ändlig och inom ±1e8.
bool validCoordinate(double value);

// Urvalet ur Stolptabell före och efter: det ändrade området ±2 (poleview::filterMarks och changedArea).
// Helt tomma rader, rader utan id och rader utan giltiga N och E hoppas över. Utan ändringar blir urvalet tomt.
Selection selectPoles(const std::vector<poletable::PoleRow>& before, const std::vector<poletable::PoleRow>& after);

} // namespace kalkyl::polematesync
