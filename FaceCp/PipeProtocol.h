#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace facecp
{
    // The logon surface a request is made from. Wire values: "logon" / "unlock".
    enum class Scenario
    {
        Logon,
        Unlock,
    };

    // CP -> service. targetUser is the account being unlocked; empty means absent
    // (omitted on the wire), which is the norm for a fresh logon.
    struct Request
    {
        Scenario scenario = Scenario::Logon;
        std::wstring targetUser;
    };

    // service -> CP. On a pass: ok = true with username + password. On a fail:
    // ok = false with a human-readable reason for the tile to show.
    struct Response
    {
        bool ok = false;
        std::wstring username;
        std::wstring password;
        std::wstring reason;
    };

    // Wire format (canonical, see docs/STRUCTURE.md): a 4-byte little-endian
    // length prefix followed by that many bytes of UTF-8 JSON. The codec is the
    // C++ mirror of the C# service codec; both must agree byte-for-byte.
    //
    // Decoders return nullopt for any malformed frame (too short, a length prefix
    // that overruns the buffer, invalid JSON, or an unknown scenario) so a
    // forged or truncated message can never be mistaken for a valid one.
    std::vector<uint8_t> EncodeRequest(const Request& request);
    std::optional<Request> DecodeRequest(const std::vector<uint8_t>& frame);

    std::vector<uint8_t> EncodeResponse(const Response& response);
    std::optional<Response> DecodeResponse(const std::vector<uint8_t>& frame);
}
