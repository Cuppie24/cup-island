#pragma once
// Why an update check got no release, in a few words for Settings' "Check
// for updates" row (decision 037): "Couldn't check: <why>". Pure: the app
// (github.cpp) hands over what Windows or GitHub said; the full error, with
// its code, goes to the log, which Settings' Copy logs reaches.

#include "providers/update/release.h"

#include <cstdint>
#include <optional>
#include <string>
#include <variant>

namespace cup {

struct CheckFailure {
    std::string why; // "no internet connection": lower case, fits the row's second line
    bool operator==(const CheckFailure&) const = default;
};

// What a check got: the latest release, or why there's none.
using FetchResult = std::variant<GitHubRelease, CheckFailure>;

// Windows couldn't get an answer at all: its HRESULT (a WININET_E_* for
// Windows.Web.Http), e.g. 0x80072EE7 "no internet connection". An unknown
// code is named: "error 0x80004005".
CheckFailure failureOfError(std::uint32_t hresult);

// Something answered, but not with a release: its HTTP status. GitHub's own
// answers carry rate-limit headers: `left` is X-RateLimit-Remaining (nothing:
// no such header, so a proxy or firewall answered), `resetMinutes` how long
// until it resets (nothing: unknown). 60 an hour per IP without a login.
CheckFailure failureOfStatus(int status, std::optional<long long> left, std::optional<long long> resetMinutes);

// GitHub answered 200, but not with a release we could read.
CheckFailure unreadableReply();

} // namespace cup
