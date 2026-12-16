#pragma once

#include <string_view>

// Indelningen av AppLinks felkoder (manualen, avsnitt 12) efter vad klienten ska göra.

namespace kalkyl::applink {

enum class ErrorClass {
    Retry,           // busy: skicka om efter retryAfterMs eller vid project.changed
    WaitForProject,  // no_project, view_only: vänta på project.changed
    Missing,         // unknown_key, unknown_sync: objektet eller synken finns inte
    Feature,         // license_missing, no_point_clouds: funktionen saknas hos PoleMate
    Fatal            // allt annat, också okända och lokala koder
};

// Klassar en felkod. En okänd kod är Fatal.
ErrorClass classify(std::string_view code);

} // namespace kalkyl::applink
