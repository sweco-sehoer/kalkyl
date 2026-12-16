#include "poleMateSync/status.h"

#include "tableText/table_text.h"

namespace kalkyl::polematesync {

using tabletext::trimmed;

std::string quotedName(std::string_view name) { return "”" + std::string(name) + "”"; }

bool sameProject(std::string_view a, std::string_view b) { return trimmed(a) == trimmed(b); }

View makeView(const ViewInput& in) {
    View v;
    v.linkedProject = in.linked ? trimmed(in.linkedProject) : std::string();
    v.canUnlink = in.linked && in.writable;

    if (!in.connected) {
        v.status = Status::Off;
        v.text = in.offReason.empty() ? "Ingen kontakt med PoleMate" : in.offReason;
        return v;
    }

    const std::string name = trimmed(in.project.name);
    const bool hasProject = in.project.open && !name.empty();
    v.poleMateProject = hasProject ? name : std::string();
    const bool canPickProject = in.writable && hasProject && !in.project.loading;

    if (!in.linked) {
        v.status = Status::NotLinked;
        v.text = hasProject ? "PoleMate är igång med " + quotedName(name) + " – Kalkyl är inte kopplat"
                            : "PoleMate är igång – inget projekt är öppet";
        v.canLink = canPickProject;
        return v;
    }

    const std::string linked = v.linkedProject;
    if (!hasProject || !sameProject(name, linked)) {
        v.status = Status::WrongProject;
        if (in.project.loading) {
            v.text = "PoleMate läser in ett projekt";
        } else if (!hasProject) {
            v.text = "Inget projekt öppet i PoleMate";
        } else {
            v.text = "PoleMate har " + quotedName(name) + " öppet – Kalkyl är kopplat till " + quotedName(linked);
        }
        v.canLink = canPickProject;
        return v;
    }

    v.status = Status::Linked;
    v.canShow = in.layerExists;
    if (in.project.viewOnly) {
        v.phase = Phase::Problem;
        v.text = "PoleMate har " + quotedName(name) + " öppet i Bara titta – inget synkas";
    } else if (in.project.loading) {
        v.phase = Phase::Pending;
        v.text = "Synkar till " + quotedName(linked) + " …";
    } else {
        v.phase = in.phase;
        v.canSync = true;
        switch (in.phase) {
        case Phase::Idle:
            v.text = "Kopplat till " + quotedName(linked);
            if (!in.syncedAt.empty()) v.text += " – synkat " + in.syncedAt;
            break;
        case Phase::Pending:
        case Phase::Syncing:
            v.text = "Synkar till " + quotedName(linked) + " …";
            break;
        case Phase::Problem:
            v.text = in.problem.empty() ? "Synken till " + quotedName(linked) + " misslyckades" : in.problem;
            break;
        }
    }
    v.canFetchGround = in.groundReady && v.phase != Phase::Problem;
    return v;
}

} // namespace kalkyl::polematesync
