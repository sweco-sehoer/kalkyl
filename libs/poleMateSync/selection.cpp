#include "poleMateSync/selection.h"

#include <cmath>

#include "autoMode/auto_mode.h"
#include "poleView/pole_view.h"

namespace kalkyl::polematesync {

namespace {

// Översätter radens läge mot före till stolpens status. Empty ger inget värde.
std::optional<PoleStatus> statusOf(automode::RowState state) {
    switch (state) {
    case automode::RowState::Same: return PoleStatus::Same;
    case automode::RowState::Changed: return PoleStatus::Changed;
    case automode::RowState::New: return PoleStatus::New;
    case automode::RowState::Ambiguous: return PoleStatus::Ambiguous;
    case automode::RowState::Empty: break;
    }
    return std::nullopt;
}

} // namespace

const char* statusText(PoleStatus status) {
    switch (status) {
    case PoleStatus::Same: return "Som före";
    case PoleStatus::Changed: return "Ändrad";
    case PoleStatus::New: return "Ny";
    case PoleStatus::Ambiguous: return "Tvetydig";
    }
    return "";
}

bool validCoordinate(double value) {
    return std::isfinite(value) && std::fabs(value) <= 1e8;
}

Selection selectPoles(const std::vector<poletable::PoleRow>& before, const std::vector<poletable::PoleRow>& after) {
    Selection sel;
    const int count = static_cast<int>(after.size());
    if (count == 0) return sel;

    const std::vector<bool> marks = poleview::filterMarks(before, after);
    const poleview::MarkedRange area = poleview::changedArea(count, marks, poleview::kMargin);
    if (area.first < 0) return sel;

    const auto compare = automode::compareAfter(before, after);
    const auto angles = automode::breakAngles(after);

    for (int i = area.first; i <= area.last && i < count; ++i) {
        const poletable::PoleRow& row = after[static_cast<std::size_t>(i)];
        if (poletable::isEmptyRow(row) || row.id <= 0) continue;
        const auto status = statusOf(compare[static_cast<std::size_t>(i)].state);
        if (!status) continue;
        const auto east = poletable::numberValue(row, poletable::kEast);
        const auto north = poletable::numberValue(row, poletable::kNorth);
        if (!east || !north || !validCoordinate(*east) || !validCoordinate(*north)) continue;

        Pole pole;
        pole.rowId = row.id;
        pole.row = i + 1;
        pole.status = *status;
        pole.east = *east;
        pole.north = *north;
        pole.breakGon = angles[static_cast<std::size_t>(i)];
        pole.data = row;
        sel.poles.push_back(std::move(pole));
    }
    return sel;
}

} // namespace kalkyl::polematesync
