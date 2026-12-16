#include "appLink/errors.h"

namespace kalkyl::applink {

ErrorClass classify(std::string_view code) {
    if (code == "busy") return ErrorClass::Retry;
    if (code == "no_project" || code == "view_only") return ErrorClass::WaitForProject;
    if (code == "unknown_key" || code == "unknown_sync") return ErrorClass::Missing;
    if (code == "license_missing" || code == "no_point_clouds") return ErrorClass::Feature;
    return ErrorClass::Fatal;
}

} // namespace kalkyl::applink
