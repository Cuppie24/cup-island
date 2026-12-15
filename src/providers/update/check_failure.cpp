#include "providers/update/check_failure.h"

#include <cstdio>

namespace cup {

CheckFailure failureOfError(std::uint32_t hresult)
{
    // Windows.Web.Http fails with HRESULT_FROM_WIN32 of WinINet's errors (0x80072xxx).
    switch (hresult) {
    case 0x80072EE7: // ERROR_INTERNET_NAME_NOT_RESOLVED: no DNS, almost always no connection
    case 0x800704CF: // ERROR_NETWORK_UNREACHABLE
    case 0x80072EFD: // ERROR_INTERNET_CANNOT_CONNECT
        return { "no internet connection" };
    case 0x80072EE2: // ERROR_INTERNET_TIMEOUT
        return { "GitHub took too long to answer" };
    case 0x80072EFE: // ERROR_INTERNET_CONNECTION_ABORTED
    case 0x80072EFF: // ERROR_INTERNET_CONNECTION_RESET
        return { "the connection dropped" };
    case 0x80072F05: // ERROR_INTERNET_SEC_CERT_DATE_INVALID: usually the PC's clock, not the certificate
        return { "certificate out of date: is the clock right?" };
    case 0x80072F06: // ERROR_INTERNET_SEC_CERT_CN_INVALID
    case 0x80072F0D: // ERROR_INTERNET_INVALID_CA: something in between (antivirus, proxy) signs instead
    case 0x80072F8F: // ERROR_INTERNET_DECODING_FAILED: WinRT's "a security error occurred"
    case 0x80072F7D: // ERROR_INTERNET_SECURITY_CHANNEL_ERROR
        return { "secure connection failed" };
    case 0x80072EF1: // ERROR_INTERNET_OPERATION_CANCELLED
    case 0x800704C7: // ERROR_CANCELLED
        return { "cancelled" };
    default:
        break;
    }
    char text[32];
    std::snprintf(text, sizeof text, "error 0x%08X", static_cast<unsigned>(hresult));
    return { text };
}

CheckFailure failureOfStatus(int status, std::optional<long long> left, std::optional<long long> resetMinutes)
{
    std::string code = "HTTP " + std::to_string(status);
    if (!left) return { "the network refused it (" + code + ")" }; // not GitHub's API: a proxy's or firewall's page
    if ((status == 403 || status == 429) && *left <= 0) {
        if (resetMinutes && *resetMinutes > 0) return { "GitHub's hourly limit, try in " + std::to_string(*resetMinutes) + " min" };
        return { "GitHub's hourly limit, try again later" };
    }
    if (status >= 500) return { "GitHub is having trouble (" + code + ")" };
    return { "GitHub answered " + code };
}

CheckFailure unreadableReply() { return { "GitHub's answer didn't make sense" }; }

} // namespace cup
